#ifndef ENV5_SPI_UNIT_TEST_HEADER
#define ENV5_SPI_UNIT_TEST_HEADER

#include <stdint.h>

/*!
 * Fake SPI device with a register map of 16 bit words, as used by the BMI3 sensor family.
 * Bit 7 of the command byte marks a read. A read returns one dummy byte before the data.
 */

/*! sets all registers to zero */
void spiUnittestReset(void);

/*! sets the content of one 16 bit register, low byte first */
void spiUnittestSetRegister(uint8_t address, uint16_t value);

#endif /* ENV5_SPI_UNIT_TEST_HEADER */
