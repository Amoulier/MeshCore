#pragma once

#include <helpers/sensors/NmeaGpsDriver.h>

class SuperbaseGpsDriver : public NmeaGpsDriver {
public:
  using NmeaGpsDriver::NmeaGpsDriver;
  // The sensor manager owns switch transitions and invalidates the previous fix.
  bool pollGpsSwitch() override { return false; }
  void stop() override {
    // A software request must not remove power while Mode 2 is selected.
    // Normal shutdown cuts peripheral power through MuziBaseBoard instead.
    if (!isHardwareEnabled()) NmeaGpsDriver::stop();
  }
};
