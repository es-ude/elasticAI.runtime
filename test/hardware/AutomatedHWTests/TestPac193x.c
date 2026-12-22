#define SOURCE_FILE "PAC193X-HWTEST"

#include <math.h>

#include "hardware/i2c.h"
#include "pico/bootrom.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"

#include "unity.h"

#include "eai/Common.h"
#include "eai/hal/EnV5HwConfiguration.h"
#include "eai/hal/EnV5HwController.h"
#include "eai/hal/I2c.h"
#include "eai/hal/Sleep.h"
#include "eai/sensor/Pac193x.h"

/* time the FPGA rails need to rise / to discharge */
#define FPGA_POWER_ON_DELAY_MS (100)
#define FPGA_POWER_OFF_DELAY_MS (2000)

#define MEASUREMENT_WINDOW_MS (1000)

static i2cConfiguration_t i2cConfig = {
    .i2cInstance = I2C_MODULE,
    .frequency = I2C_FREQUENCY_IN_HZ,
    .sdaPin = I2C_SDA_PIN,
    .sclPin = I2C_SCL_PIN,
};

static pac193xSensorConfiguration_t sensor1 = {
    .i2c_host = PAC_ONE_I2C_MODULE,
    .i2c_slave_address = PAC_ONE_SLAVE,
    .powerPin = PAC_ONE_POWER_PIN,
    .usedChannels = PAC_ONE_USED_CHANNELS,
    .rSense = PAC_ONE_R_SENSE,
};
#define CHANNEL_SENSORS PAC193X_CHANNEL01
#define CHANNEL_RAW PAC193X_CHANNEL02
#define CHANNEL_MCU PAC193X_CHANNEL03
#define CHANNEL_WIFI PAC193X_CHANNEL04

static pac193xSensorConfiguration_t sensor2 = {
    .i2c_host = PAC_TWO_I2C_MODULE,
    .i2c_slave_address = PAC_TWO_SLAVE,
    .powerPin = PAC_TWO_POWER_PIN,
    .usedChannels = PAC_TWO_USED_CHANNELS,
    .rSense = PAC_TWO_R_SENSE,
};
#define CHANNEL_FPGA_IO PAC193X_CHANNEL01
#define CHANNEL_FPGA_1V8 PAC193X_CHANNEL02
#define CHANNEL_FPGA_1V PAC193X_CHANNEL03
#define CHANNEL_FPGA_SRAM PAC193X_CHANNEL04

/* in single-shot mode a refresh starts a new conversion and latches the previous one */
static void updateValues(pac193xSensorConfiguration_t sensor) {
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xRefreshData(sensor));
  sleep_for_ms(10);
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xRefreshData(sensor));
}

static float readVoltage(pac193xSensorConfiguration_t sensor, pac193xChannel_t channel) {
  float voltage = 0;
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR,
                    pac193xGetMeasurementForChannel(sensor, channel, PAC193X_VSOURCE, &voltage));
  return voltage;
}

/* accumulates for one measurement window, starting with empty accumulators */
static pac193xEnergyMeasurements_t measureEnergy(pac193xSensorConfiguration_t sensor,
                                                 pac193xSampleRate_t sampleRate) {
  pac193xEnergyMeasurements_t energy;

  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xSetSampleRate(sensor, sampleRate));
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xStartAccumulation(sensor));
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xRefreshDataAndResetAccumulator(sensor));
  sleep_for_ms(MEASUREMENT_WINDOW_MS);
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xRefreshData(sensor));
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xReadEnergyForAllChannels(sensor, &energy));

  return energy;
}

/* the init writes the default configuration, so every test starts with the same settings */
void setUp(void) {
  env5HwControllerFpgaPowersOff();
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xInit(sensor1));
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xInit(sensor2));
}
void tearDown(void) {}

static void init(void) {
  env5HwControllerInit();
  stdio_init_all();
  while (!stdio_usb_connected()) {
  }
  sleep_for_ms(500);

  i2cInit(&i2cConfig);
}

static void assertIdsAreCorrect(pac193xSensorConfiguration_t sensor) {
  pac193xSensorId_t id;

  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xGetSensorInfo(sensor, &id));
  TEST_ASSERT_EQUAL_HEX8(0x58, id.product_id & 0xFC); /* 0x58 to 0x5B */
  TEST_ASSERT_EQUAL_HEX8(0x5D, id.manufacturer_id);
  TEST_ASSERT_EQUAL_HEX8(0x03, id.revision_id);
}

static void idsOfBothSensorsAreCorrect(void) {
  assertIdsAreCorrect(sensor1);
  assertIdsAreCorrect(sensor2);
}

static void boardRailsHaveNominalVoltage(void) {
  updateValues(sensor1);

  TEST_ASSERT_FLOAT_WITHIN(0.165f, 3.3f, readVoltage(sensor1, CHANNEL_SENSORS));
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 5.0f, readVoltage(sensor1, CHANNEL_RAW));
  TEST_ASSERT_FLOAT_WITHIN(0.165f, 3.3f, readVoltage(sensor1, CHANNEL_MCU));
  TEST_ASSERT_FLOAT_WITHIN(0.165f, 3.3f, readVoltage(sensor1, CHANNEL_WIFI));
}

static void fpgaRailsAreOffIfFpgaIsNotPowered(void) {
  sleep_for_ms(FPGA_POWER_OFF_DELAY_MS);
  updateValues(sensor2);

  /* IO and SRAM are measured in front of the switch */
  TEST_ASSERT_FLOAT_WITHIN(0.165f, 3.3f, readVoltage(sensor2, CHANNEL_FPGA_IO));
  TEST_ASSERT_FLOAT_WITHIN(0.165f, 3.3f, readVoltage(sensor2, CHANNEL_FPGA_SRAM));
  TEST_ASSERT_FLOAT_WITHIN(0.6f, 0.0f, readVoltage(sensor2, CHANNEL_FPGA_1V8));
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 0.0f, readVoltage(sensor2, CHANNEL_FPGA_1V));
}

static void fpgaRailsHaveNominalVoltageIfFpgaIsPowered(void) {
  env5HwControllerFpgaPowersOn();
  sleep_for_ms(FPGA_POWER_ON_DELAY_MS);
  updateValues(sensor2);

  TEST_ASSERT_FLOAT_WITHIN(0.09f, 1.8f, readVoltage(sensor2, CHANNEL_FPGA_1V8));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 1.0f, readVoltage(sensor2, CHANNEL_FPGA_1V));
}

/* the MCU is running the test, so its channel always draws current */
static void measurementsOfMcuChannelAreConsistent(void) {
  pac193xMeasurements_t measurements;
  updateValues(sensor1);

  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR,
                    pac193xGetMeasurementsForChannel(sensor1, CHANNEL_MCU, &measurements));

  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.051f, measurements.currentSense);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, measurements.voltageSense / sensor1.rSense[CHANNEL_MCU],
                           measurements.currentSense);
  float power = measurements.voltageSource * measurements.currentSense;
  TEST_ASSERT_FLOAT_WITHIN(0.05f * power, power, measurements.power);
}

static void averagesOfMcuChannelArePlausible(void) {
  pac193xMeasurements_t measurements;
  /* the averages are built from the last 8 measurements */
  for (size_t i = 0; i < 8; i++) {
    updateValues(sensor1);
  }

  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR,
                    pac193xGetAveragesForChannel(sensor1, CHANNEL_MCU, &measurements));

  TEST_ASSERT_FLOAT_WITHIN(0.165f, 3.3f, measurements.voltageSource);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.051f, measurements.currentSense);
}

static void accumulatorCountMatchesSampleRate(void) {
  pac193xEnergyMeasurements_t energy = measureEnergy(sensor1, PAC193X_1024_SAMPLES_PER_SEC);
  TEST_ASSERT_UINT32_WITHIN(102, 1024, energy.numberOfAccumulatedValues);
  TEST_ASSERT_FALSE(energy.overflow);

  energy = measureEnergy(sensor1, PAC193X_256_SAMPLES_PER_SEC);
  TEST_ASSERT_UINT32_WITHIN(26, 256, energy.numberOfAccumulatedValues);
}

static void energyMatchesPowerOverTime(void) {
  pac193xMeasurements_t measurements;
  updateValues(sensor1);
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR,
                    pac193xGetMeasurementsForChannel(sensor1, CHANNEL_MCU, &measurements));

  pac193xEnergyMeasurements_t energy = measureEnergy(sensor1, PAC193X_256_SAMPLES_PER_SEC);

  float expected = measurements.power * MEASUREMENT_WINDOW_MS / 1000.0f;
  TEST_ASSERT_FLOAT_WITHIN(0.3f * expected, expected, energy.energyChannel3);
}

static void onlyEnabledChannelsAccumulate(void) {
  pac193xSensorConfiguration_t onlyMcu = sensor1;
  onlyMcu.usedChannels.uint_channelsInUse = 0b00000100;
  TEST_ASSERT_EQUAL(PAC193X_NO_ERROR, pac193xSetChannelsInUse(onlyMcu));

  pac193xEnergyMeasurements_t energy = measureEnergy(onlyMcu, PAC193X_1024_SAMPLES_PER_SEC);

  TEST_ASSERT_EQUAL_FLOAT(0, energy.energyChannel1);
  TEST_ASSERT_EQUAL_FLOAT(0, energy.energyChannel2);
  TEST_ASSERT_TRUE(energy.energyChannel3 > 0);
  TEST_ASSERT_EQUAL_FLOAT(0, energy.energyChannel4);
}

static void deInit(void) {
  env5HwControllerFpgaPowersOff();
  rom_reset_usb_boot(0, 0);
}

int main(void) {
  init();
  UNITY_BEGIN();
  RUN_TEST(idsOfBothSensorsAreCorrect);
  RUN_TEST(boardRailsHaveNominalVoltage);
  RUN_TEST(fpgaRailsAreOffIfFpgaIsNotPowered);
  RUN_TEST(fpgaRailsHaveNominalVoltageIfFpgaIsPowered);
  RUN_TEST(measurementsOfMcuChannelAreConsistent);
  RUN_TEST(averagesOfMcuChannelArePlausible);
  RUN_TEST(accumulatorCountMatchesSampleRate);
  RUN_TEST(energyMatchesPowerOverTime);
  RUN_TEST(onlyEnabledChannelsAccumulate);
  UNITY_END();
  deInit();
}
