#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "VehicleData.h"

namespace ObdParser {

enum class ParseStatus : uint8_t {
    OK = 0,
    NO_DATA,
    QUESTION_MARK,
    UNABLE_TO_CONNECT,
    MALFORMED
};

struct RpmParseResult {
    ParseStatus status = ParseStatus::MALFORMED;
    float rpm = 0.0f;
    uint16_t rpm_rounded = 0;

    bool ok() const { return status == ParseStatus::OK; }
};

struct TempParseResult {
    ParseStatus status = ParseStatus::MALFORMED;
    int16_t temp_c = 0;

    bool ok() const { return status == ParseStatus::OK; }
};

struct UintParseResult {
    ParseStatus status = ParseStatus::MALFORMED;
    uint16_t value = 0;

    bool ok() const { return status == ParseStatus::OK; }
};

struct VoltageParseResult {
    ParseStatus status = ParseStatus::MALFORMED;
    float voltage_v = 0.0f;

    bool ok() const { return status == ParseStatus::OK; }
};

struct AtCommandStep {
    const char* command;
    uint32_t post_delay_ms;
    bool tolerate_question_mark;
};

RpmParseResult parseRpmResponse(std::string_view raw);
TempParseResult parseCoolantResponse(std::string_view raw);
UintParseResult parseSpeedResponse(std::string_view raw);
UintParseResult parseMapResponse(std::string_view raw);
TempParseResult parseIatResponse(std::string_view raw);
VoltageParseResult parseBatteryVoltageResponse(std::string_view raw);

const std::array<AtCommandStep, 5>& atInitSequence();
bool isAtInitResponseAccepted(const AtCommandStep& step, std::string_view raw);

float emaAlphaForMode(OperatingMode mode);
float interpolateRpmEma(float current_rpm, uint16_t target_rpm, float alpha);

}  // namespace ObdParser
