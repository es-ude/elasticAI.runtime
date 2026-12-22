#include <unity.h>

#include "SpiUnitTest.h"
#include "bmi323_defs.h"
#include "bmi3_defs.h"
#include "eai/sensor/Bmi323.h"

#define FEATURE_ENGINE_ENABLED 0x0001

static spiConfiguration_t spi;
static bmi323SensorConfiguration_t sensor;

static void prepareWorkingSensor(void) {
  spiUnittestSetRegister(BMI3_REG_CHIP_ID, BMI323_CHIP_ID);
  spiUnittestSetRegister(BMI3_REG_FEATURE_IO1, FEATURE_ENGINE_ENABLED);
}

static void initializeSensor(void) {
  prepareWorkingSensor();
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323Init(&sensor, &spi));
}

void setUp(void) {
  spiUnittestReset();
  sensor = (bmi323SensorConfiguration_t){0};
}

void tearDown(void) {}

/* region conversions */

static void lsbToMps2ConvertsOneG(void) {
  float result = 0;

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323LsbToMps2(2048, BMI3_ACC_RANGE_16G, 16, &result));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 9.80665f, result);
}

static void lsbToMps2KeepsSign(void) {
  float result = 0;

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323LsbToMps2(-2048, BMI3_ACC_RANGE_16G, 16, &result));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -9.80665f, result);
}

static void lsbToMps2ScalesEveryRange(void) {
  const uint8_t ranges[] = {BMI3_ACC_RANGE_2G, BMI3_ACC_RANGE_4G, BMI3_ACC_RANGE_8G,
                            BMI3_ACC_RANGE_16G};
  const float maximum[] = {2.0f, 4.0f, 8.0f, 16.0f};

  for (size_t index = 0; index < 4; index++) {
    float result = 0;
    TEST_ASSERT_EQUAL(BMI323_OK, bmi323LsbToMps2(16384, ranges[index], 16, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, maximum[index] / 2.0f * 9.80665f, result);
  }
}

static void lsbToDpsScalesEveryRange(void) {
  const uint8_t ranges[] = {BMI3_GYR_RANGE_125DPS, BMI3_GYR_RANGE_250DPS, BMI3_GYR_RANGE_500DPS,
                            BMI3_GYR_RANGE_1000DPS, BMI3_GYR_RANGE_2000DPS};
  const float maximum[] = {125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f};

  for (size_t index = 0; index < 5; index++) {
    float result = 0;
    TEST_ASSERT_EQUAL(BMI323_OK, bmi323LsbToDps(16384, ranges[index], 16, &result));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, maximum[index] / 2.0f, result);
  }
}

static void conversionsRejectUnknownRange(void) {
  float result = 0;

  TEST_ASSERT_EQUAL(BMI323_ERROR_INVALID_INPUT, bmi323LsbToMps2(1, 0xFF, 16, &result));
  TEST_ASSERT_EQUAL(BMI323_ERROR_INVALID_INPUT, bmi323LsbToDps(1, 0xFF, 16, &result));
}

static void conversionsRejectNullOutput(void) {
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323LsbToMps2(1, BMI3_ACC_RANGE_16G, 16, NULL));
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323LsbToDps(1, BMI3_GYR_RANGE_2000DPS, 16, NULL));
}

/* endregion conversions */

/* region guards */

static void initRejectsNullArguments(void) {
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323Init(NULL, &spi));
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323Init(&sensor, NULL));
}

static void registerAccessRejectsNullData(void) {
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323GetRegister(&sensor, BMI3_REG_CHIP_ID, NULL));
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323SetRegister(&sensor, BMI3_REG_CHIP_ID, NULL));
}

static void readingsRejectNullOutput(void) {
  initializeSensor();

  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323GetTemperature(&sensor, NULL));
  TEST_ASSERT_EQUAL(BMI323_ERROR_NULL_PTR, bmi323GetSensorTime(&sensor, NULL));
}

/* endregion guards */

/* region sensor access */

static void initSucceedsForBmi323(void) { initializeSensor(); }

static void initFailsForUnknownChipId(void) {
  prepareWorkingSensor();
  spiUnittestSetRegister(BMI3_REG_CHIP_ID, 0x0011);

  TEST_ASSERT_EQUAL(BMI323_ERROR_DEV_NOT_FOUND, bmi323Init(&sensor, &spi));
}

static void assertTemperature(uint16_t raw, float expected) {
  float temperature = 0;
  spiUnittestSetRegister(BMI3_REG_TEMP_DATA, raw);

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetTemperature(&sensor, &temperature));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, expected, temperature);
}

static void temperatureIsConvertedAsSignedValue(void) {
  initializeSensor();

  assertTemperature(0x0000, 23.0f);
  assertTemperature(0x0200, 24.0f);
  assertTemperature(0xFE00, 22.0f);
}

static void sensorTimeReturnsAll32Bit(void) {
  uint32_t ticks = 0;
  initializeSensor();
  spiUnittestSetRegister(BMI3_REG_SENSOR_TIME_0, 0x0001);
  spiUnittestSetRegister(BMI3_REG_SENSOR_TIME_0 + 1, 0x0100);

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetSensorTime(&sensor, &ticks));
  TEST_ASSERT_EQUAL_UINT32(0x01000001, ticks);
}

static void interruptStatusReachesCallerForBothPins(void) {
  uint16_t status = 0;
  initializeSensor();
  spiUnittestSetRegister(BMI3_REG_INT_STATUS_INT1, 0x1234);
  spiUnittestSetRegister(BMI3_REG_INT_STATUS_INT2, 0xABCD);

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetInterruptStatus(&sensor, BMI323_INTERRUPT_1, &status));
  TEST_ASSERT_EQUAL_HEX16(0x1234, status);
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetInterruptStatus(&sensor, BMI323_INTERRUPT_2, &status));
  TEST_ASSERT_EQUAL_HEX16(0xABCD, status);
}

static void interruptStatusRejectsUnknownPin(void) {
  uint16_t status = 0;
  initializeSensor();

  TEST_ASSERT_EQUAL(BMI323_ERROR_INVALID_INT_PIN,
                    bmi323GetInterruptStatus(&sensor, (bmi323InterruptRegister_t)0xFF, &status));
}

/* endregion sensor access */

int main(void) {
  UNITY_BEGIN();

  RUN_TEST(lsbToMps2ConvertsOneG);
  RUN_TEST(lsbToMps2KeepsSign);
  RUN_TEST(lsbToMps2ScalesEveryRange);
  RUN_TEST(lsbToDpsScalesEveryRange);
  RUN_TEST(conversionsRejectUnknownRange);
  RUN_TEST(conversionsRejectNullOutput);

  RUN_TEST(initRejectsNullArguments);
  RUN_TEST(registerAccessRejectsNullData);
  RUN_TEST(readingsRejectNullOutput);

  RUN_TEST(initSucceedsForBmi323);
  RUN_TEST(initFailsForUnknownChipId);
  RUN_TEST(temperatureIsConvertedAsSignedValue);
  RUN_TEST(sensorTimeReturnsAll32Bit);
  RUN_TEST(interruptStatusReachesCallerForBothPins);
  RUN_TEST(interruptStatusRejectsUnknownPin);

  return UNITY_END();
}
