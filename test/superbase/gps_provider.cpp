// Real provider, UART driver, MicroNMEA parser, switch manager and preference
// paths. Only GPIO/UART, I2C initialization, telemetry encoding and RTC are mocked.
#include <Arduino.h>
#include <cassert>
#include <iostream>
#include <string>

#define ENV_INCLUDE_GPS 1
#define ENV_SKIP_GPS_DETECT
#define PIN_GPS_SWITCH 12
#define PIN_GPS_TX 20
#define PIN_GPS_RX 19
#define PIN_GPS_EN 33
#define GPS_SWITCH_IS_HARDWARE 0
#define GPS_SWITCH_TURNS_GPS_ON 1
#define BUTTON_EVENT_CLICK 1
#define USER_BTN_POWER_OFF_CLICKS 5

class FakeUart : public Stream {
public:
  int starts = 0, reads = 0;
  int tx = -1, rx = -1;
  std::string input, output;
  size_t offset = 0;
  void setPins(int first, int second) { tx = first; rx = second; }
  void begin(uint32_t baud) { assert(baud == 9600); starts++; }
  void end() {}
  int available() override { return static_cast<int>(input.size() - offset); }
  int read() override { reads++; return available() ? input[offset++] : -1; }
  size_t write(const uint8_t* bytes, size_t count) override {
    output.append(reinterpret_cast<const char*>(bytes), count);
    return count;
  }
  void receive(const std::string& body) {
    uint8_t checksum = 0;
    for (char c : body) checksum ^= static_cast<uint8_t>(c);
    char suffix[8];
    snprintf(suffix, sizeof(suffix), "*%02X\r\n", checksum);
    input += "$" + body + suffix;
  }
};
#define UART_TYPE FakeUart
#include <helpers/sensors/MicroNMEALocationProvider.h>
#include <helpers/sensors/EnvironmentSensorManager.h>
#include <helpers/CommonGpsPrefs.h>
#ifdef MUZI_BASE_SUPERIO
#include "SuperbaseGpsDriver.h"
using TestDriver = SuperbaseGpsDriver;
#else
using TestDriver = NmeaGpsDriver;
#endif

struct MockButton {
  void begin() {}
  int check() { return 0; }
} pwr_btn;
static void muziPowerOff() { assert(false && "power button was not pressed"); }

// I2C discovery is outside this regression; GPS initialization is the real method.
bool EnvironmentSensorManager::begin() { initBasicGPS(); return true; }
bool EnvironmentSensorManager::querySensors(uint8_t, CayenneLPP&) { return false; }
#include "gps-production.inc"
#include "gps-settings-loop.inc"

class TestPrefs : public CommonGpsPrefs {
  void structure() override {}
public:
  using CommonGpsPrefs::setGpsEnabled;
  using CommonGpsPrefs::setGpsPeriod;
  bool enabled = false;
  uint32_t period = 321;
  int saved_enable_writes = 0, saved_period_writes = 0;
  bool isGpsEnabled() const override { return enabled; }
  void setGpsEnabled(bool value) override { enabled = value; saved_enable_writes++; }
  uint32_t getGpsPeriod() const override { return period; }
  void setGpsPeriod(uint32_t value) override { period = value; saved_period_writes++; }
};

struct Rig {
  FakeUart serial;
  TestDriver driver{serial, PIN_GPS_TX, PIN_GPS_RX, -1, PIN_GPS_EN};
  MicroNMEALocationProvider location{driver, nullptr};
  MuziBaseSensorManager sensors{location};
  TestPrefs prefs;
  Rig() {
    if (location.getGuard() != nullptr) location.getGuard()->setEnabled(false);
    sensors.node_lat = 7.0;
    sensors.node_lon = 8.0;
  }
};

static void resetHardware(int mode) {
  mock_now = 10000;
  memset(mock_pins, 0, sizeof(mock_pins));
  memset(mock_pin_modes, 0, sizeof(mock_pin_modes));
  memset(mock_high_writes, 0, sizeof(mock_high_writes));
  mock_pins[PIN_GPS_SWITCH] = mode;
}

static void addFix(Rig& rig, int satellites = 8) {
  char gga[120];
  snprintf(gga, sizeof(gga), "GPGGA,123519.00,4807.038,N,01131.000,E,1,%02d,0.9,545.4,M,46.9,M,,", satellites);
  rig.serial.receive(gga);
  rig.serial.receive("GPRMC,123519.00,A,4807.038,N,01131.000,E,0.0,0.0,101226,,,A");
  rig.sensors.loop();
  assert(rig.location.isValid() && rig.location.hasValidFix());
  assert(rig.location.satellitesCount() == satellites);
}

#ifdef MUZI_BASE_SUPERIO
static void softwareCannotOverridePhysicalMode() {
  for (int mode : {LOW, HIGH}) {
    resetHardware(mode);
    Rig rig;
    assert(rig.sensors.begin());
    // Simulate a legacy software-Off preference and periodic acquisition setting.
    assert(rig.prefs.apply(rig.sensors));
    LocationProvider& location = rig.location;
    const bool expected = mode == HIGH;
    auto check = [&]() {
      assert(location.isGpsSwitchControlled());
      assert(location.isGpsOn() == expected && location.isActive() == expected);
      assert(mock_pins[PIN_GPS_EN] == mode);
      assert(location.getGpsPeriod() == 0);
      assert(rig.serial.starts == (expected ? 1 : 0));
      assert(!location.isValid() && !location.hasValidFix());
      assert(location.satellitesCount() == 0);
    };
    check();
    assert(location.autoDetect()); check();
    for (bool requested : {false, true, false, true}) {
      location.setGpsOn(requested); check();
      location.begin(); check();
      location.stop(); check();
      assert(!location.startOnce()); check();
      location.setGpsPeriod(1); check();
      assert(!rig.prefs.setGpsEnabled(rig.sensors, requested)); check();
      assert(!rig.prefs.setGpsPeriod(rig.sensors, 1)); check();
      assert(!rig.sensors.setSettingValue("gps", requested ? "1" : "0")); check();
    }
    for (const char* command : {"gps on", "gps off", "gps once", "gps period 1"}) {
      char reply[160] = {};
      assert(rig.prefs.handleCommand(command, rig.sensors, reply));
      assert(strstr(reply, "physical GPS switch") != nullptr);
      check();
    }
    rig.driver.stop(); check();
    for (uint32_t elapsed : {1000U, 300001U, 3600001U, 0x7FFFFFFFU}) {
      mock_now += elapsed;
      rig.sensors.loop();
      check();
    }
    assert(rig.prefs.saved_enable_writes == 0 && rig.prefs.saved_period_writes == 0);
    assert(!rig.prefs.enabled && rig.prefs.period == 321);
    if (!expected) assert(mock_high_writes[PIN_GPS_EN] == 0);
    else assert(rig.serial.tx == PIN_GPS_TX && rig.serial.rx == PIN_GPS_RX);
    char reply[160] = {};
    assert(rig.prefs.handleCommand("gps", rig.sensors, reply));
    assert(strstr(reply, "physical switch") != nullptr);
    assert(rig.prefs.handleCommand("gps period", rig.sensors, reply));
    assert(strcmp(reply, "> 0 (physical switch)") == 0);
  }
}

static void switchCyclesInvalidateFixAndBufferedData() {
  resetHardware(HIGH);
  Rig rig;
  assert(rig.sensors.begin());
  assert(rig.prefs.apply(rig.sensors));
  addFix(rig);
  const auto first = rig.location.getLastFix();
  assert(first.valid && first.satellites == 8);
  // Repeated software requests do not reset a working acquisition/fix.
  rig.location.setGpsOn(false);
  rig.location.stop();
  assert(rig.location.isValid() && rig.location.getLastFix().valid);
  // Power can disappear partway through a sentence, not only at a CR/LF.
  rig.serial.input += "$GPGGA,123519.00,4807";
  rig.sensors.loop();
  mock_pins[PIN_GPS_SWITCH] = LOW;
  assert(!rig.location.isValid() && !rig.location.hasValidFix());
  assert(!rig.location.getLastFix().valid && rig.location.satellitesCount() == 0);
  rig.serial.receive("GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,");
  mock_now += 200;
  rig.sensors.loop();
  assert(!rig.location.isGpsOn() && mock_pins[PIN_GPS_EN] == LOW);
  assert(rig.serial.available() == 0);
  const double saved_lat = rig.sensors.node_lat, saved_lon = rig.sensors.node_lon;
  // Stale bytes arriving while Off must not recreate a fix or a new position.
  rig.serial.receive("GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,");
  mock_now += 200;
  rig.sensors.loop();
  assert(!rig.location.isValid() && !rig.location.getLastFix().valid);
  assert(rig.location.satellitesCount() == 0 && rig.serial.available() == 0);
  assert(rig.sensors.node_lat == saved_lat && rig.sensors.node_lon == saved_lon);
  // Data already buffered before the next acquisition is discarded as well.
  rig.serial.receive("GPGGA,123519.00,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,");
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  mock_now += 200;
  rig.sensors.loop();
  assert(rig.location.isGpsOn() && rig.location.isActive() && rig.serial.starts == 2);
  assert(!rig.location.isValid() && !rig.location.hasValidFix());
  assert(!rig.location.getLastFix().valid && rig.location.satellitesCount() == 0);
  assert(rig.serial.available() == 0);
  addFix(rig, 7);
  assert(rig.location.getLastFix().satellites == 7);
}

static void receiverConfigurationAndRollover() {
  resetHardware(LOW);
  Rig rig;
  assert(rig.sensors.begin());
  mock_now = 0xFFFFFF00U;
  rig.sensors.loop();
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  mock_now = 0xFFFFFFF0U;
  rig.sensors.loop();
  assert(rig.location.isActive() && rig.serial.starts == 1);
  mock_now = 983;
  rig.sensors.loop();
  assert(rig.serial.output.empty());
  mock_now = 984;
  rig.sensors.loop();
  const std::string expected = "$PCAS03,1,0,0,0,1,0,0,0,0,0,,,0,0*02\r\n";
  assert(rig.serial.output == expected);
  mock_pins[PIN_GPS_SWITCH] = LOW;
  mock_now += 200;
  rig.sensors.loop();
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  mock_now += 200;
  rig.sensors.loop();
  mock_now += 1000;
  rig.sensors.loop();
  assert(rig.serial.output == expected + expected && rig.serial.starts == 2);
}

static void switchBounceCannotRecurse() {
  class BouncingDriver : public SuperbaseGpsDriver {
  public:
    using SuperbaseGpsDriver::SuperbaseGpsDriver;
    mutable unsigned reads = 0;
    bool bouncing = false, first = false;
    mutable const char* script = nullptr;
    bool isHardwareEnabled() const override {
      if (script != nullptr && *script != '\0') return *script++ == '1';
      if (!bouncing) return SuperbaseGpsDriver::isHardwareEnabled();
      assert(++reads <= 12 && "public GPS control recursively sampled a bouncing switch");
      return (reads % 2 == 1) == first;
    }
  };
  resetHardware(LOW);
  FakeUart serial;
  BouncingDriver driver(serial, PIN_GPS_TX, PIN_GPS_RX, -1, PIN_GPS_EN);
  MicroNMEALocationProvider location(driver, nullptr);
  LocationProvider& api = location;
  for (bool first : {false, true}) {
    for (int operation = 0; operation < 6; operation++) {
      driver.bouncing = true;
      driver.first = first;
      driver.reads = 0;
      switch (operation) {
        case 0: api.begin(); break;
        case 1: api.stop(); break;
        case 2: api.setGpsOn(false); break;
        case 3: api.setGpsOn(true); break;
        case 4: api.loop(); break;
        case 5: assert(api.autoDetect()); break;
      }
      assert(driver.reads <= 12);
      driver.bouncing = false;
      mock_pins[PIN_GPS_SWITCH] = HIGH;
      api.loop();
      assert(api.isActive() && api.isGpsOn() && mock_pins[PIN_GPS_EN] == HIGH);
      mock_pins[PIN_GPS_SWITCH] = LOW;
      api.loop();
      assert(!api.isActive() && !api.isGpsOn() && mock_pins[PIN_GPS_EN] == LOW);
    }
  }
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  api.setGpsOn(true);
  assert(driver.isStarted() && mock_pins[PIN_GPS_EN] == HIGH);
  mock_pins[PIN_GPS_SWITCH] = LOW;
  driver.script = "01"; // Provider sees Off; driver.stop() sees a bounce back On.
  api.setGpsOn(false);
  assert(!api.isGpsOn() && !api.isActive());
  assert(driver.isStarted() && mock_pins[PIN_GPS_EN] == HIGH);
  // No second manager edge or explicit command: one stable provider loop fixes Off.
  api.loop();
  assert(!driver.isStarted() && mock_pins[PIN_GPS_EN] == LOW);
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  driver.script = "10"; // Provider sees On; driver.begin() sees a bounce back Off.
  api.setGpsOn(true);
  assert(api.isGpsOn() && !driver.isStarted() && mock_pins[PIN_GPS_EN] == LOW);
  api.loop();
  assert(api.isGpsOn() && driver.isStarted() && mock_pins[PIN_GPS_EN] == HIGH);
}
#else
static void genericSoftwarePolicyRemainsAvailable() {
  resetHardware(HIGH);
  Rig rig;
  LocationProvider& location = rig.location;
  assert(!location.isGpsSwitchControlled());
  assert(rig.prefs.setGpsEnabled(rig.sensors, true));
  assert(location.isGpsOn() && location.isActive() && rig.prefs.enabled);
  assert(rig.prefs.setGpsPeriod(rig.sensors, 60));
  assert(location.getGpsPeriod() == 60 && rig.prefs.period == 60);
  assert(location.startOnce());
  assert(rig.prefs.setGpsEnabled(rig.sensors, false));
  assert(!location.isGpsOn() && !location.isActive());
  rig.prefs.enabled = true;
  rig.prefs.period = 0;
  assert(rig.prefs.apply(rig.sensors));
  assert(location.isGpsOn() && location.isActive() && location.getGpsPeriod() == 0);
  char reply[160] = {};
  assert(rig.prefs.handleCommand("gps off", rig.sensors, reply));
  assert(strcmp(reply, "OK") == 0 && !location.isActive());
}
#endif

int main() {
#ifdef MUZI_BASE_SUPERIO
  softwareCannotOverridePhysicalMode();
  switchCyclesInvalidateFixAndBufferedData();
  receiverConfigurationAndRollover();
  switchBounceCannotRecurse();
  std::cout << "PASS: actual SuperBase provider/driver/parser, physical-only APIs, prefs, CLI, fix cycles and rollover\n";
#else
  genericSoftwarePolicyRemainsAvailable();
  std::cout << "PASS: generic provider retains software/periodic/one-shot GPS control\n";
#endif
}
