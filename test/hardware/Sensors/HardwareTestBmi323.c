#define SOURCE_FILE "HW-TEST-BMI323"

#include <math.h>

#include "hardware/spi.h"
#include "pico/bootrom.h"
#include "pico/stdio.h"
#include "pico/stdio_usb.h"

#include "eai/Common.h"
#include "eai/hal/EnV5HwConfiguration.h"
#include "eai/hal/EnV5HwController.h"
#include "eai/hal/Sleep.h"
#include "eai/hal/Spi.h"
#include "eai/hal/SpiTypedefs.h"
#include "eai/sensor/Bmi323.h"

#define DATA_READY_TIMEOUT_MS (100)

/* expected values for a board at rest */
#define STANDARD_GRAVITY_MPS2 (9.80665f)
#define GRAVITY_TOLERANCE_MPS2 (1.0f)
#define ANGULAR_RATE_TOLERANCE_DPS (5.0f)

spiConfiguration_t spi = {
    .spiInstance = BMI323_SPI_MODULE,
    .misoPin = BMI323_SPI_MISO,
    .mosiPin = BMI323_SPI_MOSI,
    .sckPin = BMI323_SPI_CLOCK,
    .csPin = BMI323_SPI_CHIP_SELECT,
    .baudrate = BMI323_SPI_BAUDRATE,
};

bmi323SensorConfiguration_t bmi323[1];

/* region HELPER */

static bool isOk(bmi323ErrorCode_t errorCode) {
  if (errorCode == BMI323_OK) {
    return true;
  }
  PRINT("  \033[0;31mFAILED\033[0m; bmi323_ERROR: %02X", errorCode);
  return false;
}

static void printResult(bool passed) {
  PRINT(passed ? "  \033[0;32mPASSED\033[0m" : "  \033[0;31mFAILED\033[0m");
}

static bool waitForDataReady(uint16_t dataReadyMask) {
  for (uint32_t waitedMs = 0; waitedMs < DATA_READY_TIMEOUT_MS; waitedMs++) {
    uint16_t interruptStatus = 0;
    if (!isOk(bmi323GetInterruptStatus(bmi323, BMI323_INTERRUPT_1, &interruptStatus))) {
      return false;
    }
    if (interruptStatus & dataReadyMask) {
      return true;
    }
    sleep_for_ms(1);
  }
  PRINT("  \033[0;31mFAILED\033[0m; no new data");
  return false;
}

/* endregion HELPER */

/* region INITIALIZATION */

static void initializeBmi323(void) {
  while (1) {
    bmi323ErrorCode_t errorCode = bmi323Init(bmi323, &spi);
    if (errorCode == BMI323_OK) {
      PRINT("Initialised BMI323.");
      break;
    }
    PRINT("Initialise BMI323 failed; bmi323_ERROR: %02X", errorCode);
    sleep_for_ms(500);
  }
}

static void initializeAccelerometer(void) {
  bmi323FeatureConfiguration_t config[1];
  config[0].type = BMI323_ACCEL;
  if (!isOk(bmi323GetSensorConfiguration(bmi323, 1, config))) {
    return;
  }
  config[0].cfg.acc.odr = BMI3_ACC_ODR_100HZ;
  config[0].cfg.acc.range = BMI3_ACC_RANGE_16G;
  config[0].cfg.acc.bwp = BMI3_ACC_BW_ODR_QUARTER;
  config[0].cfg.acc.avg_num = BMI3_ACC_AVG1;
  config[0].cfg.acc.acc_mode = BMI3_ACC_MODE_NORMAL;
  if (isOk(bmi323SetSensorConfiguration(bmi323, 1, config))) {
    PRINT("Accelerometer configured.");
  }
}

static void initializeGyroscope(void) {
  bmi323FeatureConfiguration_t config[1];
  config[0].type = BMI323_GYRO;
  if (!isOk(bmi323GetSensorConfiguration(bmi323, 1, config))) {
    return;
  }
  config[0].cfg.gyr.odr = BMI3_GYR_ODR_100HZ;
  config[0].cfg.gyr.range = BMI3_GYR_RANGE_2000DPS;
  config[0].cfg.gyr.bwp = BMI3_GYR_BW_ODR_HALF;
  config[0].cfg.gyr.gyr_mode = BMI3_GYR_MODE_NORMAL;
  config[0].cfg.gyr.avg_num = BMI3_GYR_AVG1;
  if (isOk(bmi323SetSensorConfiguration(bmi323, 1, config))) {
    PRINT("Gyroscope configured.");
  }
}

static void mapInterrupts(void) {
  /* all sources at once: each call overwrites the complete mapping */
  bmi323InterruptMapping_t mapping = {
      .acc_drdy_int = BMI323_INTERRUPT_1,
      .gyr_drdy_int = BMI323_INTERRUPT_1,
      .temp_drdy_int = BMI323_INTERRUPT_1,
  };
  if (isOk(bmi323SetInterruptMapping(bmi323, mapping))) {
    PRINT("Interrupts mapped.");
  }
}

/* endregion INITIALIZATION */

/* region TESTS */

static void getChipId(void) {
  uint8_t chipId[2] = {0};
  data_t idData = {.data = chipId, .length = sizeof(chipId)};

  PRINT("Requesting chip ID.");
  if (!isOk(bmi323GetRegister(bmi323, BMI3_REG_CHIP_ID, &idData))) {
    return;
  }
  PRINT("  Expected: 0x%02X, Actual: 0x%02X", BMI323_CHIP_ID, chipId[0]);
  printResult(chipId[0] == BMI323_CHIP_ID);
}

static void getAccelerometerValues(void) {
  PRINT("Requesting acceleration, do not move the board.");
  if (!waitForDataReady(BMI3_INT_STATUS_ACC_DRDY)) {
    return;
  }
  bmi323SensorData_t data[1];
  data[0].type = BMI323_ACCEL;
  if (!isOk(bmi323GetData(bmi323, 1, data))) {
    return;
  }
  const int16_t raw[] = {data[0].sens_data.acc.x, data[0].sens_data.acc.y, data[0].sens_data.acc.z};
  float mps2[3];
  for (size_t axis = 0; axis < 3; axis++) {
    if (!isOk(bmi323LsbToMps2(raw[axis], BMI3_ACC_RANGE_16G, bmi323[0].resolution, &mps2[axis]))) {
      return;
    }
  }
  PRINT("  Raw: X=%i, Y=%i, Z=%i", raw[0], raw[1], raw[2]);
  PRINT("  MPS2: X=%4.2f, Y=%4.2f, Z=%4.2f", mps2[0], mps2[1], mps2[2]);

  /* at rest only gravity acts on the sensor, independent of the orientation */
  float magnitude = sqrtf(mps2[0] * mps2[0] + mps2[1] * mps2[1] + mps2[2] * mps2[2]);
  PRINT("  Expected: %4.2f +- %4.2f, Actual: %4.2f", STANDARD_GRAVITY_MPS2, GRAVITY_TOLERANCE_MPS2,
        magnitude);
  printResult(fabsf(magnitude - STANDARD_GRAVITY_MPS2) <= GRAVITY_TOLERANCE_MPS2);
}

static void getGyroscopeValues(void) {
  PRINT("Requesting angular rate, do not move the board.");
  if (!waitForDataReady(BMI3_INT_STATUS_GYR_DRDY)) {
    return;
  }
  bmi323SensorData_t data[1];
  data[0].type = BMI323_GYRO;
  if (!isOk(bmi323GetData(bmi323, 1, data))) {
    return;
  }
  const int16_t raw[] = {data[0].sens_data.gyr.x, data[0].sens_data.gyr.y, data[0].sens_data.gyr.z};
  float dps[3];
  for (size_t axis = 0; axis < 3; axis++) {
    if (!isOk(
            bmi323LsbToDps(raw[axis], BMI3_GYR_RANGE_2000DPS, bmi323[0].resolution, &dps[axis]))) {
      return;
    }
  }
  PRINT("  Raw: X=%i, Y=%i, Z=%i", raw[0], raw[1], raw[2]);
  PRINT("  DPS: X=%4.2f, Y=%4.2f, Z=%4.2f", dps[0], dps[1], dps[2]);

  bool isStill = true;
  for (size_t axis = 0; axis < 3; axis++) {
    isStill = isStill && fabsf(dps[axis]) <= ANGULAR_RATE_TOLERANCE_DPS;
  }
  PRINT("  Expected: 0 +- %4.2f on each axis", ANGULAR_RATE_TOLERANCE_DPS);
  printResult(isStill);
}

static void getTemperature(void) {
  float temperature = 0;
  uint32_t sensorTime = 0;

  PRINT("Requesting temperature.");
  if (!waitForDataReady(BMI3_INT_STATUS_TEMP_DRDY) ||
      !isOk(bmi323GetTemperature(bmi323, &temperature)) ||
      !isOk(bmi323GetSensorTime(bmi323, &sensorTime))) {
    return;
  }
  PRINT("  %f°C at %.4fs", temperature, (double)sensorTime * BMI3_SENSORTIME_RESOLUTION);
}

static void runCalibration(void) {
  bmi323SelfCalibrationResults_t calibration;

  PRINT("Start gyroscope calibration, do not move the board.");
  if (isOk(bmi323PerformGyroscopeSelfCalibration(bmi323, BMI3_SC_OFFSET_EN, BMI3_SC_APPLY_CORR_EN,
                                                 &calibration))) {
    PRINT("  Calibration result: %X", calibration.gyro_sc_rslt);
  }
}

static void enterBootMode(void) { reset_usb_boot(0, 0); }

/* endregion TESTS */

static void printMenu(void) {
  PRINT("Please enter to request i (chip ID), a (acceleration), g (gyroscope), "
        "t (temperature), c (calibration) or b (Boot mode)");
}

int main(void) {
  env5HwControllerInit();

  /* enable print to console */
  stdio_init_all();
  // wait for user console to connect
  while (!stdio_usb_connected()) {
  }
  sleep_for_ms(500);

  PRINT("===== START SPI INIT =====");
  spiInit(&spi);

  PRINT("===== START BMI323 INIT =====");
  initializeBmi323();
  initializeAccelerometer();
  initializeGyroscope();
  mapInterrupts();

  PRINT("===== START TEST =====");
  printMenu();
  while (1) {
    int input = getchar_timeout_us(10000000); /* 10 seconds wait */

    switch (input) {
    case 'i':
      getChipId();
      break;
    case 'a':
      getAccelerometerValues();
      break;
    case 'g':
      getGyroscopeValues();
      break;
    case 't':
      getTemperature();
      break;
    case 'c':
      runCalibration();
      break;
    case 'b':
      enterBootMode();
      break;
    default:
      printMenu();
      break;
    }
  }

  return 0;
}
