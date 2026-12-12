#include "BtObdManager.h"

#include "Config.h"
#include "ObdParser.h"
#include "SpeedDensity.h"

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
    normalScheduler_.reset();
    racingScheduler_.reset(millis());
    store_.update([](VehicleData& d) { d.obd_connected = true; });
    return true;
}

void BtObdManager::applyTelemetryQuery(const ScheduledQuery& query, const std::string& resp) {
    const uint32_t nowMs = millis();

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
                store_.update([&parsed, nowMs, &recomputeFuel](VehicleData& d) {
                    d.obd_connected = true;
                    d.rpm_raw = parsed.rpm_rounded;
                    d.rpm_timestamp_ms = nowMs;
                    recomputeFuel(d);
                });
            } else if (parsed.status == ObdParser::ParseStatus::UNABLE_TO_CONNECT ||
                       parsed.status == ObdParser::ParseStatus::NO_DATA) {
                store_.update([&recomputeFuel](VehicleData& d) {
                    d.rpm_raw = 0;
                    recomputeFuel(d);
                });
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

void BtObdManager::pollNormalCycle() {
    const ScheduledQuery query = normalScheduler_.nextQuery();
    const std::string resp = sendCommand(query.command, Config::ELM_RESPONSE_TIMEOUT_MS);
    applyTelemetryQuery(query, resp);
}

void BtObdManager::pollRacingCycle() {
    const ScheduledQuery query = racingScheduler_.nextQuery(millis());
    const std::string resp = sendCommand(query.command, Config::ELM_RESPONSE_TIMEOUT_MS);
    if (query.kind == ObdQueryKind::RPM) {
        const ObdParser::RpmParseResult parsed = ObdParser::parseRpmResponse(resp);
        racingScheduler_.recordRpmSample(parsed.rpm_rounded, parsed.ok(), millis());
    }
    applyTelemetryQuery(query, resp);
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
}

#else

void BtObdManager::begin() {
    initialized_ = true;
}

void BtObdManager::tick() {}

#endif  // ARDUINO
