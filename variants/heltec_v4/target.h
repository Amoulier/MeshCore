#pragma once

#define RADIOLIB_STATIC_ONLY 1
#include <RadioLib.h>
#include <helpers/radiolib/RadioLibWrappers.h>
#include <HeltecV4Board.h>
#include <helpers/radiolib/CustomSX1262Wrapper.h>
#include <helpers/AutoDiscoverRTCClock.h>
#include <helpers/SensorManager.h>
#include <helpers/sensors/EnvironmentSensorManager.h>
#ifdef DISPLAY_CLASS
#ifdef HELTEC_LORA_V4_OLED
    #include <helpers/ui/SSD1306Display.h>
#endif
  #include <helpers/ui/MomentaryButton.h>
#if defined(HELTEC_V4_COMPANION_UI) && HELTEC_V4_COMPANION_UI
  #include <UITask.h>
#endif
#endif

extern HeltecV4Board board;
extern WRAPPER_CLASS radio_driver;
extern AutoDiscoverRTCClock rtc_clock;
extern EnvironmentSensorManager sensors;

#ifdef DISPLAY_CLASS
  extern DISPLAY_CLASS display;
  extern MomentaryButton user_btn;
#if defined(HELTEC_V4_COMPANION_UI) && HELTEC_V4_COMPANION_UI
  extern UITask ui_task;
#endif

  // Persistent OLED control shared by the local UI and the board CLI.
  bool heltecV4SetDisplayEnabled(bool enabled);
  int8_t heltecV4GetDisplayDisabled();
#endif

bool radio_init();
mesh::LocalIdentity radio_new_identity();

