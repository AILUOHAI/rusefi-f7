/*
 * test_mpi8_board.cpp
 *
 * MPI-8 board: TLE9201 status decoding and output pin tables
 */

#include "pch.h"

#include "gpio/tle9201_status.h"
#include "../../firmware/config/boards/mpi8/mpi8.h"

#include <set>

// DIA register: EN=1, OT=1 (no over temp), TV=0, CL=1 (no over current), OUT nibble
static uint8_t dia(uint8_t out, bool en = true, bool ot = true, bool cl = true, bool tv = false) {
	return (en ? TLE9201_DIA_EN : 0) | (ot ? TLE9201_DIA_OT : 0) | (cl ? TLE9201_DIA_CL : 0)
		| (tv ? TLE9201_DIA_TV : 0) | (out & TLE9201_DIA_OUT);
}

TEST(mpi8, tle9201NotUsedWins) {
	// whatever chip says, unused bridge must not show an error
	EXPECT_EQ(Tle9201Status::NotUsed, tle9201DecodeStatus(false, true, dia(0xC)));
	EXPECT_EQ(Tle9201Status::NotUsed, tle9201DecodeStatus(false, false, 0));
}

TEST(mpi8, tle9201Ok) {
	EXPECT_EQ(Tle9201Status::Ok, tle9201DecodeStatus(true, true, dia(0xF)));
}

TEST(mpi8, tle9201NoSpi) {
	EXPECT_EQ(Tle9201Status::NoSpi, tle9201DecodeStatus(true, false, dia(0xF)));
	// transmission validation bit set: answer is not trusted
	EXPECT_EQ(Tle9201Status::NoSpi, tle9201DecodeStatus(true, true, dia(0xF, true, true, true, true)));
}

TEST(mpi8, tle9201Disabled) {
	EXPECT_EQ(Tle9201Status::Disabled, tle9201DecodeStatus(true, true, dia(0xF, false)));
}

TEST(mpi8, tle9201OpenLoadAndUnderVoltage) {
	EXPECT_EQ(Tle9201Status::OpenLoad, tle9201DecodeStatus(true, true, dia(0xC)));
	EXPECT_EQ(Tle9201Status::UnderVoltage, tle9201DecodeStatus(true, true, dia(0x3)));
}

TEST(mpi8, tle9201Shorts) {
	for (uint8_t out : {0xA, 0xB, 0xE, 0x6, 0x9}) {
		EXPECT_EQ(Tle9201Status::ShortToGnd, tle9201DecodeStatus(true, true, dia(out))) << (int)out;
	}
	for (uint8_t out : {0x5, 0x7, 0xD}) {
		EXPECT_EQ(Tle9201Status::ShortToBat, tle9201DecodeStatus(true, true, dia(out))) << (int)out;
	}
}

TEST(mpi8, tle9201ProtectionHasPriority) {
	// over temperature latched: reported even if output nibble says open load
	EXPECT_EQ(Tle9201Status::OverTemp, tle9201DecodeStatus(true, true, dia(0xC, true, false)));
	EXPECT_EQ(Tle9201Status::OverCurrent, tle9201DecodeStatus(true, true, dia(0xF, true, true, false)));
	// both: over temperature first
	EXPECT_EQ(Tle9201Status::OverTemp, tle9201DecodeStatus(true, true, dia(0xF, true, false, false)));
}

TEST(mpi8, tle9201EveryRegisterValueDecodes) {
	for (int raw = 0; raw < 256; raw++) {
		auto s = tle9201DecodeStatus(true, true, raw);
		EXPECT_NE(Tle9201Status::NotUsed, s) << raw;
		EXPECT_LE((int)s, (int)Tle9201Status::UnderVoltage) << raw;
	}
}

TEST(mpi8, pinTablesAreUnique) {
	std::set<Gpio> all;
	for (auto p : MPI8_INJECTORS) all.insert(p);
	for (auto p : MPI8_SMART_COILS) all.insert(p);
	for (auto p : MPI8_DUMB_COILS) all.insert(p);
	for (auto p : MPI8_LOW_SIDE) all.insert(p);
	EXPECT_EQ((size_t)(MPI8_CYLINDERS * 3 + MPI8_LOW_SIDE_COUNT), all.size());
}

TEST(mpi8, dumbCoilsFollowSchematic) {
	// U53 GD0..3 -> IGN1..4
	EXPECT_EQ(Gpio::MC33810_0_GD_0, MPI8_DUMB_COILS[0]);
	EXPECT_EQ(Gpio::MC33810_0_GD_3, MPI8_DUMB_COILS[3]);
	// U32: GD2 drives IGN8n, GD3 drives IGN7n
	EXPECT_EQ(Gpio::MC33810_1_GD_3, MPI8_DUMB_COILS[6]);
	EXPECT_EQ(Gpio::MC33810_1_GD_2, MPI8_DUMB_COILS[7]);
}

TEST(mpi8, injectorsAreOnMc33810) {
	for (size_t i = 0; i < 4; i++) {
		EXPECT_EQ(Gpio::MC33810_0_OUT_0 + i, MPI8_INJECTORS[i]);
		EXPECT_EQ(Gpio::MC33810_1_OUT_0 + i, MPI8_INJECTORS[4 + i]);
	}
}
