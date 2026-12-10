#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

static constexpr int LOW = 0, HIGH = 1;
static constexpr int BUZZER_PIN = 22, SCREEN_12V_ENABLE = 30, PIN_GPS_EN = 33;
static int pins[64] = {};
static bool tone_active = true;
static int tones_stopped, flash_calls, i2c_calls;
static std::vector<int> events;
void noTone(int pin) {
  assert(pin == BUZZER_PIN);
  ++tones_stopped;
  tone_active = false;
  events.push_back(1);
}
void digitalWrite(int pin, int value) {
  assert(pin == BUZZER_PIN || pin == SCREEN_12V_ENABLE || pin == PIN_GPS_EN);
  assert(value == LOW);
  pins[pin] = value;
  events.push_back(pin);
}
static struct { uint8_t lpcomp_ain_channel = 7, lpcomp_refsel = 4; } power_config;
struct MuziBaseBoard {
  int wake_configurations = 0, system_off_calls = 0;
  uint8_t received_reason = 0;
  void initiateShutdown(uint8_t reason);
  void configureVoltageWake(uint8_t channel, uint8_t reference) {
    assert(channel == power_config.lpcomp_ain_channel && reference == power_config.lpcomp_refsel);
    ++wake_configurations;
    events.push_back(2);
  }
  void enterSystemOff(uint8_t reason) {
    assert(!tone_active && tones_stopped == 1);
    assert(pins[BUZZER_PIN] == LOW && pins[SCREEN_12V_ENABLE] == LOW && pins[PIN_GPS_EN] == LOW);
    assert(flash_calls == 0 && i2c_calls == 0);
    received_reason = reason;
    ++system_off_calls;
    events.push_back(3);
  }
  // Boot protection cannot call this normal path: filesystems are not ready.
  void shutdownPeripherals() { ++flash_calls; ++i2c_calls; }
};
#include "early-shutdown-production.inc"

int main() {
  for (uint8_t reason : {uint8_t(SHUTDOWN_REASON_LOW_VOLTAGE), uint8_t(SHUTDOWN_REASON_BOOT_PROTECT),
                         uint8_t(SHUTDOWN_REASON_USER), uint8_t(0xFF)}) {
    MuziBaseBoard board;
    pins[BUZZER_PIN] = pins[SCREEN_12V_ENABLE] = pins[PIN_GPS_EN] = HIGH;
    tone_active = true;
    tones_stopped = flash_calls = i2c_calls = 0;
    events.clear();
    board.initiateShutdown(reason);
    bool protective = reason == SHUTDOWN_REASON_LOW_VOLTAGE || reason == SHUTDOWN_REASON_BOOT_PROTECT;
    assert(board.wake_configurations == int(protective));
    assert(board.system_off_calls == 1 && board.received_reason == reason);
    assert(events.back() == 3);
    if (protective) assert(events.front() == 2);
    else assert(events.front() == 1);
  }
  std::cout << "Early protective shutdown PASS: outputs low/tone stopped before SYSTEMOFF, wake preserved, no flash/I2C\n";
}
