#define SOURCE_FILE "ADXL345B-HWTEST"

#include "hardware/i2c.h"
#include "pico/bootrom.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#include "unity.h"

#include "eai/Common.h"
#include "eai/hal/I2c.h"
#include "eai/sensor/Adxl345b.h"
#include "eai/sensor/Adxl345bTypedefs.h"

static i2cConfiguration_t i2cConfig = {
    .i2cInstance = i2c1,
    .frequency = 400000,
    .sdaPin = 6,
    .sclPin = 7,
};

static adxl345bSensorConfiguration_t sensor = {
    .i2c_slave_address = ADXL345B_I2C_ALTERNATE_ADDRESS,
    .i2c_host = i2c1,
};

static float absf(float value) { return value < 0 ? -value : value; }

/* read a register directly via I2C, independent of the driver's own read/write helpers */
static uint8_t readRegister(adxl345bRegister_t registerToRead) {
  uint8_t registerAddress = registerToRead;
  uint8_t value = 0;
  TEST_ASSERT_EQUAL_HEX8(I2C_NO_ERROR, i2cWriteCommand(sensor.i2c_host, sensor.i2c_slave_address,
                                                       &registerAddress, 1));
  TEST_ASSERT_EQUAL_HEX8(I2C_NO_ERROR,
                         i2cReadData(sensor.i2c_host, sensor.i2c_slave_address, &value, 1));
  return value;
}

void setUp(void) {}
/* tests below change sensor registers, so restore the default configuration afterwards */
void tearDown(void) { (void)adxl345bInit(sensor); }

void init(void) {
  stdio_init_all();
  while (!stdio_usb_connected()) {
  }
  sleep_ms(500);

  TEST_ASSERT_EQUAL_HEX8(I2C_NO_ERROR, i2cInit(&i2cConfig));
}

void sensorInitSucceeds(void) { TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bInit(sensor)); }

void serialNumberIsCorrect(void) {
  uint8_t serialNumber = 0;
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bReadSerialNumber(sensor, &serialNumber));
  TEST_ASSERT_EQUAL_HEX8(0xE5, serialNumber);
}

/* Regression tests: the driver once wrote 0 instead of "old | mask" when setting register bits,
 * which put the sensor into standby (no new samples, self test hung) and wiped DATA_FORMAT. */

void activateMeasurementModeSetsMeasureBit(void) {
  /* put sensor into standby first */
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bWriteConfigurationToSensor(
                                                sensor, ADXL345B_REGISTER_POWER_CONTROL, 0));

  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bActivateMeasurementMode(sensor));

  TEST_ASSERT_BITS_HIGH(ADXL345B_BITMASK_MEASURE, readRegister(ADXL345B_REGISTER_POWER_CONTROL));
}

void setFullResolutionModeSetsBitAndKeepsOtherBits(void) {
  /* 16G range, full resolution off */
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bWriteConfigurationToSensor(
                                                sensor, ADXL345B_REGISTER_DATA_FORMAT, 0b00000011));

  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bSetFullResolutionMode(sensor));

  uint8_t dataFormat = readRegister(ADXL345B_REGISTER_DATA_FORMAT);
  TEST_ASSERT_BITS_HIGH(ADXL345B_BITMASK_FULL_RES, dataFormat);
  TEST_ASSERT_EQUAL_HEX8(0b00000011, dataFormat & ADXL345B_BITMASK_RANGE);
}

void changeMeasurementRangeWritesRangeBits(void) {
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR,
                         adxl345bChangeMeasurementRange(sensor, ADXL345B_16G_RANGE));
  TEST_ASSERT_EQUAL_HEX8(0b00000011,
                         readRegister(ADXL345B_REGISTER_DATA_FORMAT) & ADXL345B_BITMASK_RANGE);

  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR,
                         adxl345bChangeMeasurementRange(sensor, ADXL345B_4G_RANGE));
  TEST_ASSERT_EQUAL_HEX8(0b00000001,
                         readRegister(ADXL345B_REGISTER_DATA_FORMAT) & ADXL345B_BITMASK_RANGE);

  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR,
                         adxl345bChangeMeasurementRange(sensor, ADXL345B_2G_RANGE));
  TEST_ASSERT_EQUAL_HEX8(0b00000000,
                         readRegister(ADXL345B_REGISTER_DATA_FORMAT) & ADXL345B_BITMASK_RANGE);
}

void gValuesSumIsAboutOneG(void) {
  float x = 0, y = 0, z = 0;
  adxl345bRawData_t rawData;

  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bGetSingleMeasurement(sensor, &rawData));
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bConvertDataXYZ(sensor, &x, &y, &z, rawData));

  /* datasheet tolerance is about 0.2G per axis, so allow 0.6G on the sum */
  float sumOfAxis = absf(x) + absf(y) + absf(z);
  TEST_ASSERT_FLOAT_WITHIN(0.6f, 1.0f, sumOfAxis);
}

void selfTestPasses(void) {
  int deltaX, deltaY, deltaZ;
  adxl345bErrorCode_t errorCode = adxl345bPerformSelfTest(sensor, &deltaX, &deltaY, &deltaZ);
  PRINT("Self test deltas: X: %iLSB, Y: %iLSB, Z: %iLSB", deltaX, deltaY, deltaZ);
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, errorCode);
}

void calibrationSucceeds(void) {
  TEST_ASSERT_EQUAL_HEX8(ADXL345B_NO_ERROR, adxl345bRunSelfCalibration(sensor));
}

void deInit(void) { rom_reset_usb_boot(0, 0); }

int main(void) {
  init();
  UNITY_BEGIN();
  RUN_TEST(sensorInitSucceeds);
  RUN_TEST(serialNumberIsCorrect);
  /* register tests run before the self test, so a regression fails here instead of hanging there */
  RUN_TEST(activateMeasurementModeSetsMeasureBit);
  RUN_TEST(setFullResolutionModeSetsBitAndKeepsOtherBits);
  RUN_TEST(changeMeasurementRangeWritesRangeBits);
  RUN_TEST(gValuesSumIsAboutOneG);
  RUN_TEST(selfTestPasses);
  RUN_TEST(calibrationSucceeds);
  UNITY_END();
  deInit();
}
