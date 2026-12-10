#pragma once

#include <helpers/sensors/NmeaGpsDriver.h>

class SuperbaseGpsDriver : public NmeaGpsDriver {
public:
  using NmeaGpsDriver::NmeaGpsDriver;
  // The sensor manager owns switch transitions and invalidates the previous fix.
  bool pollGpsSwitch() override { return false; }
};
