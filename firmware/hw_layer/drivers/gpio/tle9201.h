/*
 * tle9201.h
 *
 * TLE9201 H-Bridge with SPI
 *
 * @date Nov 1, 2024
 *
 * @author andreika, (c) 2024
 * @author Andrey Belomutskiy, (c) 2012-2024
 */

#pragma once

#include "efifeatures.h"
#include <hal.h>

// 10 Hz
#define TLE9201_POLL_INTERVAL_MS	100

// used by tle9201_config.spi_config.cr1 & .cr2
#define TLE9201_CONFIG_CR1 (\
	SPI_CR1_8BIT_MODE | \
	SPI_CR1_SSM | \
	SPI_CR1_SSI | \
	((0b110 << SPI_CR1_BR_Pos) & SPI_CR1_BR) | \
	SPI_CR1_MSTR | \
	SPI_CR1_CPHA)
#define TLE9201_CONFIG_CR2 (SPI_CR2_8BIT_MODE)

struct tle9201_config {
#if HAL_USE_SPI
	SPIDriver		*spi_bus;
	SPIConfig	spi_config;
#endif
};

int tle9201_add(unsigned int index, const struct tle9201_config *cfg);

// Diagnostic state of one H-bridge, for live data
struct tle9201_state_s {
	bool configured;
	bool spiOk;			// last SPI exchange returned a valid revision
	uint8_t diag;		// raw DIA register, 0xF in low nibble = no failure
	uint8_t rev;		// raw REV register
};

// returns false if there is no such chip
bool tle9201_getState(unsigned int index, tle9201_state_s *out);
