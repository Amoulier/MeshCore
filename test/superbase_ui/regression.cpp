#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <stdexcept>
#include <string>
#include <vector>
#include <helpers/TxtDataHelpers.h>
#include <helpers/ui/SuperbaseSupport.h>

#define MUZI_BASE_SUPERIO
#define UI_HAS_JOYSTICK 1
#define UI_DISCOVER_SCREEN 0
#define PIN_USER_BTN 7
#define PIN_STATUS_LED 9
#define PIN_BUZZER 22
#define ENV_INCLUDE_GPS 1
#define AUTO_OFF_MILLIS 15000
#define LED_ON_MILLIS 20
#define LED_ON_MSG_MILLIS 200
#define LED_CYCLE_MILLIS 4000
#define PRESS_LABEL "press Enter"
#define MESH_DEBUG_PRINTLN(...)
#define KEY_LEFT 0xB4
#define KEY_RIGHT 0xB7
#define KEY_SELECT 10
#define KEY_ENTER 13
#define KEY_CANCEL 27
#define KEY_NEXT 0xF1
#define KEY_PREV 0xF2
#define BUTTON_EVENT_NONE 0
#define BUTTON_EVENT_CLICK 1
#define BUTTON_EVENT_LONG_PRESS 2
#define BUTTON_EVENT_DOUBLE_CLICK 3
#define BUTTON_EVENT_TRIPLE_CLICK 4

static uint32_t now_ms;
uint32_t millis() { return now_ms; }
namespace UIColor { enum { primary_txt, secondary_txt, corp_blue, popup_bkg, popup_txt, window_bkg, warning_txt }; }
namespace mesh {
struct MainBoard { int reboots = 0, poweroffs = 0; void reboot() { reboots++; } void powerOff() { poweroffs++; } };
struct RTCClock {};
struct Packet { bool flood = false; bool isRouteFlood() const { return flood; } uint8_t getPathHashCount() const { return 2; } };
}
struct ContactInfo { char name[32] = "Test sender"; };
struct ChannelDetails { char name[32] = "Test channel"; };
struct NodePrefs {
  uint8_t buzzer_quiet = 0, superbase_buzzer_mode = superbase::All;
  uint8_t superbase_ble_enabled = 1, superbase_leds_enabled = 1;
  uint32_t ui_auto_off_delay = 15;
  int ui_backlight_delay = 3, ui_max_partial = 0;
  bool ui_backlight_on_msgs = false, ui_backlight_on_keys = false;
  bool ui_auto_off_blank = true, ui_auto_off_keep_msgs = true;
};
struct LocationProvider {
  int once_calls = 0;
  bool hasHardwareEnableState() const { return true; }
  bool isHardwareEnabled() const { return true; }
  bool startOnce() { once_calls++; return true; }
};
struct SensorManager {
  bool gps = true;
  LocationProvider location;
  int getNumSettings() const { return 1; }
  const char* getSettingName(int) const { return "gps"; }
  const char* getSettingValue(int) const { return gps ? "1" : "0"; }
  LocationProvider* getLocationProvider() { return &location; }
};
struct MultiSerialInterface {
  bool connected = true, enabled = true;
  bool isConnected() const { return connected; }
  bool isBluetoothEnabled() const { return enabled; }
  void enableBluetooth() { enabled = true; }
  void disableBluetooth() { enabled = false; }
};
struct BaseChatMesh { int saves = 0, rescues = 0; void savePrefs() { saves++; } void enterCLIRescue() { rescues++; } };
struct Board : mesh::MainBoard {
  bool leds = true, status = false;
  int led_writes = 0;
  superbase::ChargeState charge = superbase::ChargeState::Battery;
  superbase::ChargeState getChargeState() const { return charge; }
  bool areLedsEnabled() const { return leds; }
  void setLedsEnabled(bool enabled) { leds = enabled; if (!enabled) status = false; }
  void writeStatusLed(bool active) { led_writes++; status = leds && active; }
} board;
mesh::RTCClock rtc_clock;
struct DisplayDriver {
  bool on = false;
  int frames = 0, on_calls = 0, off_calls = 0, text_size = 0, color = 0;
  struct Bitmap { int x, y, w, h; const uint8_t* data; };
  std::vector<Bitmap> bitmaps;
  std::vector<std::string> captions;
  std::vector<int> caption_x, caption_y;
  bool isOn() const { return on; }
  bool isEink() const { return false; }
  void turnOn(int = 0) { on = true; on_calls++; }
  void turnOff(bool = false) { on = false; off_calls++; }
  void startFrame() { frames++; }
  void endFrame() {}
  int width() const { return 128; }
  int height() const { return 128; }
  void setTextSize(int value) { text_size = value; }
  void setColor(int value) { color = value; }
  void fillRect(int,int,int,int) {}
  void drawRect(int,int,int,int) {}
  void drawTextCentered(int x, int y, const char* text) {
    caption_x.push_back(x); caption_y.push_back(y); captions.emplace_back(text);
  }
  void drawXbm(int x, int y, const uint8_t* data, int w, int h) { bitmaps.push_back({x,y,w,h,data}); }
};
struct UIScreen {
  int renders = 0, polls = 0;
  std::vector<char> inputs;
  virtual ~UIScreen() = default;
  virtual int render(DisplayDriver&) { renders++; return 1000; }
  virtual bool handleInput(char c) { inputs.push_back(c); return true; }
  virtual void poll() { polls++; }
};
enum class UIEventType { none, contactMessage, channelMessage, roomMessage, newContactMessage, ack };
struct AbstractUITask {
  mesh::MainBoard* _board;
  MultiSerialInterface* _interfaceManager = nullptr;
  AbstractUITask(mesh::MainBoard* value) : _board(value) {}
  bool hasConnection() const { return _interfaceManager->isConnected(); }
  uint16_t getBattMilliVolts() const { return 4000; }
  bool isBluetoothEnabled() const { return _interfaceManager->isBluetoothEnabled(); }
  void enableBluetooth() { _interfaceManager->enableBluetooth(); }
  void disableBluetooth() { _interfaceManager->disableBluetooth(); }
  virtual void notify(UIEventType) = 0;
  virtual void loop() = 0;
  virtual void onMessageRecv(mesh::Packet*, const ContactInfo&, uint8_t,uint32_t,const char*) = 0;
  virtual void onChannelMessageRecv(mesh::Packet*,ChannelDetails&,const char*) = 0;
  virtual void onQueueSizeChanged(int) = 0;
  virtual void onDiscoveredContact(ContactInfo&,bool,uint8_t,const uint8_t*) = 0;
  virtual void onControlDataRecv(const mesh::Packet*) = 0;
};
struct genericBuzzer {
  bool muted = true, playing = false;
  int sounds = 0, startup_sounds = 0, shutdown_sounds = 0;
  void begin() {}
  void quiet(bool value) { muted = value; if (value) playing = false; }
  bool isQuiet() const { return muted; }
  void play(const char*) { if (!muted) { sounds++; playing = true; } }
  void startup() { if (!muted) startup_sounds++; }
  void shutdown() { if (!muted) shutdown_sounds++; }
  bool isPlaying() const { return playing; }
  void loop() { playing = false; }
};
struct SuperbaseButton {
  std::deque<int> events;
  int begins = 0;
  void begin() { begins++; }
  bool isPressed() const { return false; }
  int check() { if (events.empty()) return BUTTON_EVENT_NONE; int value=events.front(); events.pop_front(); return value; }
};
SuperbaseButton user_btn, joystick_left, joystick_right, joystick_up, joystick_down, back_btn;
#include "ui-declaration.inc"
struct SplashScreen : UIScreen { SplashScreen(UITask*,const char*,const char*) {} };
struct HomeScreen : UIScreen {
  HomeScreen(UITask*,mesh::RTCClock*,SensorManager*,NodePrefs*) {}
  void addToRecents(ContactInfo&) {}
};
struct MsgPreviewScreen : UIScreen {
  int previews = 0;
  MsgPreviewScreen(UITask*,mesh::RTCClock*) {}
  void addPreview(uint8_t,const char*,const char*) { previews++; }
};
#include "ui-copy.inc"
#include "ui-methods.inc"
#include "ui-icons.inc"
#include "ui-pages.inc"

void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
struct Fixture {
  NodePrefs prefs;
  SensorManager sensors;
  MultiSerialInterface serial;
  BaseChatMesh mesh;
  DisplayDriver display;
  UITask ui{&board,&display};
  Fixture(uint8_t mode=superbase::All, uint32_t delay=15, bool quiet=false) {
    board = Board{};
    for (auto* button : {&user_btn,&joystick_left,&joystick_right,&joystick_up,&joystick_down,&back_btn}) *button = {};
    prefs.superbase_buzzer_mode=mode; prefs.buzzer_quiet=quiet; prefs.ui_auto_off_delay=delay;
    ui.begin(&display,&sensors,&prefs,&serial,&mesh,123456,"test","test");
    ui._charge_state = uint8_t(board.charge);
    ui._charge_checked_at = now_ms;
  }
  ~Fixture() {
    delete static_cast<SplashScreen*>(ui.splash);
    delete static_cast<HomeScreen*>(ui.home);
    delete static_cast<MsgPreviewScreen*>(ui.msg_preview);
  }
};

void configured_deadline() {
  now_ms=1000; Fixture f(superbase::All,60);
  now_ms=17000; f.ui.loop(); require(f.display.on,"Configured 60s screen delay was overwritten by 15s");
  now_ms=61000; f.ui.loop(); require(!f.display.on,"Configured screen deadline did not expire");
}
void mode_startups() {
  for (uint8_t mode=0; mode<superbase::ModeCount; mode++) {
    now_ms=100; Fixture f(mode);
    require(f.ui.buzzer.startup_sounds == (mode==superbase::All || mode==superbase::System),"Startup sound policy changed");
    require(f.prefs.buzzer_quiet == (mode==superbase::Silent),"Buzzer boolean is inconsistent with mode");
  }
  Fixture legacy(superbase::All,15,true);
  require(legacy.prefs.superbase_buzzer_mode==superbase::Silent,"Legacy mute not migrated");
}
void invalid_mode() {
  now_ms=100; Fixture f(255); f.ui.loop();
  require(f.prefs.superbase_buzzer_mode==superbase::Silent && f.ui.isBuzzerQuiet() && f.prefs.buzzer_quiet,"Invalid mode does not remain safely muted");
}
void sound_matrix() {
  const bool expected[5][3]={{1,1,1},{0,0,0},{1,1,0},{0,0,1},{1,0,0}};
  const UIEventType events[]={UIEventType::contactMessage,UIEventType::channelMessage,UIEventType::ack};
  for (uint8_t mode=0;mode<5;mode++) {
    now_ms=100; Fixture f(mode);
    for (int i=0;i<3;i++) { int before=f.ui.buzzer.sounds; f.ui.notify(events[i]); require(f.ui.buzzer.sounds-before==expected[mode][i],"Buzzer event policy differs from agreed matrix"); }
  }
}
void connected_messages() {
  now_ms=100; Fixture f(superbase::Notifications);
  mesh::Packet packet; ContactInfo from; ChannelDetails channel;
  int before=f.ui.buzzer.sounds;
  f.ui.onMessageRecv(&packet,from,TXT_TYPE_CLI_DATA,0,"query");
  require(f.ui.buzzer.sounds==before,"CLI data generated message sound");
  f.ui.onMessageRecv(&packet,from,TXT_TYPE_PLAIN,0,"direct");
  f.ui.onChannelMessageRecv(&packet,channel,"channel");
  require(f.ui.buzzer.sounds==before+2,"Phone connection suppresses message sounds");
}
void direct_only_channel() {
  now_ms=100; Fixture f(superbase::DirectOnly);
  mesh::Packet packet; ChannelDetails channel; auto* previous=f.ui.curr;
  f.ui.onChannelMessageRecv(&packet,channel,"channel");
  require(f.ui.curr==previous && f.ui.buzzer.sounds==0,"Channel interrupts DMs Only screen/sound");
  require(static_cast<MsgPreviewScreen*>(f.ui.msg_preview)->previews==1,"Silent channel message was dropped");
}
void persistent_controls() {
  now_ms=100; Fixture f;
  for (uint8_t i=1;i<=5;i++) { f.ui.toggleBuzzer(); require(f.prefs.superbase_buzzer_mode==i%5,"Buzzer sequence changed"); require(f.prefs.buzzer_quiet==(i%5==superbase::Silent),"Buzzer mute flag not updated"); }
  f.ui.disableBluetooth(); require(!f.serial.enabled && !f.prefs.superbase_ble_enabled,"Bluetooth Off not applied/persisted");
  f.ui.enableBluetooth(); require(f.serial.enabled && f.prefs.superbase_ble_enabled,"Bluetooth On not applied/persisted");
  f.ui.toggleLeds(); require(!board.leds && !f.prefs.superbase_leds_enabled,"LED Off not applied/persisted");
  f.ui.toggleLeds(); require(board.leds && f.prefs.superbase_leds_enabled,"LED On not applied/persisted");
  require(f.mesh.saves==9,"Control changes did not request preference saves");
}
void six_controls() {
  now_ms=20000; Fixture f;
  SuperbaseButton* buttons[]={&user_btn,&joystick_left,&joystick_right,&joystick_up,&joystick_down};
  const char keys[]={KEY_ENTER,char(KEY_LEFT),char(KEY_RIGHT),char(KEY_PREV),char(KEY_NEXT)};
  for (int i=0;i<5;i++) { require(buttons[i]->begins==1,"Navigation input not initialized"); buttons[i]->events.push_back(BUTTON_EVENT_CLICK); f.ui.loop(); require(f.ui.curr->inputs.back()==keys[i],"Navigation input maps to wrong action"); }
  require(back_btn.begins==1,"Back input not initialized");
  auto count=f.ui.curr->inputs.size(); back_btn.events.push_back(BUTTON_EVENT_CLICK); f.ui.loop();
  require(!f.display.on && f.ui.curr->inputs.size()==count,"Back does not exclusively sleep screen");
  user_btn.events.push_back(BUTTON_EVENT_CLICK); f.ui.loop();
  require(f.display.on && f.ui.curr->inputs.size()==count,"Center does not wake/consume event");
}
void held_and_multiple_controls() {
  now_ms=100; Fixture f;
  user_btn.events.push_back(BUTTON_EVENT_LONG_PRESS); f.ui.loop(); require(f.mesh.rescues==1,"Early long press lost rescue");
  now_ms=10000; joystick_up.events.push_back(BUTTON_EVENT_LONG_PRESS); f.ui.loop(); require(f.ui.curr->inputs.back()==char(KEY_PREV),"Long direction lost normal action");
  back_btn.events.push_back(BUTTON_EVENT_DOUBLE_CLICK); f.ui.loop(); require(!f.ui._locked,"New double-Back lock unexpectedly enabled on SuperBase");
  back_btn.events.push_back(BUTTON_EVENT_TRIPLE_CLICK); f.ui.loop(); require(f.prefs.superbase_buzzer_mode==superbase::Silent,"Triple Back no longer changes buzzer");
  joystick_left.events.push_back(BUTTON_EVENT_CLICK); joystick_down.events.push_back(BUTTON_EVENT_CLICK);
  f.ui.loop(); require(!joystick_down.events.empty(),"Processing one event discarded another input");
  f.ui.loop(); require(f.ui.curr->inputs.back()==char(KEY_NEXT),"Pending direction was not processed");
}
void refresh_after_half_wrap() {
  now_ms=0x80001000u; Fixture f(superbase::All,0);
  f.ui.setCurrScreen(f.ui.home); f.ui.loop();
  require(f.ui.home->renders==1,"Forced screen refresh stalls after 24.8 days");
  mesh::Packet packet; ContactInfo from;
  f.ui.onMessageRecv(&packet,from,TXT_TYPE_PLAIN,0,"direct"); f.ui.loop();
  require(f.ui.msg_preview->renders==1,"Message refresh stalls after 24.8 days");
}
void wrap_deadlines_and_alert() {
  now_ms=0xfffffff0u; Fixture f(superbase::All,1);
  f.ui.showAlert("wrap",32); f.ui.loop();
  require(!f.display.captions.empty() && f.display.captions.back()=="wrap","Alert not rendered across rollover");
  now_ms=17; f.display.captions.clear(); f.ui.loop();
  require(f.display.captions.empty(),"Alert did not expire after rollover");
  now_ms=984; f.ui.loop(); require(!f.display.on,"Screen timeout failed across rollover");
}
void bounded_alert() {
  now_ms=100; Fixture f;
  std::string text(1024,'x'); f.ui._msgcount=12345; f.ui.showAlert(text.c_str(),1000);
  require(std::strlen(f.ui._alert)==79 && f.ui._msgcount==12345,"Alert copy exceeds its buffer");
  now_ms=0xfffffff0u; f.ui.showAlert("zero",16); require(f.ui._alert_expiry==1,"Zero alert deadline is confused with no alert");
}
void heartbeat_wrap_and_off() {
  now_ms=0x7ffffff0u; Fixture f(superbase::All,0);
  f.ui.next_led_change=now_ms; f.ui.userLedHandler(); require(board.status,"Heartbeat did not start near signed rollover");
  now_ms+=20; f.ui.userLedHandler(); require(!board.status,"Heartbeat failed across signed rollover");
  f.ui.toggleLeds(); now_ms+=4000; f.ui.userLedHandler(); require(!board.status,"Disabled LEDs resume with heartbeat");
}
void gps_page_is_read_only() {
  now_ms=100; Fixture f;
  for (bool state : {false,true}) { f.sensors.gps=state; require(f.ui.getGPSState()==state,"GPS page state is stale"); f.ui.toggleGPS(); f.ui.triggerGPS(); require(f.sensors.gps==state && !f.sensors.location.once_calls && !f.mesh.saves,"GPS page changes switch-controlled power"); }
}
void control_page_style() {
  now_ms=100; Fixture f; ControlPageFixture page{&f.ui,&f.prefs};
  page.drawBLUETOOTH(f.display);
  auto reference=f.display.bitmaps.back(); auto caption_y=f.display.caption_y.back();
  for (bool enabled : {false,true}) {
    board.setLedsEnabled(enabled); page.drawLEDS(f.display); auto icon=f.display.bitmaps.back();
    require(icon.x==reference.x && icon.y==reference.y && icon.w==reference.w && icon.h==reference.h && f.display.caption_y.back()==caption_y,"LED page differs from Bluetooth layout");
    require(icon.data==(enabled?superbase_led_on:superbase_led_off),"LED state selects incorrect approved icon");
  }
  for (uint8_t mode=0;mode<5;mode++) {
    f.prefs.superbase_buzzer_mode=mode; page.drawSOUNDS(f.display); auto icon=f.display.bitmaps.back();
    require(icon.x==reference.x && icon.y==reference.y && icon.w==32 && icon.h==32 && f.display.caption_y.back()==caption_y,"Buzzer page differs from Bluetooth layout");
    require(icon.data==(mode==superbase::Silent?superbase_buzzer_off:superbase_buzzer_on),"Buzzer state selects incorrect approved icon");
    require(f.display.captions.back()==std::string(superbase::soundLabel(mode))+": press Enter","Buzzer mode caption lost");
  }
}
int main() {
  int failed=0;
  for (auto test : {configured_deadline,mode_startups,invalid_mode,sound_matrix,connected_messages,
                    direct_only_channel,persistent_controls,six_controls,held_and_multiple_controls,
                    refresh_after_half_wrap,wrap_deadlines_and_alert,bounded_alert,
                    heartbeat_wrap_and_off,gps_page_is_read_only,control_page_style}) {
    try { test(); } catch (const std::exception& error) { std::fprintf(stderr,"FAIL: %s\n",error.what()); failed++; }
  }
  std::printf("SuperBase UI scenarios: %d/15 passed\n",15-failed);
  return failed ? 1 : 0;
}
