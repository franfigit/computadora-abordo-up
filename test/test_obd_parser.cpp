#include <cassert>
#include <cmath>
#include <iostream>

#include "ObdParser.h"

namespace {

void test_parse_rpm_compact_and_spaced_frames() {
    // 0x1A = 26, 0xF8 = 248 -> ((26 * 256) + 248) / 4 = 6904 / 4 = 1726.0 RPM
    const ObdParser::RpmParseResult compact = ObdParser::parseRpmResponse("410C1AF8\r\n>");
    assert(compact.ok());
    assert(compact.status == ObdParser::ParseStatus::OK);
    assert(std::fabs(compact.rpm - 1726.0f) < 0.01f);
    assert(compact.rpm_rounded == 1726);

    // Space-tolerant: ELM327 v2.1 clone ignores ATS0 and sends spaces & lowercase
    const ObdParser::RpmParseResult spaced = ObdParser::parseRpmResponse(" 41 0c 0b b8 \r\n>");
    // 0x0B = 11, 0xB8 = 184 -> ((11 * 256) + 184) / 4 = 3000 / 4 = 750.0 RPM
    assert(spaced.ok());
    assert(std::fabs(spaced.rpm - 750.0f) < 0.01f);
    assert(spaced.rpm_rounded == 750);
}

void test_parse_rpm_errors_and_malformed_frames() {
    const ObdParser::RpmParseResult no_data = ObdParser::parseRpmResponse("NO DATA\r\n>");
    assert(!no_data.ok());
    assert(no_data.status == ObdParser::ParseStatus::NO_DATA);

    const ObdParser::RpmParseResult q_mark = ObdParser::parseRpmResponse("?\r>");
    assert(!q_mark.ok());
    assert(q_mark.status == ObdParser::ParseStatus::QUESTION_MARK);

    const ObdParser::RpmParseResult unable = ObdParser::parseRpmResponse("UNABLE TO CONNECT\r\n>");
    assert(!unable.ok());
    assert(unable.status == ObdParser::ParseStatus::UNABLE_TO_CONNECT);

    assert(ObdParser::parseRpmResponse("").status == ObdParser::ParseStatus::MALFORMED);
    assert(ObdParser::parseRpmResponse(">").status == ObdParser::ParseStatus::MALFORMED);
    assert(ObdParser::parseRpmResponse("410C1A").status == ObdParser::ParseStatus::MALFORMED);
    assert(ObdParser::parseRpmResponse("410C1G00").status == ObdParser::ParseStatus::MALFORMED);
    assert(ObdParser::parseRpmResponse("410D50").status == ObdParser::ParseStatus::MALFORMED);

    // Tolerates echo/SEARCHING prefix before valid 410C frame
    const ObdParser::RpmParseResult searching =
        ObdParser::parseRpmResponse("SEARCHING...\r\n41 0C 59 D8\r\n>");
    // 0x59 = 89, 0xD8 = 216 -> ((89 * 256) + 216) / 4 = 23000 / 4 = 5750.0 RPM
    assert(searching.ok());
    assert(searching.rpm_rounded == 5750);
}

void test_at_init_sequence_and_clone_tolerance() {
    const auto& seq = ObdParser::atInitSequence();
    assert(seq.size() == 5);
    assert(std::string_view(seq[0].command) == "ATZ\r");
    assert(seq[0].post_delay_ms == 500);
    assert(std::string_view(seq[1].command) == "ATE0\r");
    assert(std::string_view(seq[2].command) == "ATL0\r");
    assert(std::string_view(seq[3].command) == "ATS0\r");
    assert(std::string_view(seq[4].command) == "ATSP6\r");

    // ATZ accepts ELM327 banner or OK
    assert(ObdParser::isAtInitResponseAccepted(seq[0], "\r\nELM327 v2.1\r\n>"));
    assert(!ObdParser::isAtInitResponseAccepted(seq[0], ""));

    // ATE0 / ATL0 / ATS0 tolerate '?' on cheap v2.1 clones as well as OK
    assert(ObdParser::isAtInitResponseAccepted(seq[1], "OK\r>"));
    assert(ObdParser::isAtInitResponseAccepted(seq[2], "?\r>"));
    assert(ObdParser::isAtInitResponseAccepted(seq[3], "ATS0\r?\r>"));
    assert(!ObdParser::isAtInitResponseAccepted(seq[3], "ERROR\r>"));

    // ATSP6 requires OK (does not tolerate '?')
    assert(ObdParser::isAtInitResponseAccepted(seq[4], "OK\r>"));
    assert(!ObdParser::isAtInitResponseAccepted(seq[4], "?\r>"));
    assert(!ObdParser::isAtInitResponseAccepted(seq[4], "UNABLE TO CONNECT\r>"));
}

void test_rpm_ema_interpolation() {
    const float alpha_normal = ObdParser::emaAlphaForMode(OperatingMode::MODE_NORMAL);
    const float alpha_racing = ObdParser::emaAlphaForMode(OperatingMode::MODE_RACING);
    assert(std::fabs(alpha_normal - 0.30f) < 0.001f);
    assert(std::fabs(alpha_racing - 0.50f) < 0.001f);

    // Step from 1000 RPM toward 2000 RPM with alpha = 0.30 -> 1000 + 0.30 * 1000 = 1300.0
    const float step1 = ObdParser::interpolateRpmEma(1000.0f, 2000, alpha_normal);
    assert(std::fabs(step1 - 1300.0f) < 0.01f);

    // Step 2: 1300 + 0.30 * (2000 - 1300) = 1300 + 210 = 1510.0
    const float step2 = ObdParser::interpolateRpmEma(step1, 2000, alpha_normal);
    assert(std::fabs(step2 - 1510.0f) < 0.01f);

    // Deceleration: 3000 toward 1000 with alpha = 0.30 -> 3000 + 0.30 * (-2000) = 2400.0
    const float decel = ObdParser::interpolateRpmEma(3000.0f, 1000, alpha_normal);
    assert(std::fabs(decel - 2400.0f) < 0.01f);
}

void test_parse_coolant_response() {
    // 0x81 = 129 -> 129 - 40 = 89 C
    const ObdParser::TempParseResult warm = ObdParser::parseCoolantResponse("410581\r\n>");
    assert(warm.ok());
    assert(warm.temp_c == 89);

    // Space-tolerant: 0x23 = 35 -> 35 - 40 = -5 C
    const ObdParser::TempParseResult cold = ObdParser::parseCoolantResponse(" 41 05 23 \r\n>");
    assert(cold.ok());
    assert(cold.temp_c == -5);

    assert(ObdParser::parseCoolantResponse("NO DATA\r>").status == ObdParser::ParseStatus::NO_DATA);
    assert(ObdParser::parseCoolantResponse("4105").status == ObdParser::ParseStatus::MALFORMED);
}

void test_parse_speed_map_iat_and_atrv() {
    // Speed 010D: 0x4E = 78 km/h
    const ObdParser::UintParseResult speed = ObdParser::parseSpeedResponse("41 0D 4E\r>");
    assert(speed.ok());
    assert(speed.value == 78);
    assert(ObdParser::parseSpeedResponse("410D00\r>").value == 0);
    assert(ObdParser::parseSpeedResponse("410DZZ\r>").status == ObdParser::ParseStatus::MALFORMED);

    // MAP 010B: 0x2D = 45 kPa
    const ObdParser::UintParseResult map = ObdParser::parseMapResponse("410B2D\r\n>");
    assert(map.ok());
    assert(map.value == 45);
    assert(ObdParser::parseMapResponse("?\r>").status == ObdParser::ParseStatus::QUESTION_MARK);

    // IAT 010F: 0x44 = 68 -> 68 - 40 = 28 C
    const ObdParser::TempParseResult iat = ObdParser::parseIatResponse("SEARCHING...\r\n41 0F 44\r>");
    assert(iat.ok());
    assert(iat.temp_c == 28);

    // ATRV battery voltage: 14.1V, 12.6 V, echo prefix ATRV\r13.8V\r>
    const ObdParser::VoltageParseResult v1 = ObdParser::parseBatteryVoltageResponse("14.1V\r\n>");
    assert(v1.ok());
    assert(std::fabs(v1.voltage_v - 14.1f) < 0.01f);

    const ObdParser::VoltageParseResult v2 = ObdParser::parseBatteryVoltageResponse("ATRV\r12.6 V\r>");
    assert(v2.ok());
    assert(std::fabs(v2.voltage_v - 12.6f) < 0.01f);

    const ObdParser::VoltageParseResult v3 = ObdParser::parseBatteryVoltageResponse("13.8\r>");
    assert(v3.ok());
    assert(std::fabs(v3.voltage_v - 13.8f) < 0.01f);

    assert(ObdParser::parseBatteryVoltageResponse("NO DATA\r>").status == ObdParser::ParseStatus::NO_DATA);
    assert(ObdParser::parseBatteryVoltageResponse("?\r>").status == ObdParser::ParseStatus::QUESTION_MARK);
    assert(ObdParser::parseBatteryVoltageResponse("ABC\r>").status == ObdParser::ParseStatus::MALFORMED);
}

}  // namespace

int main() {
    test_parse_rpm_compact_and_spaced_frames();
    std::cout << "test_parse_rpm_compact_and_spaced_frames: PASS\n";
    test_parse_rpm_errors_and_malformed_frames();
    std::cout << "test_parse_rpm_errors_and_malformed_frames: PASS\n";
    test_at_init_sequence_and_clone_tolerance();
    std::cout << "test_at_init_sequence_and_clone_tolerance: PASS\n";
    test_rpm_ema_interpolation();
    std::cout << "test_rpm_ema_interpolation: PASS\n";
    test_parse_coolant_response();
    std::cout << "test_parse_coolant_response: PASS\n";
    test_parse_speed_map_iat_and_atrv();
    std::cout << "test_parse_speed_map_iat_and_atrv: PASS\n";
    return 0;
}
