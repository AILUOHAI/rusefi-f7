/*
 * @file test_etb_wastegate2.cpp
 *
 * Second electronic wastegate (H-bridge function DC_Wastegate2), used by MPI-8:
 * one H-bridge drives the throttle, two more drive the wastegate actuators of a twin turbo.
 */

#include "pch.h"

#include "electronic_throttle_impl.h"
#include "dc_motor.h"
#include "init.h"
#include "functional_sensor.h"
#include "auto_generated_commonenum.h"
#include "auto_generated_sensor.h"

#include "mocks.h"

using ::testing::_;
using ::testing::Ne;
using ::testing::Return;
using ::testing::StrictMock;

TEST(etbWastegate2, isDcWastegateFunction) {
	EXPECT_TRUE(isDcWastegateFunction(DC_Wastegate));
	EXPECT_TRUE(isDcWastegateFunction(DC_Wastegate2));

	EXPECT_FALSE(isDcWastegateFunction(DC_None));
	EXPECT_FALSE(isDcWastegateFunction(DC_Throttle1));
	EXPECT_FALSE(isDcWastegateFunction(DC_Throttle2));
	EXPECT_FALSE(isDcWastegateFunction(DC_IdleValve));
}

TEST(etbWastegate2, enumNames) {
	EXPECT_STREQ("DC_Wastegate2", getDc_function_e(DC_Wastegate2));
	EXPECT_STREQ("WastegatePosition2", getSensorType(SensorType::WastegatePosition2));
	// new sensor must not shift existing indexes, Lua scripts depend on them
	// (it was appended right after the last pre-existing sensor; oil level sensors were appended after it)
	EXPECT_EQ((int)SensorType::AuxSpeed2 + 1, (int)SensorType::WastegatePosition2);
	EXPECT_EQ((int)SensorType::WastegatePosition2 + 1, (int)SensorType::OilLevel);
}

TEST(etbWastegate2, initializationUsesWastegatePid) {
	StrictMock<MockEtb> mocks[ETB_COUNT];

	EXPECT_CALL(mocks[0], isEtbMode()).WillOnce(Return(false));
	EXPECT_CALL(mocks[1], isEtbMode()).WillOnce(Return(false));

	EngineTestHelper eth(engine_type_e::TEST_ENGINE, [](engine_configuration_s* engineConfiguration) {
		engineConfiguration->etbFunctions[0] = DC_Wastegate;
		engineConfiguration->etbFunctions[1] = DC_Wastegate2;
	});

	for (int i = 0; i < ETB_COUNT; i++) {
		engine->etbControllers[i] = &mocks[i];
	}

	// both wastegates share wastegate PID settings
	EXPECT_CALL(mocks[0], init(DC_Wastegate, _, &engineConfiguration->etbWastegatePid, Ne(nullptr))).WillOnce(Return(true));
	EXPECT_CALL(mocks[1], init(DC_Wastegate2, _, &engineConfiguration->etbWastegatePid, Ne(nullptr))).WillOnce(Return(true));

	doInitElectronicThrottle(false);
}

TEST(etbWastegate2, setpointFollowsWastegateTarget) {
	EtbController etb;
	etb.init(DC_Wastegate2, nullptr, nullptr, nullptr);

	etb.setWastegatePosition(0);
	EXPECT_FLOAT_EQ(0, etb.getSetpoint().value_or(-1));
	etb.setWastegatePosition(42);
	EXPECT_FLOAT_EQ(42, etb.getSetpoint().value_or(-1));
	etb.setWastegatePosition(100);
	EXPECT_FLOAT_EQ(100, etb.getSetpoint().value_or(-1));

	// Out of range should be clamped
	etb.setWastegatePosition(-10);
	EXPECT_FLOAT_EQ(0, etb.getSetpoint().value_or(-1));
	etb.setWastegatePosition(110);
	EXPECT_FLOAT_EQ(100, etb.getSetpoint().value_or(-1));
}

TEST(etbWastegate2, ownPositionSensor) {
	Sensor::setMockValue(SensorType::WastegatePosition, 33.0f);
	Sensor::setMockValue(SensorType::WastegatePosition2, 77.0f);

	{
		EtbController etb;
		etb.init(DC_Wastegate, nullptr, nullptr, nullptr);
		EXPECT_EQ(etb.observePlant().Value, 33.0f);
	}

	{
		EtbController etb;
		etb.init(DC_Wastegate2, nullptr, nullptr, nullptr);
		EXPECT_EQ(etb.observePlant().Value, 77.0f);
	}

	Sensor::resetAllMocks();
}

TEST(etbWastegate2, openLoopUsesWastegateBias) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);

	EtbController etb;
	etb.init(DC_Wastegate2, nullptr, nullptr, nullptr);

	// Map [0, 100] -> [-50, 50]
	setLinearCurve(config->dcWastegateBiasBins, 0, 100);
	setLinearCurve(config->dcWastegateBiasValues, -50, 50);

	EXPECT_NEAR(-50, etb.getOpenLoop(0).value_or(-1), EPS2D);
	EXPECT_NEAR(0.47, etb.getOpenLoop(50).value_or(-1), EPS2D);
	EXPECT_NEAR(50, etb.getOpenLoop(100).value_or(-1), EPS2D);
}

TEST(etbWastegate2, sensorInit) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);

	engineConfiguration->wastegatePositionSensor = EFI_ADC_NONE;
	engineConfiguration->wastegate2PositionSensor = EFI_ADC_4;
	engineConfiguration->wastegate2PositionClosedVoltage = 1.0f;
	engineConfiguration->wastegate2PositionOpenedVoltage = 4.0f;

	initTps();

	auto s = const_cast<Sensor*>(Sensor::getSensorOfType(SensorType::WastegatePosition2));
	ASSERT_NE(nullptr, s);

	static_cast<FunctionalSensor*>(s)->postRawValue(2.5f, getTimeNowNt());
	auto res = s->get();
	EXPECT_TRUE(res.Valid);
	EXPECT_NEAR(50.0f, res.Value, EPS2D);

	// first wastegate is not configured and must stay absent
	EXPECT_EQ(nullptr, Sensor::getSensorOfType(SensorType::WastegatePosition));

	EXPECT_NO_FATAL_ERROR(deinitTps());
}

TEST(etbWastegate2, sensorNotConfigured) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);

	engineConfiguration->wastegate2PositionSensor = EFI_ADC_NONE;

	EXPECT_NO_FATAL_ERROR(initTps());
	EXPECT_EQ(nullptr, Sensor::getSensorOfType(SensorType::WastegatePosition2));
}

TEST(etbWastegate2, sensorCalibrationTooClose) {
	EngineTestHelper eth(engine_type_e::TEST_ENGINE);

	engineConfiguration->wastegate2PositionSensor = EFI_ADC_4;
	engineConfiguration->wastegate2PositionClosedVoltage = 1.0f;
	engineConfiguration->wastegate2PositionOpenedVoltage = 1.2f;

	EXPECT_FATAL_ERROR(initTps());
	Sensor::resetRegistry();
}
