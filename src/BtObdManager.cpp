#include "BtObdManager.h"

#include "Config.h"
#include "ObdParser.h"

BtObdManager::BtObdManager(VehicleDataStore& store) : store_(store) {}

#ifdef ARDUINO

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

void BtObdManager::begin() {
    if (initialized_) {
        return;
    }
    serialBt_.begin("VW-Up-OBD", true);
    serialBt_.setPin(Config::ELM327_PIN);
    initialized_ = true;
    elmReady_ = false;
    lastReconnectAttemptMs_ = 0;
    markDisconnected();
}

void BtObdManager::markDisconnected() {
    elmReady_ = false;
    store_.update([](VehicleData& d) {
        d.obd_connected = false;
        d.rpm_raw = 0;
    });
}

std::string BtObdManager::sendCommand(const char* cmd, uint32_t timeoutMs, uint32_t postDelayMs) {
    while (serialBt_.available() > 0) {
        serialBt_.read();
    }

    serialBt_.print(cmd);

    if (postDelayMs > 0) {
        vTaskDelay(pdMS_TO_TICKS(postDelayMs));
    }

    std::string response;
    response.reserve(64);
    const uint32_t startMs = millis();

    while ((millis() - startMs) < timeoutMs) {
        while (serialBt_.available() > 0) {
            const int c = serialBt_.read();
            if (c < 0) {
                break;
            }
            const char ch = static_cast<char>(c);
            response.push_back(ch);
            if (ch == '>') {
                return response;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }

    return response;
}

bool BtObdManager::runAtInitSequence() {
    for (const ObdParser::AtCommandStep& step : ObdParser::atInitSequence()) {
        const std::string resp =
            sendCommand(step.command, Config::ELM_RESPONSE_TIMEOUT_MS, step.post_delay_ms);
        if (!ObdParser::isAtInitResponseAccepted(step, resp)) {
            return false;
        }
    }
    return true;
}

bool BtObdManager::connectAndInit() {
    if (!serialBt_.connect(Config::ELM327_DEVICE_NAME)) {
        return false;
    }
    if (!runAtInitSequence()) {
        serialBt_.disconnect();
        return false;
    }
    elmReady_ = true;
    store_.update([](VehicleData& d) { d.obd_connected = true; });
    return true;
}

void BtObdManager::pollRpm() {
    const std::string resp = sendCommand("010C1\r", Config::ELM_RESPONSE_TIMEOUT_MS);
    const ObdParser::RpmParseResult parsed = ObdParser::parseRpmResponse(resp);

    if (parsed.ok()) {
        const uint32_t nowMs = millis();
        store_.update([&parsed, nowMs](VehicleData& d) {
            d.obd_connected = true;
            d.rpm_raw = parsed.rpm_rounded;
            d.rpm_timestamp_ms = nowMs;
        });
    } else if (parsed.status == ObdParser::ParseStatus::UNABLE_TO_CONNECT) {
        store_.update([](VehicleData& d) { d.rpm_raw = 0; });
    }
}

void BtObdManager::tick() {
    if (!initialized_) {
        begin();
    }

    if (!serialBt_.connected() || !elmReady_) {
        markDisconnected();
        const uint32_t nowMs = millis();
        if (lastReconnectAttemptMs_ == 0 ||
            (nowMs - lastReconnectAttemptMs_) >= Config::BT_RECONNECT_INTERVAL_MS) {
            lastReconnectAttemptMs_ = nowMs;
            connectAndInit();
        }
        vTaskDelay(pdMS_TO_TICKS(50));
        return;
    }

    pollRpm();
}

#else

void BtObdManager::begin() {
    initialized_ = true;
}

void BtObdManager::tick() {}

#endif  // ARDUINO
