#define SOURCE_FILE "DUMMY-SLEEP-LIB"

#include <stdint.h>

#include "eai/Common.h"
#include "eai/hal/Sleep.h"

uint64_t sleepUnittestTotalMs = 0;

void sleep_for_ms(uint32_t msToSleep) {
  sleepUnittestTotalMs += msToSleep;
  // Satisfy the compiler
  PRINT("Call Sleep for %ums", msToSleep);
}

void sleep_for_us(uint64_t usToSleep) {
  // Satisfy the compiler
  PRINT("Call Sleep for %luus", usToSleep);
}
