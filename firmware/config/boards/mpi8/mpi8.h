/**
 * @file mpi8.h
 *
 * MPI-8 pin map, checked against KiCad netlist (ECUGDI.kicad_sch)
 */

#pragma once

#include "rusefi_types.h"

#define MPI8_CYLINDERS 8

// Smart coils, 5V logic via TC4427, J4 pins 9,10,11,12,5,6,7,8
static constexpr Gpio MPI8_SMART_COILS[MPI8_CYLINDERS] = {
	Gpio::D4, Gpio::D3, Gpio::C9, Gpio::C8,
	Gpio::C7, Gpio::G8, Gpio::G7, Gpio::G6,
};

// Dumb coils, IGBT gates driven by MC33810 GD outputs, J4 pins 27,28,26,29,33,30,31,32
// note: on U32 GD2 drives IGN8n and GD3 drives IGN7n
static constexpr Gpio MPI8_DUMB_COILS[MPI8_CYLINDERS] = {
	Gpio::MC33810_0_GD_0, Gpio::MC33810_0_GD_1, Gpio::MC33810_0_GD_2, Gpio::MC33810_0_GD_3,
	Gpio::MC33810_1_GD_0, Gpio::MC33810_1_GD_1, Gpio::MC33810_1_GD_3, Gpio::MC33810_1_GD_2,
};

// Injectors, MC33810 OUT0..3, J4 pins 16,17,15,14,20,18,21,19
static constexpr Gpio MPI8_INJECTORS[MPI8_CYLINDERS] = {
	Gpio::MC33810_0_OUT_0, Gpio::MC33810_0_OUT_1, Gpio::MC33810_0_OUT_2, Gpio::MC33810_0_OUT_3,
	Gpio::MC33810_1_OUT_0, Gpio::MC33810_1_OUT_1, Gpio::MC33810_1_OUT_2, Gpio::MC33810_1_OUT_3,
};

// Low side LS13..LS20: TLE9104 U29 (LS13-16, flyback diodes) and U30 (LS17-20)
#define MPI8_LOW_SIDE_COUNT 8
static constexpr Gpio MPI8_LOW_SIDE[MPI8_LOW_SIDE_COUNT] = {
	Gpio::TLE9104_0_OUT_0, Gpio::TLE9104_0_OUT_1, Gpio::TLE9104_0_OUT_2, Gpio::TLE9104_0_OUT_3,
	Gpio::TLE9104_1_OUT_0, Gpio::TLE9104_1_OUT_1, Gpio::TLE9104_1_OUT_2, Gpio::TLE9104_1_OUT_3,
};

// High side
#define MPI8_STARTER Gpio::A9
#define MPI8_HS2 Gpio::A8
#define MPI8_HS3 Gpio::D15
#define MPI8_PUMP1 Gpio::B3
#define MPI8_PUMP2 Gpio::G15

// Inputs
#define MPI8_START_BUTTON Gpio::E13
#define MPI8_VR1 Gpio::E7
#define MPI8_DIGITAL_1 Gpio::C6

// Analog, same front end as Proteus
#define MPI8_IN_AV1 EFI_ADC_10 // PC0, J6.8
#define MPI8_IN_AV2 EFI_ADC_11 // PC1, J6.7
#define MPI8_IN_AV3 EFI_ADC_12 // PC2, J5.10
#define MPI8_IN_AV4 EFI_ADC_13 // PC3, J5.21
#define MPI8_IN_AV5 EFI_ADC_0  // PA0, J5.7
#define MPI8_IN_AV6 EFI_ADC_1  // PA1, J5.18
#define MPI8_IN_AV7 EFI_ADC_2  // PA2, J5.17
#define MPI8_IN_AV8 EFI_ADC_3  // PA3, J5.6
#define MPI8_IN_AV9 EFI_ADC_4  // PA4, J5.5
#define MPI8_IN_AV10 EFI_ADC_5 // PA5, J5.4
#define MPI8_IN_AV11 EFI_ADC_6 // PA6, J5.16
#define MPI8_IN_AT1 EFI_ADC_14 // PC4, J5.33
#define MPI8_IN_AT2 EFI_ADC_15 // PC5, J5.34
#define MPI8_IN_AT3 EFI_ADC_8  // PB0, J5.35
#define MPI8_IN_AT4 EFI_ADC_9  // PB1, J6.6

#define MPI8_AT_PULLUP 2700

#define MPI8_H_BRIDGE_COUNT 3

// Diagnostics, filled from boardSensorChecker(), see mpi8_diag.cpp
void mpi8UpdateDiagnostics();

// weak hook from sensor_checker.cpp
void boardSensorChecker();
