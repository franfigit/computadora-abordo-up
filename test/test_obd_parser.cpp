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
    return 0;
}
