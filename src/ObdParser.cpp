#include "ObdParser.h"

#include <cctype>
#include <cmath>
#include <string>

#include "Config.h"

namespace ObdParser {

namespace {

std::string normalizeFrame(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (char ch : raw) {
        if (ch == ' ' || ch == '\r' || ch == '\n' || ch == '\t' || ch == '>') {
            continue;
        }
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
    }
    return out;
}

int hexNibble(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'A' && ch <= 'F') {
        return 10 + (ch - 'A');
    }
    return -1;
}

bool parseHexByte(char hi, char lo, uint8_t& out) {
    const int h = hexNibble(hi);
    const int l = hexNibble(lo);
    if (h < 0 || l < 0) {
        return false;
    }
    out = static_cast<uint8_t>((h << 4) | l);
    return true;
}

}  // namespace

RpmParseResult parseRpmResponse(std::string_view raw) {
    const std::string norm = normalizeFrame(raw);
    if (norm.empty()) {
        return RpmParseResult{};
    }
    if (norm.find("UNABLETOCONNECT") != std::string::npos) {
        return RpmParseResult{ParseStatus::UNABLE_TO_CONNECT, 0.0f, 0};
    }
    if (norm.find("NODATA") != std::string::npos) {
        return RpmParseResult{ParseStatus::NO_DATA, 0.0f, 0};
    }
    if (norm.find('?') != std::string::npos) {
        return RpmParseResult{ParseStatus::QUESTION_MARK, 0.0f, 0};
    }

    const size_t pos = norm.find("410C");
    if (pos == std::string::npos || pos + 8 > norm.size()) {
        return RpmParseResult{};
    }

    uint8_t a = 0;
    uint8_t b = 0;
    if (!parseHexByte(norm[pos + 4], norm[pos + 5], a) ||
        !parseHexByte(norm[pos + 6], norm[pos + 7], b)) {
        return RpmParseResult{};
    }

    const float rpm = static_cast<float>((static_cast<uint16_t>(a) * 256U) + b) / 4.0f;
    RpmParseResult res;
    res.status = ParseStatus::OK;
    res.rpm = rpm;
    res.rpm_rounded = static_cast<uint16_t>(std::lround(rpm));
    return res;
}

const std::array<AtCommandStep, 5>& atInitSequence() {
    static constexpr std::array<AtCommandStep, 5> kSeq{{
        {"ATZ\r", 500, true},
        {"ATE0\r", 50, true},
        {"ATL0\r", 50, true},
        {"ATS0\r", 50, true},
        {"ATSP6\r", 50, false},
    }};
    return kSeq;
}

bool isAtInitResponseAccepted(const AtCommandStep& step, std::string_view raw) {
    const std::string norm = normalizeFrame(raw);
    if (norm.empty()) {
        return false;
    }
    if (norm.find("UNABLETOCONNECT") != std::string::npos ||
        norm.find("ERROR") != std::string::npos) {
        return false;
    }
    if (norm.find("OK") != std::string::npos || norm.find("ELM") != std::string::npos) {
        return true;
    }
    if (step.tolerate_question_mark && norm.find('?') != std::string::npos) {
        return true;
    }
    return false;
}

float emaAlphaForMode(OperatingMode mode) {
    return (mode == OperatingMode::MODE_RACING)
               ? Config::RPM_EMA_ALPHA_RACING
               : Config::RPM_EMA_ALPHA_NORMAL;
}

float interpolateRpmEma(float current_rpm, uint16_t target_rpm, float alpha) {
    if (alpha <= 0.0f) {
        return current_rpm;
    }
    if (alpha >= 1.0f) {
        return static_cast<float>(target_rpm);
    }
    return current_rpm + alpha * (static_cast<float>(target_rpm) - current_rpm);
}

}  // namespace ObdParser
