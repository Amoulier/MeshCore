#include <Arduino.h>   // needed for PlatformIO
#include <Mesh.h>
#include "MyMesh.h"
#include <helpers/SafeSpiffs.h>

#if defined(ENABLE_WIFI_INTERFACE) && defined(ENABLE_ESP_MDNS)
#define HAS_ESP_MDNS
#include <ESPmDNS.h>
#endif

// Believe it or not, this std C function is busted on some platforms!
static uint32_t _atoi(const char* sp) {
  uint32_t n = 0;
  while (*sp && *sp >= '0' && *sp <= '9') {
    n *= 10;
    n += (*sp++ - '0');
  }
  return n;
}

// interface manager
#include <helpers/MultiSerialInterface.h>
MultiSerialInterface interface_manager;

// include bluetooth interface
#if defined(BLE_PIN_CODE)
  #ifdef ESP32
    #include <helpers/esp32/SerialBLEInterface.h>
    SerialBLEInterface bluetooth_interface;
  #elif defined(NRF52_PLATFORM)
    #include <helpers/nrf52/SerialBLEInterface.h>
    SerialBLEInterface bluetooth_interface;
  #elif defined(RP2040_PLATFORM)
    // include rp2040 (Pico W / CYW43) bluetooth interface
    #include <helpers/rp2040/SerialBLEInterface.h>
    SerialBLEInterface bluetooth_interface;
  #else
    #error "SerialBLEInterface is not defined for this platform"
  #endif
#endif

// include wifi interface
#ifdef ENABLE_WIFI_INTERFACE
  #ifndef WIFI_SSID
    #define WIFI_SSID ""
  #endif
  #ifndef WIFI_PWD
    #define WIFI_PWD ""
  #endif
  #ifndef TCP_PORT
    #define TCP_PORT 5000
  #endif
  #ifndef WIFI_RETRY_INTERVAL
    #if defined(RP2040_PLATFORM)
      #define WIFI_RETRY_INTERVAL 30000   // each attempt blocks loop(), so retry less often
    #else
      #define WIFI_RETRY_INTERVAL 10000   // millis between reconnect attempts
    #endif
  #endif
  #ifndef WIFI_RETRY_TIMEOUT
    #define WIFI_RETRY_TIMEOUT 5000     // RP2040: cap on how long one join may block loop()
  #endif
  #if defined(ESP32) || defined(RP2040_PLATFORM)
    #include <helpers/wifi/SerialWifiInterface.h>
    SerialWifiInterface wifi_interface;
  #else
    #error "SerialWifiInterface is not defined for this platform"
  #endif
#endif

// include usb interface
#if defined(ENABLE_USB_INTERFACE)
  #include <helpers/ArduinoSerialInterface.h>
  ArduinoSerialInterface usb_serial_interface;
#endif

// include ethernet interface
#if defined(ETHERNET_ENABLED)
  #include <helpers/ethernet/EthernetInterface.h>
  ETHERNET_CLASS ethernet_interface;
#endif

// include hardware serial interface
#if defined(SERIAL_RX)
  #include <helpers/ArduinoSerialInterface.h>
  ArduinoSerialInterface hardware_serial_interface;
  HardwareSerial companion_serial(1);
#endif

// platform file system
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  #include <InternalFileSystem.h>
  #if defined(QSPIFLASH)
    #include <CustomLFS_QSPIFlash.h>
    DataStore store(InternalFS, QSPIFlash, rtc_clock);
  #else
    #if defined(EXTRAFS)
      #include <CustomLFS.h>
      CustomLFS ExtraFS(0xD4000, 0x19000, 128);
      DataStore store(InternalFS, ExtraFS, rtc_clock);
    #else
      DataStore store(InternalFS, rtc_clock);
    #endif
  #endif
#elif defined(RP2040_PLATFORM)
  #include <LittleFS.h>
  DataStore store(LittleFS, rtc_clock);
#elif defined(ESP32)
  #include <SPIFFS.h>
  DataStore store(SPIFFS, rtc_clock);
#endif

/* GLOBAL OBJECTS */
StdRNG fast_rng;
SimpleMeshTables tables;
MyMesh the_mesh(radio_driver, fast_rng, rtc_clock, tables, store);

/* END GLOBAL OBJECTS */

void halt() {
  while (1) ;
}

/* WIFI RECONNECT TRACKERS */
#if defined(ESP32) && defined(ENABLE_WIFI_INTERFACE)
  #include <esp_wifi.h>
  bool wifi_enabled = false;
  char wifi_ssid[33] = {};
  char wifi_pwd[64] = {};
  bool wifi_needs_reconnect = false;
  bool wifi_radio_suspended = false;
  unsigned long last_wifi_reconnect_attempt = 0;
  unsigned long wifi_resume_at = 0;
  unsigned long wifi_reconnect_delay_ms = 10000;
#endif

#if defined(HELTEC_V4_COMPANION_LIGHT_SLEEP) && HELTEC_V4_COMPANION_LIGHT_SLEEP
#include <esp_bt.h>
#include <esp_bt_main.h>
static bool companion_sleep_enabled = true;
static uint32_t last_usb_host_seen = 0;
#ifdef HELTEC_V4_ALLOW_USB_SLEEP_TEST
extern RADIO_CLASS radio;
static uint32_t usb_sleep_test_until = 0;
static bool radio_wake_test_armed = false;
static int radio_wake_test_error = 0;
static uint32_t radio_wake_test_flags = 0;
#endif

// Local diagnostics and recovery only; these commands never write preferences.
bool handleCompanionPowerCommand(const char* command, char* reply) {
  if (strcmp(command, "get power.runtime") == 0) {
    sprintf(reply, "> bt:%d,suspended:%d,controller:%d,host:%d,bt-error:%d,sleep:%d,heap:%u",
            bluetooth_interface.isEnabled(), bluetooth_interface.isControllerSuspended(),
            esp_bt_controller_get_status(), esp_bluedroid_get_status(), bluetooth_interface.getPowerError(),
            companion_sleep_enabled, ESP.getFreeHeap());
  } else if (strcmp(command, "set bluetooth on") == 0) {
    bluetooth_interface.enable();
    strcpy(reply, bluetooth_interface.isEnabled() ? "OK" : "Error: Bluetooth resume failed");
  } else if (strcmp(command, "set bluetooth off") == 0) {
    bluetooth_interface.disable();
    strcpy(reply, "OK");
  } else if (strcmp(command, "set power.sleep on") == 0) {
    companion_sleep_enabled = true;
    strcpy(reply, "OK");
  } else if (strcmp(command, "set power.sleep off") == 0) {
    companion_sleep_enabled = false;
    strcpy(reply, "OK");
#ifdef HELTEC_V4_ALLOW_USB_SLEEP_TEST
  } else if (strcmp(command, "get power.irqtest") == 0) {
    sprintf(reply, "> error:%d,irq-flags:%lu", radio_wake_test_error, static_cast<unsigned long>(radio_wake_test_flags));
  } else if (strcmp(command, "set power.sleep test") == 0) {
    companion_sleep_enabled = true;
    usb_sleep_test_until = millis() + 10000;
    strcpy(reply, "OK - ten-second USB sleep test; USB may temporarily disconnect");
  } else if (strcmp(command, "set power.sleep irqtest") == 0) {
    companion_sleep_enabled = true;
    usb_sleep_test_until = millis() + 10000;
    radio_wake_test_armed = true;
    strcpy(reply, "OK - test-only SX1262 timeout IRQ wakeup");
  } else if (strcmp(command, "set power.sleep buttontest") == 0) {
    companion_sleep_enabled = true;
    usb_sleep_test_until = millis() + 60000;
    strcpy(reply, "OK - sixty-second PRG wakeup test");
  } else if (strcmp(command, "set power.sleep rxtest") == 0) {
    companion_sleep_enabled = true;
    usb_sleep_test_until = millis() + 120000;
    strcpy(reply, "OK - two-minute radio receive test; USB recovers automatically");
#endif
  } else return false;
  return true;
}
#endif

void setup() {
  board.begin();
  Serial.begin(115200);

#ifdef HAS_EXTERNAL_WATCHDOG
  external_watchdog.begin();
#endif

#ifdef DISPLAY_CLASS
  DisplayDriver* disp = NULL;
  if (display.begin()) {
    disp = &display;
    disp->startFrame();
  #ifdef ST7789
    disp->setTextSize(2);
  #endif
    disp->drawTextCentered(disp->width() / 2, 28, "Loading...");
    disp->endFrame();
  }
#endif

#if defined(ESP32)
  if (!meshcoreMountSpiffs()) {
#ifdef DISPLAY_CLASS
    meshcoreHaltForStorageFailure(disp);
#else
    meshcoreHaltForStorageFailure();
#endif
  }
#endif

  if (!radio_init()) { halt(); }

  fast_rng.begin(radio_driver.getRngSeed());

#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  InternalFS.begin();
  #if defined(QSPIFLASH)
    if (!QSPIFlash.begin()) {
      MESH_DEBUG_PRINTLN("CustomLFS_QSPIFlash: failed to initialize");
    } else {
      MESH_DEBUG_PRINTLN("CustomLFS_QSPIFlash: initialized successfully");
    }
  #else
  #if defined(EXTRAFS)
      ExtraFS.begin();
  #endif
  #endif
  store.begin();
  the_mesh.begin();
#elif defined(RP2040_PLATFORM)
  LittleFS.begin();
  store.begin();
  the_mesh.begin();
#elif defined(ESP32)
  store.begin();
  the_mesh.begin();
#else
  #error "need to define filesystem"
#endif

#ifdef BLE_PIN_CODE
  if (the_mesh.getNodePrefs()->ble_pin != 0) {
    the_mesh.setBLEPin(the_mesh.getNodePrefs()->ble_pin);
  } else {
#ifdef DISPLAY_CLASS
    if (disp != NULL && BLE_PIN_CODE == 123456) {
      the_mesh.setBLEPin(fast_rng.nextInt(100000, 1000000));
    } else
#endif
    {
      the_mesh.setBLEPin(BLE_PIN_CODE);
    }
  }
#endif

// add bluetooth interface
#if defined(BLE_PIN_CODE)
  char *prefix = BLE_NAME_PREFIX;
  char *ble_name = the_mesh.getNodePrefs()->node_name;
  if (the_mesh.getNodePrefs()->ble_name[0]) {
    prefix = "";
    ble_name = the_mesh.getNodePrefs()->ble_name;
  }
  bluetooth_interface.begin((const char *) prefix, ble_name, the_mesh.getBLEPin());
  interface_manager.addInterface(InterfaceType::Bluetooth, &bluetooth_interface);
#endif

// add wifi interface
#ifdef ENABLE_WIFI_INTERFACE
  auto* wifi_prefs = the_mesh.getNodePrefs();
  StrHelper::strncpy(wifi_ssid, wifi_prefs->getWifiSSID(), sizeof(wifi_ssid));
  StrHelper::strncpy(wifi_pwd, wifi_prefs->getWifiPassword(), sizeof(wifi_pwd));
  wifi_enabled = wifi_prefs->shouldStartWifi();
  if (wifi_enabled) {
  board.setInhibitSleep(true);   // prevent generic sleep while Wi-Fi owns the radio
  WiFi.mode(WIFI_STA);
#if defined(HELTEC_V4_WIFI_AGGRESSIVE_BACKOFF) && HELTEC_V4_WIFI_AGGRESSIVE_BACKOFF
  WiFi.setAutoReconnect(false);
#else
  WiFi.setAutoReconnect(true);
#endif

  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info){
      (void)info;
      if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
          WIFI_DEBUG_PRINTLN("WiFi disconnected. Flagging for reconnect...");
          wifi_needs_reconnect = true;
      } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
          WIFI_DEBUG_PRINTLN("WiFi connected successfully!");
          wifi_needs_reconnect = false;
          wifi_radio_suspended = false;
          wifi_reconnect_delay_ms = 10000;
      }
  });

  WiFi.setSleep(true);
#if defined(HELTEC_V4_WIFI_POWER_SAVE) && HELTEC_V4_WIFI_POWER_SAVE
  #if defined(HELTEC_V4_WIFI_AGGRESSIVE_BACKOFF) && HELTEC_V4_WIFI_AGGRESSIVE_BACKOFF
  esp_wifi_set_ps(WIFI_PS_MAX_MODEM);
  #else
  esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  #endif
#endif
  WiFi.begin(wifi_ssid, wifi_pwd);
  wifi_interface.begin(TCP_PORT);
  interface_manager.addInterface(InterfaceType::WiFi, &wifi_interface);
  }
#endif

// add usb interface
#if defined(ENABLE_USB_INTERFACE)
  usb_serial_interface.begin(Serial);
  interface_manager.addInterface(InterfaceType::USB, &usb_serial_interface);
#endif

// add ethernet interface
#if defined(ETHERNET_ENABLED)
  ethernet_interface.begin();
  interface_manager.addInterface(InterfaceType::Ethernet, &ethernet_interface);
#endif

#ifdef HAS_ESP_MDNS
  if (wifi_enabled) {
    const char* nodeName = the_mesh.getNodeName();
  
    // "meshcore_" prefix + sanitized node name, capped at 63 chars (max DNS label length)
    char mdnsName[64];
    const size_t prefixLen = snprintf(mdnsName, sizeof(mdnsName), "meshcore_");
    size_t pos = prefixLen;
    for (size_t i = 0; nodeName[i] != '\0' && pos < sizeof(mdnsName) - 1; ++i) {
      const char c = nodeName[i];
      if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_') {
        mdnsName[pos++] = c;
      }
    }
    mdnsName[pos] = '\0';
  
    if (!MDNS.begin(mdnsName)) {
      WIFI_DEBUG_PRINTLN("mDNS failed to start!");
    } else {
      MDNS.addService("meshcore", "tcp", TCP_PORT);
      MDNS.addServiceTxt("meshcore", "tcp", "node-name", nodeName);
      MDNS.addServiceTxt("meshcore", "tcp", "firmware-version", FIRMWARE_VERSION);
      char protocol[12];
      snprintf(protocol, sizeof(protocol), "%d", (int)FIRMWARE_VER_CODE);
      MDNS.addServiceTxt("meshcore", "tcp", "protocol-version", (const char*)protocol);
      MDNS.addServiceTxt("meshcore", "tcp", "build-date", __DATE__);
      MDNS.addServiceTxt("meshcore", "tcp", "build-time", __TIME__);
    }
  }
#endif

// add hardware serial interface
#if defined(SERIAL_RX)
  companion_serial.setPins(SERIAL_RX, SERIAL_TX);
  companion_serial.begin(115200);
  hardware_serial_interface.begin(companion_serial);
  interface_manager.addInterface(InterfaceType::HardwareSerial, &hardware_serial_interface);
#endif

  the_mesh.startInterface(interface_manager);
  sensors.begin();

#if ENV_INCLUDE_GPS == 1
  the_mesh.applyGpsPrefs();
#endif

#ifdef DISPLAY_CLASS
  ui_task.begin(disp, &sensors, the_mesh.getNodePrefs(), &interface_manager, &the_mesh, the_mesh.getBLEPin(), FIRMWARE_VERSION, FIRMWARE_BUILD_DATE);
  the_mesh.setListener(&ui_task);
#ifdef EINK_REFRESH_LOOP
  if (disp != NULL) disp->setBusyHook(loopDuringDisplayRefresh);
#endif
#endif

  board.onBootComplete();
}

// Work that must keep running even while the UI is blocked (e.g. by an e-ink refresh).
// Called from loop() and from the display busy hook, so both always run the same set.
static void loopCore() {
  board.loop();
  the_mesh.loop();
  interface_manager.loop();
  sensors.loop();
}

#if defined(DISPLAY_CLASS) && defined(EINK_REFRESH_LOOP)
// Runs from inside the e-ink busy wait, so radio/BLE/sensors keep going during a panel refresh.
// Must not touch the display: UI listener callbacks only update state and schedule the next frame.
static void loopDuringDisplayRefresh() {
  static bool active = false;
  if (active) return;
  active = true;
  loopCore();
  active = false;
}
#endif

void loop() {
  loopCore();
#ifdef DISPLAY_CLASS
  ui_task.loop();
#endif
  rtc_clock.tick();
#ifdef HAS_EXTERNAL_WATCHDOG
  external_watchdog.loop();
#endif

  if (!the_mesh.hasPendingWork()) {
#if defined(NRF52_PLATFORM)
    board.sleep(0); // nRF ignores seconds param, sleeps whenever possible
#endif
  }

#if defined(ESP32) && defined(ENABLE_WIFI_INTERFACE)
  if (wifi_enabled) {
#if defined(HELTEC_V4_WIFI_AGGRESSIVE_BACKOFF) && HELTEC_V4_WIFI_AGGRESSIVE_BACKOFF
  // The explicit low-power Wi-Fi target turns the radio fully off between
  // attempts. It is intentionally unavailable while suspended.
  if (wifi_needs_reconnect) {
    const unsigned long now = millis();
    if (!wifi_radio_suspended) {
      wifi_radio_suspended = true;
      wifi_resume_at = now + wifi_reconnect_delay_ms;
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
    } else if (static_cast<long>(now - wifi_resume_at) >= 0) {
      WIFI_DEBUG_PRINTLN("Powering WiFi for a reconnect attempt...");
      WiFi.mode(WIFI_STA);
      WiFi.setSleep(true);
      esp_wifi_set_ps(WIFI_PS_MAX_MODEM);
      wifi_needs_reconnect = false; // a new disconnect event schedules the next attempt
      wifi_radio_suspended = false;
      last_wifi_reconnect_attempt = now;
      WiFi.begin(wifi_ssid, wifi_pwd);
      wifi_interface.begin(TCP_PORT);
      wifi_reconnect_delay_ms = min(wifi_reconnect_delay_ms * 2UL, 900000UL);
    }
  }
#else
  if (wifi_needs_reconnect &&
      (millis() - last_wifi_reconnect_attempt > wifi_reconnect_delay_ms)) {
    WIFI_DEBUG_PRINTLN("Attempting manual WiFi reconnect...");
    WiFi.disconnect();
    WiFi.reconnect();
    last_wifi_reconnect_attempt = millis();
    wifi_reconnect_delay_ms = min(wifi_reconnect_delay_ms * 2UL, 300000UL);
  }
#endif
  }
#endif

#if defined(HELTEC_V4_COMPANION_LIGHT_SLEEP) && HELTEC_V4_COMPANION_LIGHT_SLEEP
  bool usb_host_active = false;
#if ARDUINO_USB_MODE == 1 && ARDUINO_USB_CDC_ON_BOOT
  if (HWCDC::isPlugged()) last_usb_host_seen = millis();
  // Manual light sleep stops the integrated USB Serial/JTAG peripheral. Keep
  // the computer connection, and give enumeration a two-second grace period.
  usb_host_active = HWCDC::isPlugged() || static_cast<uint32_t>(millis() - last_usb_host_seen) < 2000;
#endif
#ifdef HELTEC_V4_ALLOW_USB_SLEEP_TEST
  if (usb_sleep_test_until) {
    if (static_cast<int32_t>(millis() - usb_sleep_test_until) >= 0) {
      usb_sleep_test_until = 0;
      companion_sleep_enabled = false;
      // Test-only: reconnect the USB peripheral after its deliberate loss.
      Serial.end();
      delay(30);
      Serial.begin(115200);
    } else usb_host_active = false;
  }
#endif
  if (companion_sleep_enabled && !usb_host_active && !the_mesh.hasPendingWork() && radio_driver.isInRecvMode() &&
      bluetooth_interface.isControllerSuspended() && !sensors.isGpsReceiverOn()
#ifdef ENABLE_WIFI_INTERFACE
      && !wifi_enabled
#endif
#ifdef DISPLAY_CLASS
      && !ui_task.isDisplayOn() && ui_task.isBuzzerQuiet()
#endif
      ) {
#ifdef HELTEC_V4_ALLOW_USB_SLEEP_TEST
    const bool running_irq_test = radio_wake_test_armed;
    if (radio_wake_test_armed) {
      radio_wake_test_armed = false;
      // Generate a hardware DIO1 event ten milliseconds into MCU sleep.
      // Normal recvRaw() restarts continuous RX immediately afterward. This
      // diagnostic is excluded from the installed production build.
      radio_wake_test_error = radio.standby();
      if (radio_wake_test_error == RADIOLIB_ERR_NONE) radio_wake_test_error = radio.clearIrqStatus(RADIOLIB_SX126X_IRQ_ALL);
      if (radio_wake_test_error == RADIOLIB_ERR_NONE) radio_wake_test_error = radio.setDioIrqParams(RADIOLIB_SX126X_IRQ_RX_DONE | RADIOLIB_SX126X_IRQ_TIMEOUT,
                            RADIOLIB_SX126X_IRQ_RX_DONE | RADIOLIB_SX126X_IRQ_TIMEOUT);
      if (radio_wake_test_error == RADIOLIB_ERR_NONE) radio_wake_test_error = radio.setRx(640); // SX1262 timer steps are 15.625 us.
    }
#endif
    board.sleepWhileReceiving(20);
#ifdef HELTEC_V4_ALLOW_USB_SLEEP_TEST
    if (running_irq_test) radio_wake_test_flags = radio.getIrqFlags();
#endif
    radio_driver.pollLatchedReceiveIRQ();
    // Yield below even after a successful sleep, so the FreeRTOS idle tasks
    // and watchdog servicing are not starved by repeated manual sleeps.
  }
#endif
  board.idle();
}
