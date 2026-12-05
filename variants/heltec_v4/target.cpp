#include <Arduino.h>
#include "target.h"
#include <helpers/SafeSpiffs.h>

HeltecV4Board board;

void meshcoreStorageFailureIdle()
{
  board.storageFailureLoop();
}

#if defined(P_LORA_SCLK)
static SPIClass spi;
RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, spi);
#else
RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY);
#endif

WRAPPER_CLASS radio_driver(radio, board);

bool heltecV4SetInternalRxBoosted(bool enabled)
{
  return radio_driver.setRxBoostedGainMode(enabled);
}

int8_t heltecV4GetInternalRxBoosted()
{
  return radio_driver.getRxBoostedGainMode() ? 1 : 0;
}

ESP32RTCClock fallback_clock;
AutoDiscoverRTCClock rtc_clock(fallback_clock);

#if ENV_INCLUDE_GPS
#include <helpers/sensors/MicroNMEALocationProvider.h>
MicroNMEALocationProvider nmea(Serial1, &rtc_clock, PIN_GPS_RESET, PIN_GPS_EN, &board.periph_power);
EnvironmentSensorManager sensors(nmea);
#else
EnvironmentSensorManager sensors;
#endif

#ifdef DISPLAY_CLASS
DISPLAY_CLASS display(&board.periph_power);
MomentaryButton user_btn(PIN_USER_BTN, 1000, true);
#if defined(HELTEC_V4_COMPANION_UI) && HELTEC_V4_COMPANION_UI
UITask ui_task(&board, &display);
#endif
#endif

bool heltecV4SetDisplayEnabled(bool enabled)
{
#ifdef DISPLAY_CLASS
  return display.setPersistentlyDisabled(!enabled);
#else
  (void)enabled;
  return false;
#endif
}

int8_t heltecV4GetDisplayDisabled()
{
#ifdef DISPLAY_CLASS
  return display.isPersistentlyDisabled() ? 1 : 0;
#else
  return -1;
#endif
}

bool platformHandleLongPress(int8_t pin)
{
#ifdef DISPLAY_CLASS
  if (pin == PIN_USER_BTN && display.isPersistentlyDisabled()) {
    display.setPersistentlyDisabled(false);
    return true;
  }
#else
  (void)pin;
#endif
  return false;
}

void heltecV4CriticalPreSleep()
{
#ifdef DISPLAY_CLASS
  display.turnOff();
#endif
  radio_driver.powerOff();
#if ENV_INCLUDE_GPS
  LocationProvider *location = sensors.getLocationProvider();
  if (location != NULL) {
    location->stop();
  }
#endif
}

bool radio_init()
{
  fallback_clock.begin();
#if defined(HELTEC_V4_ENABLE_EXTERNAL_RTC_PROBE) && HELTEC_V4_ENABLE_EXTERNAL_RTC_PROBE
  rtc_clock.begin(Wire);
#endif

#if defined(P_LORA_SCLK)
  const bool initialized = radio.std_init(&spi);
#else
  const bool initialized = radio.std_init();
#endif
  if (initialized) {
    // Preserve MeshCore's existing SX1262-input setting. The board applies a
    // FEM-aware ceiling selected by this firmware profile.
    radio_driver.setTxPower(LORA_TX_POWER);
  }
  return initialized;
}

mesh::LocalIdentity radio_new_identity()
{
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);
}
