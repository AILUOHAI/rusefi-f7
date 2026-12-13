/**
 * @file init_oil_level.cpp
 * @brief Digital oil level sensors: generic Hella PWM or Hella on BMW engines, selected by oilLevelSensorType
 */

#include "pch.h"

#include "init.h"
#include "cli_registry.h"
#include "bmw_oil_level.h"
#if EFI_HELLA_OIL
#include "hella_oil_level.h"
#endif

#include "digital_input_exti.h"

static BmwOilLevelSensor bmwOilLevelSensor;

#if EFI_HELLA_OIL
static HellaOilLevelSensor hellaOilLevelSensor(SensorType::OilLevel);
#endif

static oil_level_sensor_type_e activeOilLevelType = OIL_LEVEL_NONE;

#if EFI_PROD_CODE
static Gpio bmwOilPin = Gpio::Unassigned;

static void bmwOilExtiCallback(void*, efitick_t nowNt) {
	bmwOilLevelSensor.onEdge(nowNt, efiReadPin(bmwOilPin) ^ engineConfiguration->oilLevelSensorInverted);
}
#endif // EFI_PROD_CODE

static void initBmwOilLevel() {
#if EFI_PROD_CODE
	if (efiExtiEnablePin("oilLevel", engineConfiguration->oilLevelSensorPin,
		PAL_EVENT_MODE_BOTH_EDGES, bmwOilExtiCallback, nullptr) < 0) {
		return;
	}
	bmwOilPin = engineConfiguration->oilLevelSensorPin;
#endif // EFI_PROD_CODE

	bmwOilLevelSensor.registerAll();
	activeOilLevelType = OIL_LEVEL_BMW;
}

void initOilLevelSensor(bool isFirstTime) {
	if (isFirstTime) {
		addConsoleAction("oillevelinfo", []() {
			efiPrintf("oil level sensor type=%d active=%d", (int)engineConfiguration->oilLevelSensorType, (int)activeOilLevelType);
			if (activeOilLevelType == OIL_LEVEL_BMW) {
				bmwOilLevelSensor.debug();
			}
		});
	}

	if (!isBrainPinValid(engineConfiguration->oilLevelSensorPin)) {
		return;
	}

	switch (engineConfiguration->oilLevelSensorType) {
	case OIL_LEVEL_BMW:
		initBmwOilLevel();
		break;
	case OIL_LEVEL_HELLA:
#if EFI_HELLA_OIL
		// registers itself only if EXTI was acquired
		hellaOilLevelSensor.init(engineConfiguration->oilLevelSensorPin);
		activeOilLevelType = OIL_LEVEL_HELLA;
#endif // EFI_HELLA_OIL
		break;
	default:
		break;
	}
}

void deInitOilLevelSensor() {
	switch (activeOilLevelType) {
	case OIL_LEVEL_BMW:
		bmwOilLevelSensor.unregisterAll();
#if EFI_PROD_CODE
		if (isBrainPinValid(bmwOilPin)) {
			efiExtiDisablePin(bmwOilPin);
		}
		bmwOilPin = Gpio::Unassigned;
#endif // EFI_PROD_CODE
		break;
	case OIL_LEVEL_HELLA:
#if EFI_HELLA_OIL
		hellaOilLevelSensor.unregister();
		hellaOilLevelSensor.deInit();
#endif // EFI_HELLA_OIL
		break;
	default:
		break;
	}

	activeOilLevelType = OIL_LEVEL_NONE;
}

uint8_t getOilLevelSensorStatus() {
	if (activeOilLevelType == OIL_LEVEL_BMW) {
		return (uint8_t)bmwOilLevelSensor.getStatus();
	}
	// generic Hella sensor has no diagnostic decoding yet: report OK while the level is valid
	return Sensor::get(SensorType::OilLevel).Valid ? (uint8_t)BmwOilLevelStatus::Ok : (uint8_t)BmwOilLevelStatus::NoSignal;
}
