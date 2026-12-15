#include "BtObdManager.h"

#include "Config.h"
#include "ObdParser.h"
#include "SpeedDensity.h"

BtObdManager::BtObdManager(VehicleDataStore& store) : store_(store) {}

#ifdef ARDUINO

#include <Arduino.h>
#include <cstring>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

void BtObdManager::begin() {
    if (initialized_) {
        return;
    }
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 4)
    // In arduino-esp32 4.x, disableSSP() and setPin() MUST be called before begin()
    // so begin() registers the fixed legacy PIN with Bluedroid via esp_bt_gap_set_pin().
    serialBt_.disableSSP();
    serialBt_.setPin(Config::ELM327_PIN);
    const bool btOk = static_cast<bool>(serialBt_.begin("VW-Up-OBD", true));
    if (Config::ENABLE_SERIAL_DEBUG) {
        serialBt_.onAuthComplete([](bool success) {
            Serial.printf("[BT] Auth complete -> %s\n", success ? "OK" : "FAILED");
        });
    }
#elif defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR == 3)
    const bool btOk = static_cast<bool>(serialBt_.begin("VW-Up-OBD", true));
    serialBt_.setPin(Config::ELM327_PIN, static_cast<uint8_t>(std::strlen(Config::ELM327_PIN)));
#else
    const bool btOk = static_cast<bool>(serialBt_.begin("VW-Up-OBD", true));
    serialBt_.setPin(Config::ELM327_PIN);
#endif
    if (Config::ENABLE_SERIAL_DEBUG) {
        Serial.printf("[BT] begin(VW-Up-OBD, master, pin=%s) -> %s\n",
                      Config::ELM327_PIN,
                      btOk ? "OK" : "FAIL");
    }
    initialized_ = true;
    elmReady_ = false;
    lastReconnectAttemptMs_ = 0;
    lastTelemetryLogMs_ = 0;
    wasConnected_ = false;
    markDisconnected();
}

void BtObdManager::markDisconnected() {
    if (Config::ENABLE_SERIAL_DEBUG && wasConnected_) {
        Serial.println("[BT] Disconnected from ELM327");
    }
    wasConnected_ = false;
    elmReady_ = false;
    consecutiveRpmMisses_ = 0;
    normalScheduler_.reset();
    racingScheduler_.reset(millis());
    store_.update([](VehicleData& d) {
        d.obd_connected = false;
        d.rpm_raw = 0;
        d.speed_kmh = 0;
        d.fuel_kml = 0.0f;
        d.fuel_lh = 0.0f;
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
        const bool accepted = ObdParser::isAtInitResponseAccepted(step, resp);
        if (Config::ENABLE_SERIAL_DEBUG) {
            std::string cleanCmd(step.command);
            while (!cleanCmd.empty() && (cleanCmd.back() == '\r' || cleanCmd.back() == '\n')) {
                cleanCmd.pop_back();
            }
            std::string cleanResp;
            cleanResp.reserve(resp.size());
            for (char c : resp) {
                cleanResp.push_back((c == '\r' || c == '\n') ? ' ' : c);
            }
            Serial.printf("[OBD] AT %s -> \"%s\" (%s)\n",
                          cleanCmd.c_str(),
                          cleanResp.c_str(),
                          accepted ? "OK" : "FAIL");
        }
        if (!accepted) {
            return false;
        }
    }
    return true;
}

bool BtObdManager::connectAndInit() {
    bool connected = false;
    if (Config::ELM327_USE_MAC_ADDRESS) {
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.printf("[BT] Connecting to MAC %s...\n", Config::ELM327_MAC_ADDRESS_STR);
        }
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 4)
        const BTAddress addr(Config::ELM327_MAC_ADDRESS_STR);
        const BTStatus st = serialBt_.connect(addr);
        connected = static_cast<bool>(st);
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.printf("[BT] connect(MAC) -> %s\n", st.toString());
        }
#else
        uint8_t mac[6];
        std::memcpy(mac, Config::ELM327_MAC_ADDRESS, sizeof(mac));
        connected = serialBt_.connect(mac);
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.printf("[BT] connect(MAC) -> %s\n", connected ? "OK" : "FAIL");
        }
#endif
    } else {
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.printf("[BT] Connecting to name \"%s\"...\n", Config::ELM327_DEVICE_NAME);
        }
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 4)
        const BTStatus st = serialBt_.connect(String(Config::ELM327_DEVICE_NAME));
        connected = static_cast<bool>(st);
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.printf("[BT] connect(name) -> %s\n", st.toString());
        }
#else
        connected = static_cast<bool>(serialBt_.connect(String(Config::ELM327_DEVICE_NAME)));
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.printf("[BT] connect(name) -> %s\n", connected ? "OK" : "FAIL");
        }
#endif
    }
    if (!connected) {
        return false;
    }
    if (!runAtInitSequence()) {
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.println("[OBD] AT init failed; disconnecting");
        }
        serialBt_.disconnect();
        return false;
    }
    wasConnected_ = true;
    elmReady_ = true;
    consecutiveRpmMisses_ = 0;
    normalScheduler_.reset();
    racingScheduler_.reset(millis());
    store_.update([](VehicleData& d) { d.obd_connected = true; });
    if (Config::ENABLE_SERIAL_DEBUG) {
        Serial.println("[OBD] ELM327 ready! Telemetry started.");
    }
    return true;
}

#endif  // ARDUINO

void BtObdManager::applyTelemetryQuery(const ScheduledQuery& query, const std::string& resp, uint32_t nowMs) {

    auto recomputeFuel = [](VehicleData& d) {
        const SpeedDensity::FuelResult fuel =
            SpeedDensity::compute(d.rpm_raw, d.map_kpa, d.iat_temp_c, d.speed_kmh);
        d.fuel_lh = fuel.fuel_lh;
        d.fuel_kml = fuel.fuel_kml;
    };

    switch (query.kind) {
        case ObdQueryKind::RPM: {
            const ObdParser::RpmParseResult parsed = ObdParser::parseRpmResponse(resp);
            if (parsed.ok()) {
                consecutiveRpmMisses_ = 0;
                store_.update([&parsed, nowMs, &recomputeFuel](VehicleData& d) {
                    d.obd_connected = true;
                    d.rpm_raw = parsed.rpm_rounded;
                    d.rpm_timestamp_ms = nowMs;
                    recomputeFuel(d);
                });
            } else if (parsed.status == ObdParser::ParseStatus::UNABLE_TO_CONNECT ||
                       parsed.status == ObdParser::ParseStatus::NO_DATA) {
                if (consecutiveRpmMisses_ < 255) {
                    ++consecutiveRpmMisses_;
                }
                if (consecutiveRpmMisses_ >= Config::OBD_RPM_MISS_ZERO_THRESHOLD) {
                    store_.update([&recomputeFuel](VehicleData& d) {
                        d.rpm_raw = 0;
                        recomputeFuel(d);
                    });
                }
            }
            break;
        }
        case ObdQueryKind::COOLANT: {
            const ObdParser::TempParseResult parsed = ObdParser::parseCoolantResponse(resp);
            if (parsed.ok()) {
                store_.update([&parsed](VehicleData& d) {
                    d.coolant_temp_c = parsed.temp_c;
                    d.alert_flags = RacingScheduler::evaluateOverheat(d.coolant_temp_c, d.alert_flags);
                });
            }
            break;
        }
        case ObdQueryKind::SPEED: {
            const ObdParser::UintParseResult parsed = ObdParser::parseSpeedResponse(resp);
            if (parsed.ok()) {
                store_.update([&parsed, &recomputeFuel](VehicleData& d) {
                    d.speed_kmh = parsed.value;
                    recomputeFuel(d);
                });
            }
            break;
        }
        case ObdQueryKind::BATTERY: {
            const ObdParser::VoltageParseResult parsed = ObdParser::parseBatteryVoltageResponse(resp);
            if (parsed.ok()) {
                store_.update([&parsed](VehicleData& d) { d.battery_v = parsed.voltage_v; });
            }
            break;
        }
        case ObdQueryKind::MAP: {
            const ObdParser::UintParseResult parsed = ObdParser::parseMapResponse(resp);
            if (parsed.ok()) {
                store_.update([&parsed, &recomputeFuel](VehicleData& d) {
                    d.map_kpa = parsed.value;
                    recomputeFuel(d);
                });
            }
            break;
        }
        case ObdQueryKind::IAT: {
            const ObdParser::TempParseResult parsed = ObdParser::parseIatResponse(resp);
            if (parsed.ok()) {
                store_.update([&parsed, &recomputeFuel](VehicleData& d) {
                    d.iat_temp_c = parsed.temp_c;
                    recomputeFuel(d);
                });
            }
            break;
        }
    }
}

#ifdef ARDUINO

void BtObdManager::pollNormalCycle() {
    const ScheduledQuery query = normalScheduler_.nextQuery();
    const std::string resp = sendCommand(query.command, Config::ELM_RESPONSE_TIMEOUT_MS);
    applyTelemetryQuery(query, resp, millis());
}

void BtObdManager::pollRacingCycle() {
    const ScheduledQuery query = racingScheduler_.nextQuery(millis());
    const std::string resp = sendCommand(query.command, Config::ELM_RESPONSE_TIMEOUT_MS);
    if (query.kind == ObdQueryKind::RPM) {
        const ObdParser::RpmParseResult parsed = ObdParser::parseRpmResponse(resp);
        racingScheduler_.recordRpmSample(parsed.rpm_rounded, parsed.ok(), millis());
    }
    applyTelemetryQuery(query, resp, millis());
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

    const OperatingMode mode = store_.snapshot().current_mode;
    if (mode != lastPolledMode_) {
        lastPolledMode_ = mode;
        if (mode == OperatingMode::MODE_RACING) {
            racingScheduler_.reset(millis());
        } else {
            normalScheduler_.reset();
        }
    }

    if (mode == OperatingMode::MODE_NORMAL) {
        pollNormalCycle();
    } else {
        pollRacingCycle();
    }

    if (Config::ENABLE_SERIAL_DEBUG) {
        const uint32_t nowMs = millis();
        if (lastTelemetryLogMs_ == 0 ||
            (nowMs - lastTelemetryLogMs_) >= Config::SERIAL_TELEMETRY_INTERVAL_MS) {
            lastTelemetryLogMs_ = nowMs;
            const VehicleData snap = store_.snapshot();
            Serial.printf("[OBD] mode=%s rpm=%u temp=%dC spd=%ukm/h bat=%.1fV map=%ukPa iat=%dC lh=%.2f kml=%.1f\n",
                          snap.current_mode == OperatingMode::MODE_RACING ? "RACING" : "NORMAL",
                          static_cast<unsigned>(snap.rpm_raw),
                          static_cast<int>(snap.coolant_temp_c),
                          static_cast<unsigned>(snap.speed_kmh),
                          static_cast<double>(snap.battery_v),
                          static_cast<unsigned>(snap.map_kpa),
                          static_cast<int>(snap.iat_temp_c),
                          static_cast<double>(snap.fuel_lh),
                          static_cast<double>(snap.fuel_kml));
        }
    }
}

#endif  // ARDUINO

#ifndef ARDUINO

void BtObdManager::begin() {
    initialized_ = true;
}

void BtObdManager::tick() {}

#endif  // !ARDUINO
