#include <cassert>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <helpers/ConfigSerializer.h>
#include <helpers/ui/SuperbaseSupport.h>
#include "hex-production.inc"

class NodePrefs : public ConfigSerializer {
  class Companion : public ConfigSerializer {
  public:
    uint8_t mode = superbase::DirectOnly;
    uint8_t leds = 0;
    void structure() override { def("buzz_mode", mode); def("led_en", leds); }
  } companion;
public:
  char name[32] = "SuperBase";
  uint32_t interval = 19;
  void structure() override { def("name", name, sizeof(name)); def("interval", interval); def("comp", companion); }
  uint8_t mode() { return companion.mode; }
};
struct FS {
  std::map<std::string, std::string> files;
  std::vector<std::string> phases;
  bool can_open = true, can_remove = true, can_rename = true;
  int writes = 0, fail_write = -1, renames = 0;
  struct File : Stream {
    FS* fs;
    std::string path;
    size_t offset = 0;
    bool valid;
    File(FS* fs, const char* path, bool valid) : fs(fs), path(path), valid(valid) { }
    explicit operator bool() const { return valid; }
    int available() override { return fs->files[path].size() - offset; }
    int read() override { return available() ? uint8_t(fs->files[path][offset++]) : -1; }
    int peek() override { return available() ? uint8_t(fs->files[path][offset]) : -1; }
    size_t write(uint8_t value) override { return write(&value, 1); }
    size_t write(const uint8_t* bytes, size_t length) override {
      size_t accepted = length;
      if (++fs->writes == fs->fail_write && length) --accepted;
      fs->files[path].append(reinterpret_cast<const char*>(bytes), accepted);
      return accepted;
    }
    void flush() override { fs->phases.push_back("flush"); }
    void close() { fs->phases.push_back("close"); }
  };
  bool exists(const char* path) { return files.count(path); }
  bool remove(const char* path) {
    phases.push_back("remove");
    if (!can_remove) return false;
    files.erase(path);
    return true;
  }
  File open(const char* path, uint8_t) {
    phases.push_back("open");
    if (can_open) files[path].clear();
    return File(this, path, can_open);
  }
  bool rename(const char* from, const char* to) {
    phases.push_back("rename");
    ++renames;
    if (!can_rename) return false;
    files[to] = files[from]; files.erase(from);
    return true;
  }
};
static constexpr uint8_t FILE_O_WRITE = 1;
class DataStore {
public:
  FS* _fs;
  explicit DataStore(FS& fs) : _fs(&fs) { }
  bool savePrefs(NodePrefs&);
};
#include "storage-production.inc"

int main() {
  NodePrefs prefs;
  FS baseline;
  DataStore good(baseline);
  baseline.files["/prefs.json"] = "old preferences";
  assert(good.savePrefs(prefs));
  const int writes = baseline.writes;
  assert(writes > 10 && baseline.renames == 1 && !baseline.exists("/prefs.tmp"));
  assert(baseline.phases == std::vector<std::string>({"open", "flush", "close", "rename"}));
  FS::File input(&baseline, "/prefs.json", true);
  NodePrefs restored;
  assert(restored.loadSerial(input));
  assert(strcmp(restored.name, "SuperBase") == 0 && restored.interval == 19 && restored.mode() == superbase::DirectOnly);

  // A one-shot short write can be followed by successful closing braces.
  // Check every byte/buffer write, including field names and nested values.
  int previously_undetected = 0;
  for (int failed = 1; failed <= writes; ++failed) {
    FS fs;
    fs.fail_write = failed;
    FS::File raw(&fs, "/raw", true);
    if (prefs.saveSerial(raw)) ++previously_undetected;
    fs = FS{};
    fs.files["/prefs.json"] = "old preferences";
    fs.fail_write = failed;
    DataStore store(fs);
    assert(!store.savePrefs(prefs));
    assert(fs.files["/prefs.json"] == "old preferences" && fs.renames == 0);
    assert(fs.phases == std::vector<std::string>({"open", "flush", "close"}));
    fs.fail_write = -1;
    assert(store.savePrefs(prefs));
    assert(fs.renames == 1 && !fs.exists("/prefs.tmp"));
    assert(fs.files["/prefs.json"] == baseline.files["/prefs.json"]);
  }
  assert(previously_undetected > 0);

  for (int failure = 0; failure < 3; ++failure) {
    FS fs;
    fs.files["/prefs.json"] = "old preferences";
    if (failure == 0) fs.can_open = false;
    if (failure == 1) { fs.files["/prefs.tmp"] = "stale partial file"; fs.can_remove = false; }
    if (failure == 2) fs.can_rename = false;
    DataStore store(fs);
    assert(!store.savePrefs(prefs));
    assert(fs.files["/prefs.json"] == "old preferences");
  }
  std::cout << "Preference atomic replacement PASS: " << writes << " short-write positions, "
            << previously_undetected << " formerly undetected; stale/open/rename failures and real JSON reload PASS\n";
}
