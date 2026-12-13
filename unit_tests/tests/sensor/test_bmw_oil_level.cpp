#include "pch.h"

#include "bmw_oil_level.h"

namespace {

class BmwOilLevelTest : public ::testing::Test {
protected:
	EngineTestHelper eth{engine_type_e::TEST_ENGINE};
	BmwOilLevelSensor sensor;

	void SetUp() override {
		auto& cfg = engineConfiguration->bmwOilLevel;
		// 100 ms -> 0 mm, 600 ms -> 150 mm
		cfg.levelMinPulseMs = 100;
		cfg.levelMinMm = 0;
		cfg.levelMaxPulseMs = 600;
		cfg.levelMaxMm = 150;
		// 5 ms -> -40 C, 20 ms -> 160 C
		cfg.tempMinPulseMs = 5;
		cfg.tempMinC = -40;
		cfg.tempMaxPulseMs = 20;
		cfg.tempMaxC = 160;

		sensor.registerAll();

		// line idles low, give the decoder a falling edge so that the first LOW width can be measured
		sensor.onEdge(getTimeNowNt(), false);
	}

	void TearDown() override {
		sensor.unregisterAll();
	}

	// keep the line low for this long
	void low(float ms) {
		eth.moveTimeForwardUs((int)(ms * 1000));
	}

	// rising edge now, falling edge after ms
	void high(float ms) {
		sensor.onEdge(getTimeNowNt(), true);
		eth.moveTimeForwardUs((int)(ms * 1000));
		sensor.onEdge(getTimeNowNt(), false);
	}

	// LOW pause right after the previous pulse, then the DIAG pulse
	void diag(float lowMs, float diagMs) {
		low(lowMs);
		high(diagMs);
	}

	// count TEMP pulses of the given width, rising edges intervalMs apart; ends on the falling edge of the last pulse
	void tempTrain(float widthMs, float intervalMs, int count) {
		for (int i = 0; i < count; i++) {
			if (i > 0) {
				low(intervalMs - widthMs);
			}
			high(widthMs);
		}
	}

	// typical good frame: DIAG 40/40, 20 ms gap, two TEMP pulses
	void goodFrame(float tempWidthMs, float levelIntervalMs) {
		diag(40, 40);
		low(20);
		tempTrain(tempWidthMs, levelIntervalMs, 2);
	}

	SensorResult level() { return Sensor::get(SensorType::OilLevel); }
	SensorResult oilTemp() { return Sensor::get(SensorType::OilLevelSensorTemperature); }
	SensorResult rawLevel() { return Sensor::get(SensorType::OilLevelRawPulse); }
	SensorResult rawTemp() { return Sensor::get(SensorType::OilLevelTempRawPulse); }
};

}

TEST_F(BmwOilLevelTest, noSignalInitially) {
	EXPECT_FALSE(level().Valid);
	EXPECT_FALSE(oilTemp().Valid);
	EXPECT_EQ(BmwOilLevelStatus::NoSignal, sensor.getStatus());
}

TEST_F(BmwOilLevelTest, firstTempPulseGivesOnlyTemperature) {
	diag(40, 40);
	low(20);
	high(11);

	ASSERT_TRUE(oilTemp().Valid);
	// 11 ms: -40 + (11 - 5) / 15 * 200 = 40 C
	EXPECT_NEAR(40, oilTemp().Value, 0.1);
	EXPECT_NEAR(11, rawTemp().Value, 0.01);

	// no previous TEMP rise yet
	EXPECT_FALSE(level().Valid);
	EXPECT_FALSE(rawLevel().Valid);
}

TEST_F(BmwOilLevelTest, normalFrame) {
	goodFrame(11, 400);

	ASSERT_TRUE(level().Valid);
	// 400 ms: (400 - 100) / 500 * 150 = 90 mm
	EXPECT_NEAR(90, level().Value, 0.1);
	EXPECT_NEAR(400, rawLevel().Value, 0.01);
	EXPECT_NEAR(40, oilTemp().Value, 0.1);
	EXPECT_EQ(BmwOilLevelStatus::Ok, sensor.getStatus());
}

TEST_F(BmwOilLevelTest, levelAndTempAreClamped) {
	goodFrame(19.5, 95);

	// 95 ms is below the 100 ms calibration point -> clamped to 0 mm
	EXPECT_NEAR(0, level().Value, 0.1);
	EXPECT_NEAR(95, rawLevel().Value, 0.01);
	// 19.5 ms: -40 + 14.5 / 15 * 200 = 153.3 C
	EXPECT_NEAR(153.33, oilTemp().Value, 0.1);

	low(605 - 19.5);
	high(6);
	// 605 ms is above the 600 ms calibration point -> clamped to 150 mm
	EXPECT_NEAR(150, level().Value, 0.1);
	// 6 ms: -40 + 1 / 15 * 200 = -26.7 C
	EXPECT_NEAR(-26.67, oilTemp().Value, 0.1);
}

TEST_F(BmwOilLevelTest, lowOilDiagForcesZeroLevelButKeepsTemperature) {
	goodFrame(11, 400);
	ASSERT_NEAR(90, level().Value, 0.1);

	// LOW and DIAG both 30 ms -> sensor reports oil below minimum
	diag(30, 30);
	EXPECT_EQ(BmwOilLevelStatus::LowOilLevel, sensor.getStatus());
	low(20);
	tempTrain(14, 400, 2);

	ASSERT_TRUE(level().Valid);
	EXPECT_NEAR(0, level().Value, 1e-3);
	EXPECT_NEAR(0, rawLevel().Value, 1e-3);
	// 14 ms: -40 + 9 / 15 * 200 = 80 C
	EXPECT_NEAR(80, oilTemp().Value, 0.1);
	EXPECT_EQ(BmwOilLevelStatus::LowOilLevel, sensor.getStatus());

	// oil topped up
	goodFrame(11, 250);
	// 250 ms: 150 / 500 * 150 = 45 mm
	EXPECT_NEAR(45, level().Value, 0.1);
	EXPECT_EQ(BmwOilLevelStatus::Ok, sensor.getStatus());
}

TEST_F(BmwOilLevelTest, diagWindows) {
	// error DIAG grows smoothly while oil goes down: everything in [21 .. 37) is "low oil"
	diag(21.5, 21.5);
	EXPECT_EQ(BmwOilLevelStatus::LowOilLevel, sensor.getStatus());
	diag(36.5, 36.5);
	EXPECT_EQ(BmwOilLevelStatus::LowOilLevel, sensor.getStatus());
	// normal window 37..43
	diag(37.5, 37.5);
	EXPECT_EQ(BmwOilLevelStatus::Ok, sensor.getStatus());
	diag(42.5, 42.5);
	EXPECT_EQ(BmwOilLevelStatus::Ok, sensor.getStatus());
	// too long
	diag(45, 45);
	EXPECT_EQ(BmwOilLevelStatus::SignalError, sensor.getStatus());
}

TEST_F(BmwOilLevelTest, lowDiagMismatchZeroesEverything) {
	goodFrame(11, 400);
	ASSERT_NEAR(90, level().Value, 0.1);

	// LOW 30 ms vs DIAG 40 ms: broken signal
	diag(30, 40);
	EXPECT_EQ(BmwOilLevelStatus::SignalError, sensor.getStatus());
	EXPECT_NEAR(0, level().Value, 1e-3);
	EXPECT_NEAR(0, rawLevel().Value, 1e-3);
	EXPECT_NEAR(0, oilTemp().Value, 1e-3);
	EXPECT_NEAR(0, rawTemp().Value, 1e-3);

	// the first TEMP after the error starts a new interval: level stays 0
	low(20);
	high(11);
	EXPECT_NEAR(0, level().Value, 1e-3);
	EXPECT_NEAR(40, oilTemp().Value, 0.1);
	low(400 - 11);
	high(11);
	EXPECT_NEAR(90, level().Value, 0.1);
}

TEST_F(BmwOilLevelTest, tooLongDiagZeroesEverything) {
	goodFrame(11, 400);

	diag(60, 60);
	EXPECT_EQ(BmwOilLevelStatus::SignalError, sensor.getStatus());
	EXPECT_NEAR(0, level().Value, 1e-3);
	EXPECT_NEAR(0, oilTemp().Value, 1e-3);
}

TEST_F(BmwOilLevelTest, outOfRangeIntervalIsSkipped) {
	goodFrame(11, 400);
	ASSERT_NEAR(90, level().Value, 0.1);

	// 700 ms interval is above the 610 ms protocol limit: ignored, previous value kept
	low(700 - 11);
	high(11);
	EXPECT_NEAR(90, level().Value, 0.1);
	EXPECT_NEAR(400, rawLevel().Value, 0.01);

	low(300 - 11);
	high(11);
	// 300 ms: 200 / 500 * 150 = 60 mm
	EXPECT_NEAR(60, level().Value, 0.1);
}

TEST_F(BmwOilLevelTest, noisePulsesAreIgnored) {
	diag(40, 40);
	low(20);
	high(11);
	// 2 ms spike in the middle of the LEVEL interval
	low(100);
	high(2);
	low(400 - 11 - 100 - 2);
	high(11);

	EXPECT_NEAR(400, rawLevel().Value, 0.01);
	EXPECT_NEAR(90, level().Value, 0.1);
	EXPECT_EQ(BmwOilLevelStatus::Ok, sensor.getStatus());
}

TEST_F(BmwOilLevelTest, notCalibrated) {
	auto& cfg = engineConfiguration->bmwOilLevel;
	cfg.levelMaxPulseMs = 0;
	cfg.levelMinPulseMs = 0;
	cfg.tempMaxPulseMs = 0;
	cfg.tempMinPulseMs = 0;

	goodFrame(11, 400);

	// raw values are still reported
	EXPECT_NEAR(400, rawLevel().Value, 0.01);
	EXPECT_NEAR(11, rawTemp().Value, 0.01);
	EXPECT_FALSE(level().Valid);
	EXPECT_FALSE(oilTemp().Valid);
}

TEST_F(BmwOilLevelTest, timeout) {
	goodFrame(11, 400);
	ASSERT_TRUE(level().Valid);

	// no edges for longer than the 3 s timeout
	low(3500);
	EXPECT_FALSE(level().Valid);
	EXPECT_FALSE(oilTemp().Valid);
	EXPECT_EQ(BmwOilLevelStatus::NoSignal, sensor.getStatus());
}
