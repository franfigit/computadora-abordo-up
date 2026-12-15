#pragma once

#include <cstdint>
#include <string>

#include "NormalScheduler.h"
#include "RacingScheduler.h"
#include "VehicleData.h"

#ifdef ARDUINO
#include <BluetoothSerial.h>
#endif

/**
 * Manages the ELM327 v2.1 Bluetooth Classic SPP Master connection on Core 0,
 * clone-tolerant AT initialization, Mode 01 010C1 RPM polling, and
 * non-blocking 2500 ms auto-reconnect on SPP disconnect.
 */
class BtObdManager {
public:
    explicit BtObdManager(VehicleDataStore& store);

    void begin();
    void tick();
    void applyTelemetryQuery(const ScheduledQuery& query, const std::string& resp, uint32_t nowMs);

private:
#ifdef ARDUINO
    bool connectAndInit();
    bool runAtInitSequence();
    std::string sendCommand(const char* cmd, uint32_t timeoutMs, uint32_t postDelayMs = 0);
    void pollNormalCycle();
    void pollRacingCycle();
    void markDisconnected();

    BluetoothSerial serialBt_{};
#endif
    VehicleDataStore& store_;
    NormalScheduler normalScheduler_{};
    RacingScheduler racingScheduler_{};
    OperatingMode lastPolledMode_ = OperatingMode::MODE_NORMAL;
    bool initialized_ = false;
    bool elmReady_ = false;
    uint32_t lastReconnectAttemptMs_ = 0;
    uint32_t lastTelemetryLogMs_ = 0;
    uint8_t consecutiveRpmMisses_ = 0;
    bool wasConnected_ = false;
};
