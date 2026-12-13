/*
 * tle9201_status.h
 *
 * Decoding of TLE9201 DIA register into one status code for TunerStudio.
 * No dependencies so it can be unit tested.
 */

#pragma once

#include <cstdint>

// keep in sync with hBridgeDiagList in board ini and hBridgeDiagnostic in output_channels.txt
enum class Tle9201Status : uint8_t {
	NotUsed = 0,
	Ok = 1,
	OpenLoad = 2,
	ShortToGnd = 3,
	ShortToBat = 4,
	OverCurrent = 5,
	OverTemp = 6,
	Disabled = 7,
	NoSpi = 8,
	UnderVoltage = 9,
};

#define TLE9201_DIA_CL      (1 << 4) // 0 = over current shutdown happened
#define TLE9201_DIA_TV      (1 << 5) // transmission validation, should be 0
#define TLE9201_DIA_OT      (1 << 6) // 0 = over temperature shutdown happened
#define TLE9201_DIA_EN      (1 << 7) // 1 = outputs enabled
#define TLE9201_DIA_OUT     0x0F

inline Tle9201Status tle9201DecodeStatus(bool used, bool spiOk, uint8_t dia) {
	if (!used) {
		return Tle9201Status::NotUsed;
	}
	if (!spiOk || (dia & TLE9201_DIA_TV)) {
		return Tle9201Status::NoSpi;
	}
	// latched protection events have priority, they switch the bridge off
	if (!(dia & TLE9201_DIA_OT)) {
		return Tle9201Status::OverTemp;
	}
	if (!(dia & TLE9201_DIA_CL)) {
		return Tle9201Status::OverCurrent;
	}

	switch (dia & TLE9201_DIA_OUT) {
	case 0xF:
		return (dia & TLE9201_DIA_EN) ? Tle9201Status::Ok : Tle9201Status::Disabled;
	case 0xC:
		return Tle9201Status::OpenLoad;
	case 0x3:
		return Tle9201Status::UnderVoltage;
	case 0xA: // both outputs
	case 0xB: // OUT2
	case 0xE: // OUT1
	case 0x6: // OUT1 to GND, OUT2 to battery
	case 0x9: // OUT1 to battery, OUT2 to GND
		return Tle9201Status::ShortToGnd;
	case 0x5: // both outputs
	case 0x7: // OUT2
	case 0xD: // OUT1
		return Tle9201Status::ShortToBat;
	default:
		// codes not described in datasheet
		return (dia & TLE9201_DIA_EN) ? Tle9201Status::NoSpi : Tle9201Status::Disabled;
	}
}
