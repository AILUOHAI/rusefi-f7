/**
 * @file bmw_oil_level.cpp
 * @brief Decoder for the Hella oil level/temperature sensor used on BMW engines (E-series)
 *
 * Protocol (taken from oscilloscope captures, see bmw_oil_level.h for the frame picture):
 *
 *  #  Name   Normal       Low oil error   Meaning
 *  1  LOW    ~40 ms       21..36 ms       pause before DIAG, always the same length as DIAG
 *  2  DIAG   ~40 ms       21..36 ms       diagnostic HIGH pulse, gets longer while oil goes down
 *  3  TEMP   5..20 ms     unchanged       HIGH pulse width encodes oil temperature
 *  4  LEVEL  90..610 ms   -               rise-to-rise interval between TEMP pulses encodes oil level
 *
 * Validation on every DIAG falling edge:
 *  1. |LOW - DIAG| <= 3 ms, otherwise the line is broken/noisy -> all channels = 0
 *  2. DIAG in 37..43 ms -> OK
 *     DIAG in 21..36 ms -> low oil level: level = 0, temperature still reported
 *     anything else     -> garbage -> all channels = 0
 *
 * Calibration (engineConfiguration->bmwOilLevel) linearly maps:
 *  LEVEL interval levelMinPulseMs..levelMaxPulseMs -> levelMinMm..levelMaxMm
 *  TEMP width     tempMinPulseMs..tempMaxPulseMs   -> tempMinC..tempMaxC
 *
 * onEdge() runs in EXTI interrupt context: no printing, no blocking.
 */

#include "pch.h"

#include "bmw_oil_level.h"

// ~3 frames
static constexpr int BMW_OIL_TIMEOUT_MS = 3000;

static float ntToMs(efidur_t duration) {
	return NT2US((float)duration) / 1000.0f;
}

BmwOilLevelSensor::BmwOilLevelSensor()
	: StoredValueSensor(SensorType::OilLevel, MS2NT(BMW_OIL_TIMEOUT_MS))
	, m_temp(SensorType::OilLevelSensorTemperature, MS2NT(BMW_OIL_TIMEOUT_MS))
	, m_rawLevel(SensorType::OilLevelRawPulse, MS2NT(BMW_OIL_TIMEOUT_MS))
	, m_rawTemp(SensorType::OilLevelTempRawPulse, MS2NT(BMW_OIL_TIMEOUT_MS))
{
}

void BmwOilLevelSensor::registerAll() {
	resetDecoder();
	Register();
	m_temp.Register();
	m_rawLevel.Register();
	m_rawTemp.Register();
}

void BmwOilLevelSensor::unregisterAll() {
	unregister();
	m_temp.unregister();
	m_rawLevel.unregister();
	m_rawTemp.unregister();
}

void BmwOilLevelSensor::resetDecoder() {
	m_hasRise = false;
	m_hasFall = false;
	m_hasTempRise = false;
	m_lastLowMs = 0;
	m_hasDiag = false;
	m_diagError = false;
	m_status = BmwOilLevelStatus::NoSignal;
}

BmwOilLevelStatus BmwOilLevelSensor::getStatus() const {
	// status comes from the DIAG pulse, it does not need a decoded level
	if (!m_hasDiag || getTimeNowNt() - m_lastDiagNt > MS2NT(BMW_OIL_TIMEOUT_MS)) {
		return BmwOilLevelStatus::NoSignal;
	}
	return m_status;
}

void BmwOilLevelSensor::setAllZero(efitick_t nowNt) {
	setValidValue(0, nowNt);
	m_rawLevel.setValidValue(0, nowNt);
	m_temp.setValidValue(0, nowNt);
	m_rawTemp.setValidValue(0, nowNt);
	// next TEMP pulse starts a new level measurement
	m_hasTempRise = false;
	m_status = BmwOilLevelStatus::SignalError;
}

void BmwOilLevelSensor::onEdge(efitick_t nowNt, bool isHigh) {
	m_edgeCounter++;

	if (isHigh) {
		// rising edge: the LOW phase just ended
		if (m_hasFall) {
			m_lastLowMs = ntToMs(nowNt - m_lastFallNt);
		}
		m_lastRiseNt = nowNt;
		m_hasRise = true;
		return;
	}

	// falling edge: the HIGH pulse just ended
	m_lastFallNt = nowNt;
	m_hasFall = true;

	if (!m_hasRise) {
		// no rising edge seen yet, pulse width unknown
		return;
	}

	float highMs = ntToMs(nowNt - m_lastRiseNt);
	m_lastHighMs = highMs;

	if (highMs >= TempMinMs && highMs <= TempMaxMs) {
		onTempPulse(nowNt, highMs);
	} else if (highMs >= DiagMinMs) {
		onDiagPulse(nowNt, highMs);
	}
	// else: short noise pulse, ignore
}

void BmwOilLevelSensor::onTempPulse(efitick_t nowNt, float highMs) {
	const auto& cfg = engineConfiguration->bmwOilLevel;

	// temperature pulses do not depend on the level diagnostic, always report them
	float tempMinPulse = cfg.tempMinPulseMs;
	float tempMaxPulse = cfg.tempMaxPulseMs;
	m_rawTemp.setValidValue(highMs, nowNt);
	if (tempMaxPulse > tempMinPulse) {
		float temp = interpolateClamped(tempMinPulse, cfg.tempMinC, tempMaxPulse, cfg.tempMaxC, highMs);
		m_temp.setValidValue(temp, nowNt);
	} else {
		// not calibrated
		m_temp.invalidate();
	}

	// level = interval between rising edges of this and the previous TEMP pulse
	if (m_hasTempRise) {
		float levelMs = ntToMs(m_lastRiseNt - m_lastTempRiseNt);

		if (levelMs >= LevelMinMs && levelMs <= LevelMaxMs) {
			if (m_diagError) {
				// sensor reports oil below minimum
				setValidValue(0, nowNt);
				m_rawLevel.setValidValue(0, nowNt);
			} else {
				float levelMinPulse = cfg.levelMinPulseMs;
				float levelMaxPulse = cfg.levelMaxPulseMs;
				m_rawLevel.setValidValue(levelMs, nowNt);
				if (levelMaxPulse > levelMinPulse) {
					float level = interpolateClamped(levelMinPulse, cfg.levelMinMm, levelMaxPulse, cfg.levelMaxMm, levelMs);
					setValidValue(level, nowNt);
				} else {
					// not calibrated
					invalidate();
				}
			}
		}
		// else: interval out of range (first TEMP after DIAG or noise), skip
	}

	// always remember this TEMP rise, also during diag error, so that the next interval
	// is measured from this pulse and does not jump over a whole frame
	m_lastTempRiseNt = m_lastRiseNt;
	m_hasTempRise = true;
}

void BmwOilLevelSensor::onDiagPulse(efitick_t nowNt, float highMs) {
	m_lastDiagNt = nowNt;
	m_hasDiag = true;

	// LOW before DIAG must have the same length as DIAG
	float diff = highMs - m_lastLowMs;
	if (diff < 0) {
		diff = -diff;
	}

	if (diff > DiagLowMatchTolMs) {
		// sensor not started or noise on the line
		setAllZero(nowNt);
		return;
	}

	if (highMs >= DiagNormalMs - DiagNormalTolMs && highMs <= DiagNormalMs + DiagNormalTolMs) {
		m_diagError = false;
		m_status = BmwOilLevelStatus::Ok;
	} else if (highMs < DiagNormalMs - DiagNormalTolMs) {
		// low oil level: DIAG width grows smoothly while oil goes down.
		// Level is forced to 0 on the next TEMP pulse, temperature keeps going.
		// Do not reset m_hasTempRise here, otherwise the next level interval would span two frames.
		m_diagError = true;
		m_status = BmwOilLevelStatus::LowOilLevel;
	} else {
		// DIAG too long, no guarantee this frame is valid
		setAllZero(nowNt);
	}
}

void BmwOilLevelSensor::debug() const {
	auto level = get();
	auto temp = m_temp.get();
	auto rawLevel = m_rawLevel.get();
	auto rawTemp = m_rawTemp.get();
	efiPrintf("BMW oil: level=%.1fmm[%s] temp=%.1fC[%s] rawLevel=%.1fms[%s] rawTemp=%.2fms[%s]",
		level.value_or(0), level.Valid ? "OK" : "NO",
		temp.value_or(0), temp.Valid ? "OK" : "NO",
		rawLevel.value_or(0), rawLevel.Valid ? "OK" : "NO",
		rawTemp.value_or(0), rawTemp.Valid ? "OK" : "NO");
	efiPrintf("BMW oil: status=%d diagError=%d edges=%lu lastHigh=%.1fms lastLow=%.1fms",
		(int)getStatus(), (int)m_diagError, (unsigned long)m_edgeCounter, m_lastHighMs, m_lastLowMs);
}
