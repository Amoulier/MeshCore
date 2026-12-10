#pragma once

#include <bluefruit.h>
#include <atomic>

// The BLE task waits for the application loop to finish its storage operations.
enum class SuperbaseDfuState : uint8_t { Running, Requested, Ready, Rejected };
static_assert(ATOMIC_CHAR_LOCK_FREE == 2, "SuperBase DFU requires lock-free byte atomics");
extern std::atomic<SuperbaseDfuState> superbase_dfu_state;
extern uint16_t superbase_dfu_control_handle;
extern uint16_t superbase_gatt_last_handle;
extern uint32_t superbase_service_changed_status;
void superbaseDfuCacheGattRange();

// Shut down the application's USB controller before the bootloader takes over.
bool superbaseDfuPrepareUsb();
bool superbaseDfuPeerCrcFirst();

class SuperbaseDFU : public BLEDfu {
  static BLECharacteristic::write_authorize_cb_t _original;
  static void authorize(uint16_t handle, BLECharacteristic* characteristic, ble_gatts_evt_write_t* request);
public:
  err_t begin() override;
};
