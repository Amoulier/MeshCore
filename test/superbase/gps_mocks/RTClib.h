#pragma once
#include <stdint.h>
// Tests leave the RTC pointer null. Date conversion is outside their scope.
class DateTime {
public:
  DateTime(uint16_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t) {}
  DateTime(const char*, const char*) {}
  uint32_t unixtime() const { return 1790000000UL; }
};
