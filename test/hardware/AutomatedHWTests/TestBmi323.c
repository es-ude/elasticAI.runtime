#define SOURCE_FILE "BMI323-HWTEST"

#include <math.h>

#include "hardware/spi.h"
#include "pico/bootrom.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#include "unity.h"

#include "eai/Common.h"
#include "eai/hal/EnV5HwConfiguration.h"
#include "eai/hal/EnV5HwController.h"
#include "eai/hal/Sleep.h"
#include "eai/hal/Spi.h"
#include "eai/sensor/Bmi323.h"

#define DATA_READY_TIMEOUT_MS (100)

static spiConfiguration_t spi = {
    .spiInstance = BMI323_SPI_MODULE,
    .misoPin = BMI323_SPI_MISO,
    .mosiPin = BMI323_SPI_MOSI,
    .sckPin = BMI323_SPI_CLOCK,
    .csPin = BMI323_SPI_CHIP_SELECT,
    .baudrate = BMI323_SPI_BAUDRATE,
};

static bmi323SensorConfiguration_t sensor;

static void configureSensors(void) {
  bmi323FeatureConfiguration_t config[2];
  config[0].type = BMI323_ACCEL;
  config[1].type = BMI323_GYRO;
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetSensorConfiguration(&sensor, 2, config));

  config[0].cfg.acc.odr = BMI3_ACC_ODR_100HZ;
  config[0].cfg.acc.range = BMI3_ACC_RANGE_16G;
  config[0].cfg.acc.bwp = BMI3_ACC_BW_ODR_QUARTER;
  config[0].cfg.acc.avg_num = BMI3_ACC_AVG1;
  config[0].cfg.acc.acc_mode = BMI3_ACC_MODE_NORMAL;
  config[1].cfg.gyr.odr = BMI3_GYR_ODR_100HZ;
  config[1].cfg.gyr.range = BMI3_GYR_RANGE_2000DPS;
  config[1].cfg.gyr.bwp = BMI3_GYR_BW_ODR_HALF;
  config[1].cfg.gyr.avg_num = BMI3_GYR_AVG1;
  config[1].cfg.gyr.gyr_mode = BMI3_GYR_MODE_NORMAL;
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323SetSensorConfiguration(&sensor, 2, config));

  bmi323InterruptMapping_t mapping = {
      .acc_drdy_int = BMI323_INTERRUPT_1,
      .gyr_drdy_int = BMI323_INTERRUPT_1,
      .temp_drdy_int = BMI323_INTERRUPT_1,
  };
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323SetInterruptMapping(&sensor, mapping));
}

static void waitForDataReady(uint16_t dataReadyMask) {
  for (uint32_t waitedMs = 0; waitedMs < DATA_READY_TIMEOUT_MS; waitedMs++) {
    uint16_t interruptStatus = 0;
    TEST_ASSERT_EQUAL(BMI323_OK,
                      bmi323GetInterruptStatus(&sensor, BMI323_INTERRUPT_1, &interruptStatus));
    if (interruptStatus & dataReadyMask) {
      return;
    }
    sleep_for_ms(1);
  }
  TEST_FAIL_MESSAGE("sensor reported no new data");
}

/* the init performs a soft reset, so every test starts with the same configuration */
void setUp(void) {
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323Init(&sensor, &spi));
  configureSensors();
}
void tearDown(void) {}

static void init(void) {
  env5HwControllerInit();
  stdio_init_all();
  while (!stdio_usb_connected()) {
  }
  sleep_for_ms(500);

  spiInit(&spi);
}

static void chipIdIsCorrect(void) {
  uint8_t chipId[2] = {0};
  data_t idData = {.data = chipId, .length = sizeof(chipId)};

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetRegister(&sensor, BMI3_REG_CHIP_ID, &idData));
  TEST_ASSERT_EQUAL_HEX8(BMI323_CHIP_ID, chipId[0]);
}

static void configurationIsWrittenToSensor(void) {
  bmi323FeatureConfiguration_t config[1];
  config[0].type = BMI323_ACCEL;

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetSensorConfiguration(&sensor, 1, config));
  TEST_ASSERT_EQUAL_HEX8(BMI3_ACC_RANGE_16G, config[0].cfg.acc.range);
  TEST_ASSERT_EQUAL_HEX8(BMI3_ACC_BW_ODR_QUARTER, config[0].cfg.acc.bwp);
  TEST_ASSERT_EQUAL_HEX8(BMI3_ACC_MODE_NORMAL, config[0].cfg.acc.acc_mode);
}

/* the board has to lie still for the following measurements */

static void accelerationIsAboutOneG(void) {
  waitForDataReady(BMI3_INT_STATUS_ACC_DRDY);
  bmi323SensorData_t data[1];
  data[0].type = BMI323_ACCEL;
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetData(&sensor, 1, data));

  const int16_t raw[] = {data[0].sens_data.acc.x, data[0].sens_data.acc.y, data[0].sens_data.acc.z};
  float squareSum = 0;
  for (size_t axis = 0; axis < 3; axis++) {
    float mps2 = 0;
    TEST_ASSERT_EQUAL(BMI323_OK,
                      bmi323LsbToMps2(raw[axis], BMI3_ACC_RANGE_16G, sensor.resolution, &mps2));
    squareSum += mps2 * mps2;
  }
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 9.80665f, sqrtf(squareSum));
}

static void angularRateIsAboutZero(void) {
  waitForDataReady(BMI3_INT_STATUS_GYR_DRDY);
  bmi323SensorData_t data[1];
  data[0].type = BMI323_GYRO;
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetData(&sensor, 1, data));

  const int16_t raw[] = {data[0].sens_data.gyr.x, data[0].sens_data.gyr.y, data[0].sens_data.gyr.z};
  for (size_t axis = 0; axis < 3; axis++) {
    float dps = 0;
    TEST_ASSERT_EQUAL(BMI323_OK,
                      bmi323LsbToDps(raw[axis], BMI3_GYR_RANGE_2000DPS, sensor.resolution, &dps));
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 0.0f, dps);
  }
}

/* assumes the board is at room temperature */
static void temperatureIsPlausible(void) {
  float temperature = 0;

  waitForDataReady(BMI3_INT_STATUS_TEMP_DRDY);
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetTemperature(&sensor, &temperature));
  TEST_ASSERT_FLOAT_WITHIN(25.0f, 30.0f, temperature);
}

static void sensorTimeAdvances(void) {
  uint32_t start = 0;
  uint32_t end = 0;

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetSensorTime(&sensor, &start));
  sleep_for_ms(100);
  TEST_ASSERT_EQUAL(BMI323_OK, bmi323GetSensorTime(&sensor, &end));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.1f, (float)(end - start) * BMI3_SENSORTIME_RESOLUTION);
}

static void selfTestPasses(void) {
  bmi323TestResults_t results = {0};

  TEST_ASSERT_EQUAL(BMI323_OK, bmi323PerformSelfTest(&sensor, BMI3_ST_BOTH_ACC_GYR, &results));
  TEST_ASSERT_EQUAL(1, results.self_test_rslt);
  TEST_ASSERT_EQUAL(1, results.acc_sens_x_ok);
  TEST_ASSERT_EQUAL(1, results.acc_sens_y_ok);
  TEST_ASSERT_EQUAL(1, results.acc_sens_z_ok);
  TEST_ASSERT_EQUAL(1, results.gyr_sens_x_ok);
  TEST_ASSERT_EQUAL(1, results.gyr_sens_y_ok);
  TEST_ASSERT_EQUAL(1, results.gyr_sens_z_ok);
}

static void gyroscopeCalibrationSucceeds(void) {
  bmi323SelfCalibrationResults_t calibration = {0};

  TEST_ASSERT_EQUAL(BMI323_OK,
                    bmi323PerformGyroscopeSelfCalibration(&sensor, BMI3_SC_OFFSET_EN,
                                                          BMI3_SC_APPLY_CORR_EN, &calibration));
  TEST_ASSERT_EQUAL(1, calibration.gyro_sc_rslt);
}

static void deInit(void) { rom_reset_usb_boot(0, 0); }

int main(void) {
  init();
  UNITY_BEGIN();
  RUN_TEST(chipIdIsCorrect);
  RUN_TEST(configurationIsWrittenToSensor);
  RUN_TEST(accelerationIsAboutOneG);
  RUN_TEST(angularRateIsAboutZero);
  RUN_TEST(temperatureIsPlausible);
  RUN_TEST(sensorTimeAdvances);
  RUN_TEST(selfTestPasses);
  RUN_TEST(gyroscopeCalibrationSucceeds);
  UNITY_END();
  deInit();
}
