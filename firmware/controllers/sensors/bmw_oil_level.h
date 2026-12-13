/**
 * @file bmw_oil_level.h
 * @brief Decoder for the Hella oil level/temperature sensor used on BMW engines (E-series)
 *
 * This is a different protocol from the generic Hella PWM oil level sensor in hella_oil_level.h.
 * Both drivers live side by side, the active one is selected by engineConfiguration->oilLevelSensorType.
 *
 * Frame on the signal wire (after optional inversion):
 *
 *   ──┐        ┌────────────┐     ┌─ TEMP ─┐                ┌─ TEMP ─┐
 *     └─ LOW ──┘    DIAG    └─────┘        └────────────────┘        └──
 *                                 ←──────── LEVEL (rise→rise) ──────→
 *
 *   LOW + DIAG : both ~40 ms when the sensor is OK, both 21..36 ms when the sensor reports low oil level
 *   TEMP       : 5..20 ms high pulse, width encodes oil temperature
 *   LEVEL      : 90..610 ms interval between rising edges of consecutive TEMP pulses, encodes oil level
 */

#pragma once

#include "stored_value_sensor.h"

// Values are published to TunerStudio as oilLevelSensorStatus
enum class BmwOilLevelStatus : uint8_t {
	NoSignal = 0,
	Ok = 1,
	// sensor reports oil below minimum: level is forced to 0, temperature is still valid
	LowOilLevel = 2,
	// LOW/DIAG mismatch or unexpected DIAG width
	SignalError = 3,
};

class BmwOilLevelSensor : public StoredValueSensor {
public:
	// all pulse widths are in milliseconds
	static constexpr float TempMinMs = 5.0f;
	static constexpr float TempMaxMs = 20.0f;

	static constexpr float DiagNormalMs = 40.0f;
	static constexpr float DiagNormalTolMs = 3.0f;
	// |LOW - DIAG| must not exceed this
	static constexpr float DiagLowMatchTolMs = 3.0f;
	// anything below this (and above TEMP range) is noise; [DiagMinMs .. DiagNormalMs - DiagNormalTolMs) is "low oil" error
	static constexpr float DiagMinMs = 21.0f;

	static constexpr float LevelMinMs = 90.0f;
	static constexpr float LevelMaxMs = 610.0f;

	BmwOilLevelSensor();

	// registers level, temperature and both raw channels
	void registerAll();
	void unregisterAll();

	// forget decoder state, keep sensor values
	void resetDecoder();

	// call on every edge, isHigh = signal level after the edge (already inverted if needed)
	void onEdge(efitick_t nowNt, bool isHigh);

	BmwOilLevelStatus getStatus() const;

	void debug() const;

private:
	void setAllZero(efitick_t nowNt);
	void onTempPulse(efitick_t nowNt, float highMs);
	void onDiagPulse(efitick_t nowNt, float highMs);

	StoredValueSensor m_temp;
	StoredValueSensor m_rawLevel;
	StoredValueSensor m_rawTemp;

	efitick_t m_lastRiseNt = 0;
	efitick_t m_lastFallNt = 0;
	efitick_t m_lastTempRiseNt = 0;
	bool m_hasRise = false;
	bool m_hasFall = false;
	bool m_hasTempRise = false;

	// any DIAG pulse (OK, low oil or garbage) seen at m_lastDiagNt
	efitick_t m_lastDiagNt = 0;
	bool m_hasDiag = false;

	// width of the LOW phase right before the current HIGH pulse
	float m_lastLowMs = 0;

	bool m_diagError = false;
	BmwOilLevelStatus m_status = BmwOilLevelStatus::NoSignal;

	uint32_t m_edgeCounter = 0;
	float m_lastHighMs = 0;
};
