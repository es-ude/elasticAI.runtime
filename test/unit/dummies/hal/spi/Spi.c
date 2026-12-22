#include <string.h>

#include "SpiUnitTest.h"
#include "eai/hal/Spi.h"

#define READ_MASK 0x80
#define MEMORY_SIZE 512

static uint8_t memory[MEMORY_SIZE];

static size_t startOfRegister(uint8_t address) { return (size_t)(address & ~READ_MASK) * 2; }

void spiUnittestReset(void) { memset(memory, 0, sizeof(memory)); }

void spiUnittestSetRegister(uint8_t address, uint16_t value) {
  memory[startOfRegister(address)] = (uint8_t)(value & 0xFF);
  memory[startOfRegister(address) + 1] = (uint8_t)(value >> 8);
}

int spiWriteCommandAndReadBlocking(spiConfiguration_t *spiConfiguration, data_t *command,
                                   data_t *data) {
  size_t start = startOfRegister(command->data[0]);
  for (size_t index = 0; index < data->length; index++) {
    size_t position = start + index - 1;
    data->data[index] = (index > 0 && position < MEMORY_SIZE) ? memory[position] : 0;
  }
  return (int)data->length;
}

int spiWriteCommandAndDataBlocking(spiConfiguration_t *spiConfiguration, data_t *command,
                                   data_t *data) {
  size_t start = startOfRegister(command->data[0]);
  for (size_t index = 0; index < data->length && start + index < MEMORY_SIZE; index++) {
    memory[start + index] = data->data[index];
  }
  return (int)data->length;
}
