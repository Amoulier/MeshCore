#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#define DEC 10
#define HEX 16

// Arduino Print dispatches formatting through virtual byte/buffer writes.
class Print {
public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* bytes, size_t length) {
    size_t written = 0;
    while (written < length && write(bytes[written]) == 1) ++written;
    return written;
  }
  size_t print(const char* value) { return write(reinterpret_cast<const uint8_t*>(value), strlen(value)); }
  size_t print(char value) { return write(uint8_t(value)); }
  template<class T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  size_t print(T value, int base = DEC) {
    std::string text;
    if (base == HEX) {
      char buffer[32];
      snprintf(buffer, sizeof(buffer), "%llX", static_cast<unsigned long long>(value));
      text = buffer;
    } else {
      text = std::to_string(value);
    }
    return print(text.c_str());
  }
  size_t print(double value, int precision) {
    char buffer[80];
    snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
    return print(buffer);
  }
  virtual void flush() { }
};
class Stream : public Print {
public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  virtual void flush() = 0;
};
