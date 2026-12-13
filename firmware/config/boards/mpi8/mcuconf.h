/**
 * @file mcuconf.h
 *
 * MPI-8: PC14/PC15 are used as 5V sensor supply power-good inputs,
 * there is no 32 kHz crystal, so LSE has to be disabled.
 */

#pragma once

#include "../../../hw_layer/ports/stm32/stm32f7/cfg/mcuconf.h"

#undef STM32_LSE_ENABLED
#define STM32_LSE_ENABLED FALSE

#undef STM32_RTCSEL
#define STM32_RTCSEL STM32_RTCSEL_HSEDIV
