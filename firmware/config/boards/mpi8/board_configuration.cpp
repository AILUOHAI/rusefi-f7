/**
 * @file boards/mpi8/board_configuration.cpp
 *
 * @brief Configuration defaults and smart chips for the MPI-8 board
 *
 * STM32F767ZIT6
 *  - 2x MC33810: injectors 1-8 and IGBT pre-drivers for dumb coils, SPI5
 *  - 2x TLE9104: low side LS13-LS20, SPI5
 *  - 3x TLE9201: H-bridges (throttle + 2 electronic wastegates), diagnostics on SPI3
 *  - smart coils via TC4427 directly from MCU pins
 */

#include "pch.h"
#include "board_overrides.h"
#include "mpi8.h"
#include "electronic_throttle.h"

#include "drivers/gpio/mc33810.h"
#include "drivers/gpio/tle9104.h"
#include "drivers/gpio/tle9201.h"

/*==========================================================================*/
/* Smart chips                                                              */
/*==========================================================================*/

#if EFI_PROD_CODE && !defined(EFI_BOOTLOADER)

#ifdef _CHIBIOS_RT_CONF_VER_6_1_
#define MPI8_SPI_CB .end_cb = nullptr,
#else
#define MPI8_SPI_CB .slave = false, .data_cb = nullptr, .error_cb = nullptr,
#endif

// MC33810: 16 bit, CPHA=0 (see rusefi issue 6538), div 16
#define MC33810_SPI_CR1 (SPI_CR1_16BIT_MODE | SPI_CR1_SSM | SPI_CR1_SSI | \
	((3 << SPI_CR1_BR_Pos) & SPI_CR1_BR) | SPI_CR1_MSTR)
// TLE9104: 16 bit, CPHA=1, div 16
#define TLE9104_SPI_CR1 (SPI_CR1_16BIT_MODE | SPI_CR1_SSM | SPI_CR1_SSI | \
	((3 << SPI_CR1_BR_Pos) & SPI_CR1_BR) | SPI_CR1_MSTR | SPI_CR1_CPHA)

// U53: injectors 1-4, dumb coils 1-4
static const mc33810_config mc33810_cfg0 = {
	.spi_bus = &SPID5,
	.spi_config = {
		.circular = false,
		MPI8_SPI_CB
		.ssport = GPIOF,
		.sspad = 10,
		.cr1 = MC33810_SPI_CR1,
		.cr2 = SPI_CR2_16BIT_MODE
	},
	.direct_io = {
		/* DIN0..3 */
		[0] = {.port = GPIOG, .pad = 12},
		[1] = {.port = GPIOG, .pad = 13},
		[2] = {.port = GPIOG, .pad = 14},
		[3] = {.port = GPIOB, .pad = 4},
		/* GIN0..3 */
		[4] = {.port = GPIOB, .pad = 5},
		[5] = {.port = GPIOB, .pad = 6},
		[6] = {.port = GPIOB, .pad = 7},
		[7] = {.port = GPIOB, .pad = 8},
	},
	/* ~OUTEN, active low, driver handles polarity */
	.en = {.port = GPIOF, .pad = 3},
	.sck = {.port = GPIOF, .pad = 7},
	.spkdur = Gpio::F2,
	.nomi = Gpio::Unassigned,
	.maxi = Gpio::Unassigned,
};

// U32: injectors 5-8, dumb coils 5-8 (GIN2 -> IGN8n, GIN3 -> IGN7n)
static const mc33810_config mc33810_cfg1 = {
	.spi_bus = &SPID5,
	.spi_config = {
		.circular = false,
		MPI8_SPI_CB
		.ssport = GPIOC,
		.sspad = 13,
		.cr1 = MC33810_SPI_CR1,
		.cr2 = SPI_CR2_16BIT_MODE
	},
	.direct_io = {
		/* DIN0..3 */
		[0] = {.port = GPIOG, .pad = 11},
		[1] = {.port = GPIOG, .pad = 10},
		[2] = {.port = GPIOG, .pad = 9},
		[3] = {.port = GPIOD, .pad = 7},
		/* GIN0..3 */
		[4] = {.port = GPIOG, .pad = 5},
		[5] = {.port = GPIOG, .pad = 4},
		[6] = {.port = GPIOG, .pad = 3},
		[7] = {.port = GPIOG, .pad = 2},
	},
	.en = {.port = GPIOF, .pad = 0},
	.sck = {.port = GPIOF, .pad = 7},
	.spkdur = Gpio::F1,
	.nomi = Gpio::Unassigned,
	.maxi = Gpio::Unassigned,
};

static const tle9104_config tle9104_cfg[BOARD_TLE9104_COUNT] = {
	// U29: LS13-LS16, outputs with flyback diodes
	{
		.spi_bus = &SPID5,
		.spi_config = {
			.circular = false,
			MPI8_SPI_CB
			.ssport = GPIOA,
			.sspad = 10,
			.cr1 = TLE9104_SPI_CR1,
			.cr2 = SPI_CR2_16BIT_MODE
		},
		.direct_io = {
			{ .port = GPIOF, .pad = 15 },	// IN1 -> LS13
			{ .port = GPIOF, .pad = 13 },	// IN2 -> LS14
			{ .port = GPIOG, .pad = 0 },	// IN3 -> LS15
			{ .port = GPIOF, .pad = 14 },	// IN4 -> LS16
		},
		.resn = Gpio::B15,
		.en = Gpio::B14,
	},
	// U30: LS17-LS20
	{
		.spi_bus = &SPID5,
		.spi_config = {
			.circular = false,
			MPI8_SPI_CB
			.ssport = GPIOG,
			.sspad = 1,
			.cr1 = TLE9104_SPI_CR1,
			.cr2 = SPI_CR2_16BIT_MODE
		},
		.direct_io = {
			{ .port = GPIOB, .pad = 9 },	// IN1 -> LS17
			{ .port = GPIOE, .pad = 0 },	// IN2 -> LS18
			{ .port = GPIOE, .pad = 1 },	// IN3 -> LS19
			{ .port = GPIOE, .pad = 2 },	// IN4 -> LS20
		},
		.resn = Gpio::F11,
		.en = Gpio::F12,
	},
};

#define TLE9201_CFG(port, pad) { \
	.spi_bus = &SPID3, \
	.spi_config = { \
		.circular = false, \
		MPI8_SPI_CB \
		.ssport = port, \
		.sspad = pad, \
		.cr1 = TLE9201_CONFIG_CR1, \
		.cr2 = TLE9201_CONFIG_CR2 \
	} \
}

static const tle9201_config tle9201_cfg[BOARD_TLE9201_COUNT] = {
	TLE9201_CFG(GPIOE, 3),	// U38, ETB1
	TLE9201_CFG(GPIOE, 4),	// U37, ETB2
	TLE9201_CFG(GPIOD, 2),	// U31, ETB3
};

// all chip selects on a shared bus must be high before the first transaction
static void preSetChipSelect(ioportid_t port, uint8_t pad) {
	palSetPad(port, pad);
	palSetPadMode(port, pad, PAL_MODE_OUTPUT_PUSHPULL);
}

static void mpi8_initSmartChips() {
	// SPI5
	preSetChipSelect(GPIOF, 10);	// MC33810 U53
	preSetChipSelect(GPIOC, 13);	// MC33810 U32
	preSetChipSelect(GPIOA, 10);	// TLE9104 U29
	preSetChipSelect(GPIOG, 1);	// TLE9104 U30
	// SPI3
	preSetChipSelect(GPIOE, 3);	// TLE9201 U38
	preSetChipSelect(GPIOE, 4);	// TLE9201 U37
	preSetChipSelect(GPIOD, 2);	// TLE9201 U31

	int ret = mc33810_add(Gpio::MC33810_0_OUT_0, 0, &mc33810_cfg0);
	if (ret < 0) {
		efiPrintf("MPI-8: MC33810 U53 add failed %d", ret);
	}
	ret = mc33810_add(Gpio::MC33810_1_OUT_0, 1, &mc33810_cfg1);
	if (ret < 0) {
		efiPrintf("MPI-8: MC33810 U32 add failed %d", ret);
	}

	initAll9104(tle9104_cfg);

	for (int i = 0; i < BOARD_TLE9201_COUNT; i++) {
		if (tle9201_add(i, &tle9201_cfg[i]) < 0) {
			efiPrintf("MPI-8: TLE9201 #%d add failed", i + 1);
		}
	}
}

#endif // EFI_PROD_CODE && !EFI_BOOTLOADER

/*==========================================================================*/
/* LEDs                                                                     */
/*==========================================================================*/

// PE6 (LED4) is critical error LED, see board.mk
Gpio getCommsLedPin() {
	return Gpio::E5;	// LED3
}

Gpio getRunningLedPin() {
	return Gpio::Unassigned;
}

Gpio getWarningLedPin() {
	return Gpio::Unassigned;
}

/*==========================================================================*/
/* Configuration                                                            */
/*==========================================================================*/

static void setCoilPins() {
	const Gpio* coils = engineConfiguration->mpi8DumbCoils ? MPI8_DUMB_COILS : MPI8_SMART_COILS;
	for (size_t i = 0; i < efi::size(engineConfiguration->ignitionPins); i++) {
		engineConfiguration->ignitionPins[i] = i < MPI8_CYLINDERS ? coils[i] : Gpio::Unassigned;
	}
}

static void setupVbatt() {
	// 5.6k high side/10k low side = 1.56 ratio divider
	engineConfiguration->analogInputDividerCoefficient = 1.56f;
	// 82k high side/10k low side = 9.2
	engineConfiguration->vbattDividerCoeff = (92.0f / 10.0f);
	// Battery sense on PA7
	engineConfiguration->vbattAdcChannel = EFI_ADC_7;
	engineConfiguration->adcVcc = 3.3f;
}

static void setupEtbPins() {
	// TLE9201: PWM / DIR / DIS
	engineConfiguration->etbIo[0].controlPin = Gpio::D12;
	engineConfiguration->etbIo[0].directionPin1 = Gpio::D10;
	engineConfiguration->etbIo[0].disablePin = Gpio::D11;

	engineConfiguration->etbIo[1].controlPin = Gpio::D13;
	engineConfiguration->etbIo[1].directionPin1 = Gpio::D9;
	engineConfiguration->etbIo[1].disablePin = Gpio::D8;

#if ETB_COUNT > 2
	engineConfiguration->etbIo[2].controlPin = Gpio::D14;
	engineConfiguration->etbIo[2].directionPin1 = Gpio::E10;
	engineConfiguration->etbIo[2].disablePin = Gpio::E9;
#endif

	// we only have pwm/dir, no dira/dirb
	engineConfiguration->etb_use_two_wires = false;
}

static void setupSpiAndBuses() {
	// TLE9201 diagnostics
	engineConfiguration->is_enabled_spi_3 = true;
	engineConfiguration->spi3sckPin = Gpio::C10;
	engineConfiguration->spi3misoPin = Gpio::C11;
	engineConfiguration->spi3mosiPin = Gpio::C12;

	// MC33810 + TLE9104
	engineConfiguration->is_enabled_spi_5 = true;
	engineConfiguration->spi5sckPin = Gpio::F7;
	engineConfiguration->spi5misoPin = Gpio::F8;
	engineConfiguration->spi5mosiPin = Gpio::F9;

	// nothing else is connected
	engineConfiguration->is_enabled_spi_1 = false;
	engineConfiguration->is_enabled_spi_2 = false;
	engineConfiguration->is_enabled_spi_4 = false;
	engineConfiguration->is_enabled_spi_6 = false;
	engineConfiguration->isSdCardEnabled = false;

	engineConfiguration->canTxPin = Gpio::D1;
	engineConfiguration->canRxPin = Gpio::D0;
	engineConfiguration->can2RxPin = Gpio::B12;
	engineConfiguration->can2TxPin = Gpio::B13;

	engineConfiguration->lps25BaroSensorScl = Gpio::B10;
	engineConfiguration->lps25BaroSensorSda = Gpio::B11;
}

// things humans should not be able to change: fixed by hardware
static void mpi8_boardConfigOverrides() {
	setupVbatt();
	setupSpiAndBuses();
	// TLE9201 pins are hidden in TS
	setupEtbPins();

	engineConfiguration->clt.config.bias_resistor = MPI8_AT_PULLUP;
	engineConfiguration->iat.config.bias_resistor = MPI8_AT_PULLUP;

	if (!engineConfiguration->mpi8ManualCoilPins) {
		setCoilPins();
	}

	if (engineConfiguration->mpi8DumbCoils) {
		// IGBT gates with feedback are on board: GD outputs must stay in IGN mode,
		// this is what gives coil open load / short diagnostics
		engineConfiguration->mc33810Gpgd0Mode = false;
		engineConfiguration->mc33810Gpgd1Mode = false;
		engineConfiguration->mc33810Gpgd2Mode = false;
		engineConfiguration->mc33810Gpgd3Mode = false;
	}
}

static void mpi8_boardDefaultConfiguration() {
	for (size_t i = 0; i < efi::size(engineConfiguration->injectionPins); i++) {
		engineConfiguration->injectionPins[i] = i < MPI8_CYLINDERS ? MPI8_INJECTORS[i] : Gpio::Unassigned;
	}
	// default: smart coils, assigned automatically
	engineConfiguration->mpi8DumbCoils = false;
	engineConfiguration->mpi8ManualCoilPins = false;
	setCoilPins();

	// ETB1 throttle, ETB2 and ETB3 are free (set "Wastegate" / "Wastegate 2" for twin turbo)
	engineConfiguration->etbFunctions[0] = DC_Throttle1;
	engineConfiguration->etbFunctions[1] = DC_None;
#if ETB_COUNT > 2
	engineConfiguration->etbFunctions[2] = DC_None;
#endif

	// MC33810 dumb coil settings, conservative
	engineConfiguration->mc33810Nomi = 5.5f;
	engineConfiguration->mc33810Maxi = 14;
	engineConfiguration->mc33810maxDwellTimer = DWELL_8MS;

	// trigger: Digital 1 (Hall), VR1 on PE7 is available too
	engineConfiguration->triggerInputPins[0] = MPI8_DIGITAL_1;
	engineConfiguration->triggerInputPins[1] = Gpio::Unassigned;
	engineConfiguration->camInputs[0] = Gpio::Unassigned;

	engineConfiguration->map.sensor.hwChannel = MPI8_IN_AV1;
	engineConfiguration->tps1_1AdcChannel = MPI8_IN_AV2;
	engineConfiguration->clt.adcChannel = MPI8_IN_AT3;
	engineConfiguration->iat.adcChannel = MPI8_IN_AT2;

	engineConfiguration->starterControlPin = MPI8_STARTER;
	engineConfiguration->startStopButtonPin = MPI8_START_BUTTON;
	// active high, external pull down on board
	engineConfiguration->startStopButtonMode = PI_DEFAULT;

	engineConfiguration->fuelPumpPin = MPI8_PUMP1;

	engineConfiguration->enableSoftwareKnock = true;
}

void boardPrepareForStop() {
	// Wake on the CAN RX pin
	palEnableLineEvent(PAL_LINE(GPIOD, 0), PAL_EVENT_MODE_RISING_EDGE);
}

// TS_BOARD_ACTION, see board_commands.ini
static void mpi8_tsCommand(uint16_t /*subsystem*/, uint16_t index) {
	switch (index) {
#if EFI_ELECTRONIC_THROTTLE_BODY
	case 1:
		// TS has no calibration mode for second wastegate, store result in config directly
		etbAutocal(DC_Wastegate2, false);
		break;
#endif
	default:
		efiPrintf("MPI-8: unknown board action %d", index);
	}
}

void boardSensorChecker() {
	mpi8UpdateDiagnostics();
}

void setup_custom_board_overrides() {
	custom_board_DefaultConfiguration = mpi8_boardDefaultConfiguration;
	custom_board_ConfigOverrides = mpi8_boardConfigOverrides;
	custom_board_ts_command = mpi8_tsCommand;
#if EFI_PROD_CODE && !defined(EFI_BOOTLOADER)
	custom_board_InitHardware = mpi8_initSmartChips;
#endif
}
