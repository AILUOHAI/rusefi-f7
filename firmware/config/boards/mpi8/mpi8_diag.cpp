/**
 * @file boards/mpi8/mpi8_diag.cpp
 *
 * Board level driver diagnostics for TunerStudio:
 *  - coils: open load diagnostics only make sense for dumb coils (MC33810 GD outputs)
 *  - low side TLE9104 x2: per output diagnostic + chip state
 *  - TLE9201 x3: decoded status + raw DIA register
 *
 * Injector and dumb coil diagnostics are filled by common sensor_checker.cpp
 */

#include "pch.h"
#include "mpi8.h"

#include "drivers/gpio/gpio_ext.h"
#include "drivers/gpio/tle9104.h"
#include "drivers/gpio/tle9201.h"
#include "drivers/gpio/tle9201_status.h"
#include "sensor_checker.h"
#include "pin_repository.h"

#if EFI_PROD_CODE && BOARD_EXT_GPIOCHIPS > 0

// same encoding as getTSErrorCode() in sensor_checker.cpp, see outputDiagErrorList
static uint8_t toTsCode(brain_pin_diag_e diag) {
	return __builtin_ffs(diag) + TS_ENUM_OFFSET;
}

static void updateCoils(TunerStudioOutputChannels* state) {
	if (engineConfiguration->mpi8DumbCoils) {
		return;
	}
	// smart coils are driven straight from MCU via TC4427, no feedback: report "not used"
	for (size_t i = 0; i < efi::size(state->ignitorDiagnostic); i++) {
		state->ignitorDiagnostic[i] = 0;
	}
}

static void updateLowSide(TunerStudioOutputChannels* state) {
	for (size_t i = 0; i < MPI8_LOW_SIDE_COUNT; i++) {
		Gpio pin = MPI8_LOW_SIDE[i];
		// output without assigned function always shows open load, do not scare the user
		if (getPinFunction(pin) == nullptr) {
			state->lowSideDiagnostic[i] = 0;
			continue;
		}
		state->lowSideDiagnostic[i] = toTsCode(gpiochips_getDiag(pin));
	}

	for (int chip = 0; chip < BOARD_TLE9104_COUNT; chip++) {
		tle9104_chip_state_s chipState;
		state->lowSideChipState[chip] = tle9104_getChipState(chip, &chipState) ? chipState.state : 0;
	}
}

static void updateHBridges(TunerStudioOutputChannels* state) {
	for (size_t i = 0; i < MPI8_H_BRIDGE_COUNT; i++) {
		tle9201_state_s bridge = {};
		bool haveState = tle9201_getState(i, &bridge);

		bool used = haveState && bridge.configured;
#if ETB_COUNT >= MPI8_H_BRIDGE_COUNT
		used = used && (engineConfiguration->etbFunctions[i] != DC_None);
#endif

		state->hBridgeDiagRaw[i] = haveState ? bridge.diag : 0;
		state->hBridgeDiagnostic[i] = static_cast<uint8_t>(
			tle9201DecodeStatus(used, haveState && bridge.spiOk, bridge.diag));
	}
}

void mpi8UpdateDiagnostics() {
	TunerStudioOutputChannels* state = getTunerStudioOutputChannels();
	updateCoils(state);
	updateLowSide(state);
	updateHBridges(state);
}

#else

void mpi8UpdateDiagnostics() {
}

#endif // EFI_PROD_CODE && BOARD_EXT_GPIOCHIPS > 0
