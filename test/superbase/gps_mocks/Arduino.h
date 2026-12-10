#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>

#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

inline uint32_t mock_now = 0;
inline int mock_pins[64] = {};
inline int mock_pin_modes[64] = {};
inline int mock_high_writes[64] = {};
inline uint32_t millis() { return mock_now; }
inline void delay(uint32_t ms) { mock_now += ms; }
inline void yield() { mock_now++; }
inline void pinMode(int pin, int mode) { mock_pin_modes[pin] = mode; }
inline int digitalRead(int pin) { return mock_pins[pin]; }
inline void digitalWrite(int pin, int value) {
  mock_pins[pin] = value;
  if (value == HIGH) mock_high_writes[pin]++;
}

class Stream {
public:
  virtual ~Stream() = default;
  virtual int available() = 0;
  virtual int read() = 0;
  virtual size_t write(const uint8_t*, size_t) = 0;
  size_t print(const char* text) { return write(reinterpret_cast<const uint8_t*>(text), strlen(text)); }
  size_t print(char value) { return write(reinterpret_cast<const uint8_t*>(&value), 1); }
};

using std::min;
using std::max;
