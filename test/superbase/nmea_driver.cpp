#include <Arduino.h>
#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>

class FakeUart {
public:
  int starts = 0;
  int tx = -1, rx = -1;
  std::string output;
  void setPins(int first, int second) {
    tx = first;
    rx = second;
  }
  void begin(uint32_t baud) {
    assert(baud == 9600);
    starts++;
  }
  void end() {}
  int available() { return 0; }
  int read() { return -1; }
  void print(const char *text) { output += text; }
};

#define UART_TYPE               FakeUart
#define PIN_GPS_SWITCH          12
#define GPS_SWITCH_IS_HARDWARE  0
#define GPS_SWITCH_TURNS_GPS_ON 1
#include "SuperbaseGpsDriver.h"

int main() {
  FakeUart serial;
  SuperbaseGpsDriver driver(serial, 20, 19, -1, 33);
  mock_pins[PIN_GPS_SWITCH] = LOW;
  driver.begin();
  assert(serial.starts == 0 && mock_pins[33] == LOW);
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  assert(!driver.pollGpsSwitch());
  assert(!driver.isActive());
  driver.begin();
  assert(driver.isActive() && serial.starts == 1 && mock_pins[33] == HIGH);
  assert(serial.tx == 20 && serial.rx == 19);
  driver.begin();
  assert(serial.starts == 1);
  driver.sendNmeaSentence("$PCAS03,1,0,0,0,1,0,0,0,0,0,,,0,0");
  assert(serial.output == "$PCAS03,1,0,0,0,1,0,0,0,0,0,,,0,0*02\r\n");
  driver.stop();
  assert(driver.isActive() && mock_pins[33] == HIGH);
  mock_pins[PIN_GPS_SWITCH] = LOW;
  driver.stop();
  assert(!driver.isActive() && mock_pins[33] == LOW);
  assert(!driver.pollGpsSwitch() && !driver.isActive());
  mock_pins[PIN_GPS_SWITCH] = HIGH;
  driver.begin();
  assert(serial.starts == 2 && driver.isActive());
  std::cout << "PASS: production NMEA power, UART, switch ownership and sentence checksum\n";
}
