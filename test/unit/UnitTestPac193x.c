#include <stdint.h>
#include <string.h>

#include "unity.h"

#include "I2cUnitTest.h"
#include "eai/hal/Gpio.h"
#include "eai/sensor/Pac193x.h"

i2cErrorCode_t i2cUnittestReadCommandPass(uint8_t *readBuffer, uint8_t sizeOfReadBuffer,
                                          uint8_t slaveAddress, i2c_inst_t *i2cHost);

i2cErrorCode_t i2cUnittestReadCommandPass(uint8_t *readBuffer, uint8_t sizeOfReadBuffer,
                                          uint8_t slaveAddress, i2c_inst_t *i2cHost) {
  /* generate sample data without any real world connection to test
   * implementation */
  i2cUnittestWriteByteMultipleTimes(readBuffer, sizeOfReadBuffer, byteZero);

  return 0x00;
}

/* region CONSTANTS */

/*! Denominator for unipolar voltage measurement: 2^{16} = 65536 */
static const float pac193xInternalUnipolarVoltageDenominator = (float)(1U << 16);

/*! Denominator for unipolar power measurement: 2^{32} = 4294967296
 *
 * \Information This denominator is 2^{28} according to the datasheet,
 *            however testing has shown that 2^{32} is actually correct
 */
static const float pac193xInternalUnipolarPowerDenominator = (float)(1ULL << 32);

/*! Denominator for energy measurement: 2^28 = 268435456 */
static const float pac193xInternalEnergyDenominator = (float)(1ULL << 28);

static pac193xSensorConfiguration_t SENSOR = {
    .usedChannels = {.uint_channelsInUse = 0b00000010},
    .rSense = {0, 0.82f, 0, 0},
    .powerPin = -1,
    .i2c_slave_address = 0x11,
    .sampleRate = PAC193X_8_SAMPLES_PER_SEC,
};

static uint8_t usedChannelIndex = 1;

/* endregion */

void setUp(void) {
  /* Default: Point to Pass */
  i2cUnittestWriteCommand = i2cUnittestWriteCommandPass;
  i2cUnittestReadCommand = i2cUnittestReadCommandPass;

  pac193xSetChannelsInUse(SENSOR);
}

void tearDown(void) {}

/* region pac193x_GetSensorInfo */

void pac193xGetSensorInfoReturnSendCommandErrorIfHardwareFails(void) {
  pac193xSensorId_t info;
  i2cUnittestWriteCommand = i2cUnittestWriteCommandHardwareDefect;
  pac193xErrorCode_t errorCode = pac193xGetSensorInfo(SENSOR, &info);
  TEST_ASSERT_EQUAL_UINT8(PAC193X_SEND_COMMAND_ERROR, errorCode);
}

void pac193xGetSensorInfoReturnSendCommandErrorIfAckMissing(void) {
  pac193xSensorId_t info;
  i2cUnittestWriteCommand = i2cUnittestWriteCommandAckMissing;

  pac193xErrorCode_t errorCode = pac193xGetSensorInfo(SENSOR, &info);
  TEST_ASSERT_EQUAL_UINT8(PAC193X_SEND_COMMAND_ERROR, errorCode);
}

void pac193xGetSensorInfoReturnReceiveDataErrorIfHardwareFails(void) {
  pac193xSensorId_t info;
  i2cUnittestReadCommand = i2cUnittestReadCommandHardwareDefect;

  pac193xErrorCode_t errorCode = pac193xGetSensorInfo(SENSOR, &info);
  TEST_ASSERT_EQUAL_UINT8(PAC193X_RECEIVE_DATA_ERROR, errorCode);
}

void pac193xGetSensorInfoReturnReceiveDataErrorIfAckMissing(void) {
  pac193xSensorId_t info;
  i2cUnittestReadCommand = i2cUnittestReadCommandAckMissing;

  pac193xErrorCode_t errorCode = pac193xGetSensorInfo(SENSOR, &info);
  TEST_ASSERT_EQUAL_UINT8(PAC193X_RECEIVE_DATA_ERROR, errorCode);
}

void pac193xGetSensorInfoReadSuccessful(void) {
  pac193xSensorId_t info;

  pac193xErrorCode_t errorCode = pac193xGetSensorInfo(SENSOR, &info);
  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

void pac193xGetSensorInfoReadCorrectValue(void) {
  pac193xSensorId_t expectedInfo, actualInfo;

  expectedInfo.product_id = byteZero;
  expectedInfo.manufacturer_id = byteZero;
  expectedInfo.revision_id = byteZero;

  pac193xGetSensorInfo(SENSOR, &actualInfo);

  TEST_ASSERT_EQUAL_UINT8(expectedInfo.product_id, actualInfo.product_id);
  TEST_ASSERT_EQUAL_UINT8(expectedInfo.manufacturer_id, actualInfo.manufacturer_id);
  TEST_ASSERT_EQUAL_UINT8(expectedInfo.revision_id, actualInfo.revision_id);
}

void pac193xMemoryNotPassedToGetSensorInfoRemainsUntouched(void) {
  uint8_t memory[512];
  pac193xSensorId_t info;

  memset(memory, 0, 512);

  pac193xGetSensorInfo(SENSOR, &info);

  TEST_ASSERT_EACH_EQUAL_UINT8(0, memory, 512);
}

/* endregion */
/* region pac193x_GetMeasurementForChannel */

void testAssertUint64tEquals(void) {
  uint64_t expected = 0x0000BEBEBEBEBEBE;
  uint64_t actual = ((uint64_t)byteZero << 40) | ((uint64_t)byteZero << 32) |
                    ((uint64_t)byteZero << 24) | ((uint64_t)byteZero << 16) |
                    ((uint64_t)byteZero << 8) | (uint64_t)byteZero;

  TEST_ASSERT_EQUAL_UINT64(expected, actual);
}

void pac193xGetMeasurementForChannelReturnSendCommandErrorIfHardwareFails(void) {
  float result;
  i2cUnittestWriteCommand = i2cUnittestWriteCommandHardwareDefect;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSOURCE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_SEND_COMMAND_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReturnSendCommandErrorIfAckMissing(void) {
  float result;
  i2cUnittestWriteCommand = i2cUnittestWriteCommandAckMissing;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSOURCE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_SEND_COMMAND_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReturnReceiveDataErrorIfHardwareFails(void) {
  float result;
  i2cUnittestReadCommand = i2cUnittestReadCommandHardwareDefect;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSOURCE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_RECEIVE_DATA_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReturnReceiveDataErrorIfAckMissing(void) {
  float result;
  i2cUnittestReadCommand = i2cUnittestReadCommandAckMissing;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSOURCE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_RECEIVE_DATA_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReturnInvalidChannelErrorIfChannelWrong(void) {
  float result;
  i2cUnittestReadCommand = i2cUnittestReadCommandAckMissing;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, 0x10, PAC193X_VSOURCE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_INVALID_CHANNEL, errorCode);
}

/* region V_SOURCE */
void pac193xGetMeasurementForChannelReadSuccessfulValueVsource(void) {
  float result;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSOURCE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReadCorrectValueVsource(void) {
  float expectedValue = 0, actualValue = 0;

  uint64_t expected_rawValue = ((uint64_t)byteZero << 8) | (uint64_t)byteZero;
  expectedValue =
      (32.0f * (((float)expected_rawValue) / pac193xInternalUnipolarVoltageDenominator));

  pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSOURCE, &actualValue);

  TEST_ASSERT_EQUAL_FLOAT(expectedValue, actualValue);
}
/* endregion V_SOURCE */

/* region V_SENSE */
void pac193xGetMeasurementForChannelReadSuccessfulValueVsense(void) {
  float result;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSENSE, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReadCorrectValueVsense(void) {
  float expectedValue = 0, actualValue = 0;

  uint64_t expected_rawValue = ((uint64_t)byteZero << 8) | (uint64_t)byteZero;
  expectedValue = 0.1f * ((float)expected_rawValue) / pac193xInternalUnipolarVoltageDenominator;

  pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_VSENSE, &actualValue);

  TEST_ASSERT_EQUAL_FLOAT(expectedValue, actualValue);
}
/* endregion V_SENSE */

/* region CURRENT */
void pac193xGetMeasurementForChannelReadSuccessfulValueCurrent(void) {
  float result;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_CURRENT, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReadCorrectValueCurrent(void) {
  float expectedValue = 0, actualValue = 0;

  uint64_t expected_rawValue = ((uint64_t)byteZero << 8) | (uint64_t)byteZero;
  float FSC = 0.1f / SENSOR.rSense[usedChannelIndex];
  expectedValue = FSC * (((float)expected_rawValue) / pac193xInternalUnipolarVoltageDenominator);

  pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_CURRENT, &actualValue);

  TEST_ASSERT_EQUAL_FLOAT(expectedValue, actualValue);
}
/* endregion CURRENT */

/* region POWER */
void pac193xGetMeasurementForChannelReadSuccessfulValuePower(void) {
  float result;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_ENERGY, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReadCorrectValuePower(void) {
  float expectedValue = 0, actualValue = 0;

  uint64_t rawValue = (((uint64_t)byteZero << 24) | ((uint64_t)byteZero << 16) |
                       ((uint64_t)byteZero << 8) | (uint64_t)byteZero);
  float expectedRawValue = (float)rawValue;
  float powerFSR = 3.2f / SENSOR.rSense[usedChannelIndex];
  float pProp = expectedRawValue / pac193xInternalUnipolarPowerDenominator;
  expectedValue = powerFSR * pProp;

  pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_POWER, &actualValue);

  TEST_ASSERT_EQUAL_FLOAT(expectedValue, actualValue);
}
/* endregion POWER */

/* region ENERGY */

void pac193xGetMeasurementForChannelReadSuccessfulValueEnergy(void) {
  float result;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_ENERGY, &result);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

void pac193xGetMeasurementForChannelReadCorrectValueEnergy(void) {
  float expectedValue = 0, actualValue = 0;

  uint64_t expected_rawValue =
      (((uint64_t)byteZero << 40) | ((uint64_t)byteZero << 32) | (uint64_t)byteZero << 24) |
      ((uint64_t)byteZero << 16) | ((uint64_t)byteZero << 8) | (uint64_t)byteZero;

  float powerFSR = 3.2f / SENSOR.rSense[usedChannelIndex];
  /* rate comes from CTRL_LAT of the sensor: byteZero >> 6 => 64 samples/s */
  expectedValue = (float)expected_rawValue * powerFSR / (pac193xInternalEnergyDenominator * 64.0f);

  pac193xGetMeasurementForChannel(SENSOR, PAC193X_CHANNEL02, PAC193X_ENERGY, &actualValue);

  TEST_ASSERT_EQUAL_FLOAT(expectedValue, actualValue);
}
/* endregion ENERGY */

/* endregion */
/* region pac193x_GetAllMeasurementsForChannel */

void pac193xGetAllMeasurementsForChannelReturnSendCommandErrorIfHardwareFails(void) {
  pac193xMeasurements_t measurements;
  i2cUnittestWriteCommand = i2cUnittestWriteCommandHardwareDefect;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementsForChannel(SENSOR, PAC193X_CHANNEL02, &measurements);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_SEND_COMMAND_ERROR, errorCode);
}

void pac193xGetAllMeasurementsForChannelReturnSendCommandErrorIfAckMissing(void) {
  pac193xMeasurements_t measurements;
  i2cUnittestWriteCommand = i2cUnittestWriteCommandAckMissing;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementsForChannel(SENSOR, PAC193X_CHANNEL02, &measurements);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_SEND_COMMAND_ERROR, errorCode);
}

void pac193xGetAllMeasurementsForChannelReturnReceiveDataErrorIfHardwareFails(void) {
  pac193xMeasurements_t measurements;
  i2cUnittestReadCommand = i2cUnittestReadCommandHardwareDefect;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementsForChannel(SENSOR, PAC193X_CHANNEL02, &measurements);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_RECEIVE_DATA_ERROR, errorCode);
}

void pac193xGetAllMeasurementsForChannelReturnReceiveDataErrorIfAckMissing(void) {
  pac193xMeasurements_t measurements;
  i2cUnittestReadCommand = i2cUnittestReadCommandAckMissing;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementsForChannel(SENSOR, PAC193X_CHANNEL02, &measurements);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_RECEIVE_DATA_ERROR, errorCode);
}

void pac193xGetAllMeasurementsForChannelReadSuccessful(void) {
  pac193xMeasurements_t measurements;

  pac193xErrorCode_t errorCode =
      pac193xGetMeasurementsForChannel(SENSOR, PAC193X_CHANNEL02, &measurements);

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, errorCode);
}

/* endregion */

/* region FAKE_CHIP
 * register-level model of the PAC1934: register pointer, register widths,
 * auto-increment and skipping of disabled channels (datasheet DS20005850E)
 */

extern uint64_t sleepUnittestTotalMs;
extern int gpioUnittestSetPinCalls;
extern gpioPinMode_t gpioUnittestLastMode;

static uint8_t fakeRegisters[256][6];
static uint8_t fakePointer;

static uint8_t fakeWidth(uint8_t reg) {
  if (reg == 0x02) {
    return 3;
  }
  if (reg >= 0x03 && reg <= 0x06) {
    return 6;
  }
  if (reg >= 0x07 && reg <= 0x16) {
    return 2;
  }
  if (reg >= 0x17 && reg <= 0x1A) {
    return 4;
  }
  return 1;
}

static bool fakeIsSkipped(uint8_t reg) {
  if (reg < 0x03 || reg > 0x06 || (fakeRegisters[0x1C][0] & 0x02)) {
    return false;
  }
  return fakeRegisters[0x1C][0] & (0x80 >> (reg - 0x03));
}

static i2cErrorCode_t fakeWrite(const uint8_t *commandBuffer, uint16_t sizeOfCommandBuffer,
                                uint8_t slaveAddress, i2c_inst_t *i2cHost) {
  fakePointer = commandBuffer[0];
  if (sizeOfCommandBuffer == 2) {
    fakeRegisters[fakePointer][0] = commandBuffer[1];
  }
  return I2C_NO_ERROR;
}

static i2cErrorCode_t fakeRead(uint8_t *readBuffer, uint8_t sizeOfReadBuffer, uint8_t slaveAddress,
                               i2c_inst_t *i2cHost) {
  uint8_t reg = fakePointer;
  uint8_t offset = 0;
  for (uint8_t index = 0; index < sizeOfReadBuffer; index++) {
    while (fakeIsSkipped(reg)) {
      reg++;
    }
    readBuffer[index] = fakeRegisters[reg][offset];
    if (++offset == fakeWidth(reg)) {
      offset = 0;
      reg++;
    }
  }
  return I2C_NO_ERROR;
}

static void fakeSetRegister(uint8_t reg, uint64_t value) {
  for (uint8_t index = 0; index < fakeWidth(reg); index++) {
    fakeRegisters[reg][index] = value >> (8 * (fakeWidth(reg) - 1 - index));
  }
}

static pac193xSensorConfiguration_t fakeSensor(uint8_t usedChannels) {
  memset(fakeRegisters, 0, sizeof(fakeRegisters));
  i2cUnittestWriteCommand = fakeWrite;
  i2cUnittestReadCommand = fakeRead;
  pac193xSensorConfiguration_t sensor = {
      .usedChannels = {.uint_channelsInUse = usedChannels},
      .rSense = {0.5f, 1.0f, 2.0f, 4.0f},
      .powerPin = 7,
      .i2c_slave_address = 0x11,
  };
  return sensor;
}

/* raw value 2^28 * n results in n * 3.2 / (rSense * sampleRate) Ws */
static float expectedEnergy(float n, float rSense, float sampleRate) {
  return n * 3.2f / (rSense * sampleRate);
}

static void fakeSetAccumulators(void) {
  fakeSetRegister(0x02, 1234);
  for (uint8_t channel = 0; channel < 4; channel++) {
    fakeSetRegister(0x03 + channel, (uint64_t)(channel + 1) << 28);
  }
}

void readEnergyReturnsValuesOfAllChannels(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  pac193xSetChannelsInUse(sensor);
  fakeSetAccumulators();
  pac193xEnergyMeasurements_t energy;

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, pac193xReadEnergyForAllChannels(sensor, &energy));

  TEST_ASSERT_EQUAL_UINT32(1234, energy.numberOfAccumulatedValues);
  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(1, 0.5f, 1024), energy.energyChannel1);
  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(2, 1.0f, 1024), energy.energyChannel2);
  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(3, 2.0f, 1024), energy.energyChannel3);
  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(4, 4.0f, 1024), energy.energyChannel4);
}

void readEnergyUsesSampleRateLatchedByTheSensor(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  fakeSetAccumulators();
  fakeSetRegister(0x24, PAC193X_256_SAMPLES_PER_SEC << 6);
  pac193xEnergyMeasurements_t energy;

  pac193xReadEnergyForAllChannels(sensor, &energy);

  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(1, 0.5f, 256), energy.energyChannel1);
}

void readEnergyKeepsChannelOrderIfChannelsAreDisabled(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b0101);
  pac193xSetChannelsInUse(sensor);
  fakeSetAccumulators();
  pac193xEnergyMeasurements_t energy;

  pac193xReadEnergyForAllChannels(sensor, &energy);

  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(1, 0.5f, 1024), energy.energyChannel1);
  TEST_ASSERT_EQUAL_FLOAT(0, energy.energyChannel2);
  TEST_ASSERT_EQUAL_FLOAT(expectedEnergy(3, 2.0f, 1024), energy.energyChannel3);
  TEST_ASSERT_EQUAL_FLOAT(0, energy.energyChannel4);
}

void averageCurrentIsReadFromAverageRegister(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  fakeSetRegister(0x14, 0x8000);
  pac193xMeasurements_t measurements;

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR,
                          pac193xGetAveragesForChannel(sensor, PAC193X_CHANNEL02, &measurements));

  TEST_ASSERT_EQUAL_FLOAT(0.05f, measurements.currentSense);
}

void accumulatorCountCanBeReadForEveryChannel(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  fakeSetRegister(0x02, 42);
  float count = 0;

  TEST_ASSERT_EQUAL_UINT8(
      PAC193X_NO_ERROR,
      pac193xGetMeasurementForChannel(sensor, PAC193X_CHANNEL02, PAC193X_ACCUMULATOR, &count));

  TEST_ASSERT_EQUAL_FLOAT(42, count);
}

void channelsInUseUsesBitOrderOfTheSensor(void) {
  pac193xSetChannelsInUse(fakeSensor(0b0001));
  TEST_ASSERT_EQUAL_HEX8(0x70, fakeRegisters[0x1C][0] & 0xF0);

  pac193xSetChannelsInUse(fakeSensor(0b0010));
  TEST_ASSERT_EQUAL_HEX8(0xB0, fakeRegisters[0x1C][0] & 0xF0);
}

void channelsInUseRejectsUnknownChannel(void) {
  TEST_ASSERT_EQUAL_UINT8(PAC193X_INIT_ERROR, pac193xSetChannelsInUse(fakeSensor(0b00010000)));
}

void powerUpSetsPowerDownPinHigh(void) {
  pac193xPowerUpSensor(fakeSensor(0b1111));
  TEST_ASSERT_EQUAL(GPIO_PIN_HIGH, gpioUnittestLastMode);
}

void powerDownSetsPowerDownPinLow(void) {
  pac193xPowerDownSensor(fakeSensor(0b1111));
  TEST_ASSERT_EQUAL(GPIO_PIN_LOW, gpioUnittestLastMode);
}

void powerFunctionsIgnoreMissingPowerPin(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  sensor.powerPin = -1;
  gpioUnittestSetPinCalls = 0;

  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, pac193xPowerUpSensor(sensor));
  TEST_ASSERT_EQUAL_UINT8(PAC193X_NO_ERROR, pac193xPowerDownSensor(sensor));

  TEST_ASSERT_EQUAL(0, gpioUnittestSetPinCalls);
}

void startAccumulationKeepsConfiguredSampleRate(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  pac193xSetSampleRate(sensor, PAC193X_64_SAMPLES_PER_SEC);

  pac193xStartAccumulation(sensor);

  TEST_ASSERT_EQUAL_HEX8(0b10001010, fakeRegisters[0x01][0]);
}

void startAccumulationAfterInitUses1024SamplesPerSecond(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);
  pac193xInit(sensor);

  pac193xStartAccumulation(sensor);

  TEST_ASSERT_EQUAL_HEX8(0b00001010, fakeRegisters[0x01][0]);
}

/* SLOW pin is pulled high on enV5, which forces 8 samples/s unless it is used as ALERT pin */
void initDisablesSlowPinSoThatSampleRateIsUsed(void) {
  pac193xInit(fakeSensor(0b1111));

  TEST_ASSERT_EQUAL_HEX8(0b00011000, fakeRegisters[0x01][0]);
}

void refreshWaitsUntilDataIsStable(void) {
  pac193xSensorConfiguration_t sensor = fakeSensor(0b1111);

  sleepUnittestTotalMs = 0;
  pac193xRefreshData(sensor);
  TEST_ASSERT_EQUAL_UINT64(1, sleepUnittestTotalMs);

  sleepUnittestTotalMs = 0;
  pac193xRefreshDataAndResetAccumulator(sensor);
  TEST_ASSERT_EQUAL_UINT64(1, sleepUnittestTotalMs);
}

/* endregion FAKE_CHIP */

int main(void) {
  UNITY_BEGIN();

  RUN_TEST(pac193xMemoryNotPassedToGetSensorInfoRemainsUntouched);
  RUN_TEST(pac193xGetSensorInfoReturnSendCommandErrorIfHardwareFails);
  RUN_TEST(pac193xGetSensorInfoReturnSendCommandErrorIfAckMissing);
  RUN_TEST(pac193xGetSensorInfoReturnReceiveDataErrorIfHardwareFails);
  RUN_TEST(pac193xGetSensorInfoReturnReceiveDataErrorIfAckMissing);
  RUN_TEST(pac193xGetSensorInfoReadSuccessful);
  RUN_TEST(pac193xGetSensorInfoReadCorrectValue);

  RUN_TEST(pac193xGetMeasurementForChannelReturnSendCommandErrorIfHardwareFails);
  RUN_TEST(pac193xGetMeasurementForChannelReturnSendCommandErrorIfAckMissing);
  RUN_TEST(pac193xGetMeasurementForChannelReturnReceiveDataErrorIfHardwareFails);
  RUN_TEST(pac193xGetMeasurementForChannelReturnReceiveDataErrorIfAckMissing);
  RUN_TEST(pac193xGetMeasurementForChannelReturnInvalidChannelErrorIfChannelWrong);
  RUN_TEST(pac193xGetMeasurementForChannelReadSuccessfulValueVsource);
  RUN_TEST(pac193xGetMeasurementForChannelReadCorrectValueVsource);
  RUN_TEST(pac193xGetMeasurementForChannelReadSuccessfulValueVsense);
  RUN_TEST(pac193xGetMeasurementForChannelReadCorrectValueVsense);
  RUN_TEST(pac193xGetMeasurementForChannelReadSuccessfulValueCurrent);
  RUN_TEST(pac193xGetMeasurementForChannelReadCorrectValueCurrent);
  RUN_TEST(pac193xGetMeasurementForChannelReadSuccessfulValuePower);
  RUN_TEST(pac193xGetMeasurementForChannelReadCorrectValuePower);
  RUN_TEST(pac193xGetMeasurementForChannelReadSuccessfulValueEnergy);
  RUN_TEST(pac193xGetMeasurementForChannelReadCorrectValueEnergy);

  RUN_TEST(testAssertUint64tEquals);

  RUN_TEST(pac193xGetAllMeasurementsForChannelReturnSendCommandErrorIfHardwareFails);
  RUN_TEST(pac193xGetAllMeasurementsForChannelReturnSendCommandErrorIfAckMissing);
  RUN_TEST(pac193xGetAllMeasurementsForChannelReturnReceiveDataErrorIfHardwareFails);
  RUN_TEST(pac193xGetAllMeasurementsForChannelReturnReceiveDataErrorIfAckMissing);
  RUN_TEST(pac193xGetAllMeasurementsForChannelReadSuccessful);
  RUN_TEST(readEnergyReturnsValuesOfAllChannels);
  RUN_TEST(readEnergyUsesSampleRateLatchedByTheSensor);
  RUN_TEST(readEnergyKeepsChannelOrderIfChannelsAreDisabled);
  RUN_TEST(averageCurrentIsReadFromAverageRegister);
  RUN_TEST(accumulatorCountCanBeReadForEveryChannel);
  RUN_TEST(channelsInUseUsesBitOrderOfTheSensor);
  RUN_TEST(channelsInUseRejectsUnknownChannel);
  RUN_TEST(powerUpSetsPowerDownPinHigh);
  RUN_TEST(powerDownSetsPowerDownPinLow);
  RUN_TEST(powerFunctionsIgnoreMissingPowerPin);
  RUN_TEST(startAccumulationKeepsConfiguredSampleRate);
  RUN_TEST(startAccumulationAfterInitUses1024SamplesPerSecond);
  RUN_TEST(initDisablesSlowPinSoThatSampleRateIsUsed);
  RUN_TEST(refreshWaitsUntilDataIsStable);

  UnityPrint("Not testing for correct values. Values generated by "
             "pac193x_GetMeasurementForChannel(...) and have been tested before.");

  return UNITY_END();
}
