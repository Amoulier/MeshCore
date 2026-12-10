#include <cassert>
#include <cstdint>
#include <functional>
#include <iostream>
#include <atomic>

enum class SuperbaseDfuState : uint8_t { Running, Requested, Ready, Rejected };
static std::function<void()> before_state_commit;
// Inject a competing BLE-task store at the atomic operation's boundary while
// retaining the real std::atomic compare/exchange semantics.
class DfuState {
  std::atomic<SuperbaseDfuState> _state{SuperbaseDfuState::Running};
public:
  operator SuperbaseDfuState() const { return _state.load(); }
  void operator=(SuperbaseDfuState state) { _state.store(state); }
  bool compare_exchange_strong(SuperbaseDfuState& expected, SuperbaseDfuState desired) {
    if (before_state_commit) {
      auto callback = before_state_commit;
      before_state_commit = nullptr;
      callback();
    }
    return _state.compare_exchange_strong(expected, desired);
  }
} superbase_dfu_state;
static uint32_t now;
uint32_t millis() { return now; }
static int flushed, dfu_ticks;
void flash_nrf5x_flush() { ++flushed; }
struct SuperbaseBondedDFU { static void loop() { ++dfu_ticks; } };
struct Worker {
  int calls = 0;
  std::function<void()> action;
  void loop() { ++calls; if (action) action(); }
};
struct Mesh : Worker {
  bool saved = true;
  int prepares = 0;
  std::function<void()> during_save;
  bool prepareForShutdown() { ++prepares; if (during_save) during_save(); return saved; }
  bool hasPendingWork() { return false; }
} the_mesh;
Worker interface_manager, sensors, ui_task, external_watchdog;
struct Clock { int calls = 0; void tick() { ++calls; } } rtc_clock;
struct Board : Worker {
  int slept = 0;
  int getBattMilliVolts() { return 3800; }
  void sleep(int) { ++slept; }
} board;
struct Bluetooth {
  int samples = 0;
  void updateBattery(int value) { assert(value == 3800); ++samples; }
} bluetooth_interface;
#include "main-loop-production.inc"

static void reset() {
  the_mesh = Mesh{};
  interface_manager = sensors = ui_task = external_watchdog = Worker{};
  rtc_clock = Clock{};
  board = Board{};
  flushed = dfu_ticks = 0;
  before_state_commit = nullptr;
  superbase_dfu_state = SuperbaseDfuState::Running;
}
static void stopped() {
  assert(ui_task.calls == 0 && rtc_clock.calls == 0 && board.calls == 0);
  assert(board.slept == 0 && external_watchdog.calls == 0);
}
int main() {
  reset();
  loop();
  assert(the_mesh.calls == 1 && interface_manager.calls == 1 && sensors.calls == 1);
  assert(ui_task.calls == 1 && rtc_clock.calls == 1 && board.calls == 1 && board.slept == 1);
  int samples = bluetooth_interface.samples;
  now = 7999;
  loop();
  assert(bluetooth_interface.samples == samples);
  now = 8000;
  loop();
  assert(bluetooth_interface.samples == samples + 1);

  for (bool saved : {false, true}) {
    reset();
    the_mesh.saved = saved;
    superbase_dfu_state = SuperbaseDfuState::Requested;
    loop();
    assert(the_mesh.prepares == 1 && flushed == int(saved) && dfu_ticks == 1);
    assert(superbase_dfu_state == (saved ? SuperbaseDfuState::Ready : SuperbaseDfuState::Rejected));
    assert(the_mesh.calls == 0 && interface_manager.calls == 0 && sensors.calls == 0);
    stopped();
    loop();
    assert(the_mesh.prepares == 1 && flushed == int(saved) && dfu_ticks == 2);
    stopped();
  }
  reset();
  the_mesh.action = [] { superbase_dfu_state = SuperbaseDfuState::Requested; };
  loop();
  assert(the_mesh.calls == 1 && interface_manager.calls == 0 && sensors.calls == 0);
  assert(the_mesh.prepares == 1 && superbase_dfu_state == SuperbaseDfuState::Ready);
  stopped();

  reset();
  interface_manager.action = [] { superbase_dfu_state = SuperbaseDfuState::Requested; };
  loop();
  assert(the_mesh.calls == 1 && interface_manager.calls == 1 && sensors.calls == 0);
  assert(the_mesh.prepares == 1 && flushed == 1);
  stopped();

  reset();
  sensors.action = [] { superbase_dfu_state = SuperbaseDfuState::Requested; };
  loop();
  assert(the_mesh.calls == 1 && interface_manager.calls == 1 && sensors.calls == 1);
  assert(the_mesh.prepares == 1 && flushed == 1);
  stopped();

  reset();
  ui_task.action = [] { superbase_dfu_state = SuperbaseDfuState::Requested; loopDuringDisplayRefresh(); };
  loop();
  assert(ui_task.calls == 1 && the_mesh.calls == 1 && interface_manager.calls == 1 && sensors.calls == 1);
  assert(the_mesh.prepares == 1 && flushed == 1 && dfu_ticks == 2);
  assert(rtc_clock.calls == 0 && board.calls == 0 && board.slept == 0);

  reset();
  the_mesh.action = [] { loopDuringDisplayRefresh(); };
  loop();
  assert(the_mesh.calls == 1 && interface_manager.calls == 1 && sensors.calls == 1);
  assert(ui_task.calls == 1);
  reset();
  the_mesh.action = [] { loopDuringDisplayRefresh(); };
  loopDuringDisplayRefresh();
  assert(the_mesh.calls == 1 && interface_manager.calls == 1 && sensors.calls == 1);
  assert(ui_task.calls == 0);

  reset();
  superbase_dfu_state = SuperbaseDfuState::Requested;
  the_mesh.during_save = [] { superbase_dfu_state = SuperbaseDfuState::Running; };
  loop();
  assert(superbase_dfu_state == SuperbaseDfuState::Running && the_mesh.prepares == 1);
  assert(the_mesh.calls == 0);
  loop();
  assert(the_mesh.calls == 1 && ui_task.calls == 1);

  for (bool saved : {false, true}) {
    reset();
    the_mesh.saved = saved;
    superbase_dfu_state = SuperbaseDfuState::Requested;
    before_state_commit = [] { superbase_dfu_state = SuperbaseDfuState::Running; };
    loop();
    assert(superbase_dfu_state == SuperbaseDfuState::Running && the_mesh.prepares == 1);
    assert(the_mesh.calls == 0 && flushed == int(saved));
    loop();
    assert(the_mesh.calls == 1 && ui_task.calls == 1);
  }
  std::cout << "Companion DFU loop handoff, failure, timeout and display-busy guards PASS\n";
}
