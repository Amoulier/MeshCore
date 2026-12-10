#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <helpers/ui/SuperbaseSupport.h>

static uint32_t now;
uint32_t millis() { return now; }
template<class T> T constrain(T value, int low, int high) {
  return value < T(low) ? T(low) : value > T(high) ? T(high) : value;
}
struct Prefs {
  double node_lat = 0, node_lon = 0;
  bool dirty = true;
  uint8_t buzzer_quiet = 0, superbase_buzzer_mode = superbase::All;
  uint8_t gps_enabled = 1;
  uint32_t gps_interval = 17;
  void clearDirty() { dirty = false; }
};
struct Store {
  bool writable = false;
  int writes = 0;
  bool savePrefs(Prefs&) { ++writes; return writable; }
};
static struct {
  double node_lat = 12, node_lon = 34;
  bool setSettingValue(const char* name, const char*) { return strcmp(name, "gps_interval") == 0; }
} sensors;
struct BaseChatMesh {
  virtual void savePrefs() {}
  void loop() {}
  virtual ~BaseChatMesh() = default;
};
class MyMesh : public BaseChatMesh {
public:
  Prefs _prefs;
  Store store;
  Store* _store = &store;
  bool _prefs_save_pending = false;
  uint32_t _prefs_retry_at = 0;
  uint32_t dirty_contacts_expiry = 0;
  int contacts_saved = 0;
  uint8_t cmd_frame[80] = {};
  int ok_frames = 0, error_frames = 0;
  static constexpr int ERR_CODE_ILLEGAL_ARG = 3;
  void writeOKFrame() { ++ok_frames; }
  void writeErrFrame(int code) { assert(code == ERR_CODE_ILLEGAL_ARG); ++error_frames; }
  void saveContacts() { ++contacts_saved; }
  #include "persistence-production.inc"
  void loop();
  bool command(const char* command, char* reply) {
    #include "buzzer-cli-production.inc"
    return false;
  }
  void custom(const char* payload) {
    size_t len = strlen(payload) + 1;
    memcpy(cmd_frame + 1, payload, len);
    #include "custom-var-production.inc"
  }
};
#include "retry-production.inc"

int main() {
  MyMesh mesh;
  BaseChatMesh& base = mesh;
  now = UINT32_MAX - 2000;
  base.savePrefs();
  assert(mesh.store.writes == 1 && mesh._prefs.dirty && mesh._prefs_save_pending);
  assert(mesh._prefs.node_lat == sensors.node_lat && mesh._prefs.node_lon == sensors.node_lon);
  now += 4999;
  mesh.loop();
  assert(mesh.store.writes == 1);
  now += 1;
  mesh.loop();
  assert(mesh.store.writes == 2 && mesh._prefs_save_pending && mesh._prefs.dirty);
  now += 4999;
  mesh.loop();
  assert(mesh.store.writes == 2);
  now += 1;
  mesh.store.writable = true;
  mesh.loop();
  assert(mesh.store.writes == 3 && !mesh._prefs_save_pending && !mesh._prefs.dirty);
  now += 10000;
  mesh.loop();
  assert(mesh.store.writes == 3);

  mesh.store.writable = false;
  mesh._prefs.dirty = true;
  mesh.dirty_contacts_expiry = 123;
  assert(!mesh.prepareForShutdown());
  assert(mesh.contacts_saved == 0 && mesh.dirty_contacts_expiry == 123 && mesh._prefs.dirty);
  mesh.store.writable = true;
  assert(mesh.prepareForShutdown());
  assert(mesh.contacts_saved == 1 && mesh.dirty_contacts_expiry == 0 && !mesh._prefs.dirty);
  assert(mesh.prepareForShutdown() && mesh.contacts_saved == 1);

  char reply[80];
  for (uint8_t initial = 0; initial < superbase::ModeCount; ++initial) {
    mesh._prefs.superbase_buzzer_mode = initial;
    mesh._prefs.buzzer_quiet = initial == superbase::Silent;
    assert(mesh.command("set buzzer on", reply));
    assert(mesh._prefs.superbase_buzzer_mode == superbase::All && !mesh._prefs.buzzer_quiet);
    assert(mesh.command("get buzzer", reply) && strcmp(reply, "> on") == 0);
    assert(mesh.command("set buzzer off", reply));
    assert(mesh._prefs.superbase_buzzer_mode == superbase::Silent && mesh._prefs.buzzer_quiet);
    assert(mesh.command("get buzzer", reply) && strcmp(reply, "> off") == 0);
    int previous = mesh.store.writes;
    assert(mesh.command("set buzzer bogus", reply));
    assert(strncmp(reply, "Error:", 6) == 0 && previous == mesh.store.writes);
    assert(mesh._prefs.superbase_buzzer_mode == superbase::Silent && mesh._prefs.buzzer_quiet);
  }
  mesh.store.writable = false;
  assert(mesh.command("set buzzer on", reply));
  assert(mesh._prefs_save_pending);

  mesh.store.writable = true;
  mesh._prefs.node_lat = 56;
  mesh._prefs.node_lon = 78;
  int previous_writes = mesh.store.writes;
  for (const char* rejected : {"gps:0", "gps:1", "gps_once:1", "gps_period:30"}) {
    mesh.custom(rejected);
    assert(mesh._prefs.gps_enabled == 1 && mesh._prefs.gps_interval == 17);
    assert(mesh._prefs.node_lat == 56 && mesh._prefs.node_lon == 78);
    assert(mesh.store.writes == previous_writes && mesh.ok_frames == 0);
  }
  assert(mesh.error_frames == 4);
  mesh.custom("gps_interval:23");
  assert(mesh.ok_frames == 1 && mesh._prefs.gps_interval == 23 && mesh.store.writes == previous_writes + 1);
  std::cout << "Companion persistence, rollover retries, shutdown guard and five-mode CLI PASS\n";
}
