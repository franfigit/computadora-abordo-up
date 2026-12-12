#include "DisplayManager.h"

#ifdef ARDUINO

#include <cmath>
#include <cstdio>

#include "ObdParser.h"
#include "SpeedDensity.h"

namespace {
constexpr uint16_t COLOR_BG      = TFT_BLACK;
constexpr uint16_t COLOR_GRID    = 0x39E7;  // Subtle dark gray divider
constexpr uint16_t COLOR_LABEL   = 0xBDF7;  // Light gray label
constexpr uint16_t COLOR_VALUE   = TFT_WHITE;
constexpr uint16_t COLOR_ACCENT  = TFT_CYAN;
constexpr uint16_t COLOR_BAR_OK  = TFT_GREEN;
constexpr uint16_t COLOR_BAR_HI  = TFT_YELLOW;
constexpr uint16_t COLOR_BAR_MAX = TFT_RED;
}  // namespace

bool DisplayManager::begin() {
    tft_.init();
    tft_.setRotation(Config::DISPLAY_ROTATION);
    tft_.fillScreen(COLOR_BG);

    spriteRpmBar_.setColorDepth(16);
    void* rpmPtr = spriteRpmBar_.createSprite(Config::SPRITE_RPM_BAR_W,
                                              Config::SPRITE_RPM_BAR_H);

    spriteNumeric_.setColorDepth(16);
    void* numPtr = spriteNumeric_.createSprite(Config::SPRITE_NUMERIC_W,
                                               Config::SPRITE_NUMERIC_H);

    initialized_ = (rpmPtr != nullptr) && (numPtr != nullptr);
    needsStaticRedraw_ = true;
    return initialized_;
}

void DisplayManager::drawNormalStaticLayout(NormalSubView subView) {
    tft_.fillScreen(COLOR_BG);

    // Row dividers: Top (0..53), Middle (54..111), Bottom (112..169)
    tft_.drawFastHLine(0, 54, Config::DISPLAY_WIDTH, COLOR_GRID);
    tft_.drawFastHLine(0, 112, Config::DISPLAY_WIDTH, COLOR_GRID);
    tft_.drawFastVLine(160, 54, 58, COLOR_GRID);

    tft_.setTextDatum(TL_DATUM);
    tft_.setTextColor(COLOR_LABEL, COLOR_BG);
    tft_.drawString("TEMP AGUA", 8, 58, 2);
    tft_.drawString("BATERIA", 168, 58, 2);

    if (subView == NormalSubView::VIEW_TRIP) {
        tft_.drawFastVLine(160, 112, Config::DISPLAY_HEIGHT - 112, COLOR_GRID);
        tft_.drawString("VELOCIDAD", 8, 116, 2);
        tft_.drawString("CONSUMO", 168, 116, 2);
    } else {
        tft_.drawFastVLine(106, 112, Config::DISPLAY_HEIGHT - 112, COLOR_GRID);
        tft_.drawFastVLine(213, 112, Config::DISPLAY_HEIGHT - 112, COLOR_GRID);
        tft_.drawString("CONSUMO", 8, 116, 2);
        tft_.drawString("MAP", 114, 116, 2);
        tft_.drawString("IAT", 220, 116, 2);
    }

    lastMode_ = OperatingMode::MODE_NORMAL;
    lastSubView_ = subView;
    needsStaticRedraw_ = false;
}

void DisplayManager::renderRpmBarSprite(uint16_t rpm, const char* gearLabel, bool obdConnected) {
    spriteRpmBar_.fillSprite(COLOR_BG);
    spriteRpmBar_.drawRect(0, 0, Config::SPRITE_RPM_BAR_W, Config::SPRITE_RPM_BAR_H, COLOR_GRID);

    if (!obdConnected) {
        spriteRpmBar_.setTextDatum(MC_DATUM);
        spriteRpmBar_.setTextColor(COLOR_BAR_HI);
        spriteRpmBar_.drawString("OBD: RECONECTANDO...",
                                 Config::SPRITE_RPM_BAR_W / 2,
                                 Config::SPRITE_RPM_BAR_H / 2,
                                 2);
        spriteRpmBar_.pushSprite(8, 6);
        return;
    }

    const uint16_t clampedRpm = (rpm > Config::RPM_MAX_SCALE) ? Config::RPM_MAX_SCALE : rpm;
    const int32_t maxFillW = Config::SPRITE_RPM_BAR_W - 4;
    const int32_t fillW = (static_cast<int32_t>(clampedRpm) * maxFillW) / Config::RPM_MAX_SCALE;

    uint16_t barColor = COLOR_BAR_OK;
    if (clampedRpm >= Config::RPM_SHIFT_OPTIMAL) {
        barColor = COLOR_BAR_MAX;
    } else if (clampedRpm >= Config::RPM_PRE_ALERT) {
        barColor = COLOR_BAR_HI;
    }

    if (fillW > 0) {
        spriteRpmBar_.fillRect(2, 2, fillW, Config::SPRITE_RPM_BAR_H - 4, barColor);
    }

    char buf[24];
    std::snprintf(buf, sizeof(buf), "RPM %u", static_cast<unsigned>(rpm));
    spriteRpmBar_.setTextDatum(ML_DATUM);
    spriteRpmBar_.setTextColor(COLOR_VALUE);
    spriteRpmBar_.drawString(buf, 10, Config::SPRITE_RPM_BAR_H / 2, 4);

    spriteRpmBar_.setTextDatum(MR_DATUM);
    spriteRpmBar_.setTextColor(COLOR_ACCENT);
    spriteRpmBar_.drawString(gearLabel, Config::SPRITE_RPM_BAR_W - 10, Config::SPRITE_RPM_BAR_H / 2, 4);

    spriteRpmBar_.pushSprite(8, 6);
}

void DisplayManager::renderNumericCell(int32_t x, int32_t y, int32_t w, int32_t h,
                                       const char* text, uint16_t fgColor, uint8_t font,
                                       uint16_t bgColor) {
    spriteNumeric_.fillSprite(bgColor);
    spriteNumeric_.setTextDatum(TL_DATUM);
    spriteNumeric_.setTextColor(fgColor, bgColor);
    spriteNumeric_.drawString(text, 0, 0, font);
    spriteNumeric_.pushSprite(x, y, 0, 0, w, h);
}

void DisplayManager::render(const VehicleData& data, uint32_t nowMs) {
    if (data.current_mode == OperatingMode::MODE_RACING) {
        renderRacing(data, nowMs);
    } else {
        renderNormal(data, nowMs);
    }
}

void DisplayManager::drawRacingStaticLayout(const ShiftLightState& shiftState, bool overheat) {
    tft_.fillScreen(shiftState.bgColorRgb565);

    if (overheat) {
        tft_.fillRect(0, 0, Config::DISPLAY_WIDTH, 16, COLOR_BAR_MAX);
        tft_.setTextDatum(MC_DATUM);
        tft_.setTextColor(COLOR_VALUE, COLOR_BAR_MAX);
        tft_.drawString("TEMP ALTA!", Config::DISPLAY_WIDTH / 2, 8, 2);
    }

    // 304x44 RPM bar border via direct SPI; inner 304x42 filled via spriteRpmBar_
    const uint16_t borderColor =
        (shiftState.zone == ShiftZone::PREP) ? TFT_BLACK : COLOR_GRID;
    tft_.drawRect(8, 18, Config::SPRITE_RPM_BAR_W, Config::SPRITE_RPM_BAR_H + 2, borderColor);
    tft_.drawFastVLine(188, 66, Config::DISPLAY_HEIGHT - 66, borderColor);

    tft_.setTextDatum(TL_DATUM);
    tft_.setTextColor(shiftState.fgColorRgb565, shiftState.bgColorRgb565);
    tft_.drawString("RPM", 10, 140, 2);

    lastMode_ = OperatingMode::MODE_RACING;
    lastOverheat_ = overheat;
    needsStaticRedraw_ = false;
}

void DisplayManager::renderRacingRpmBarSprite(uint16_t rpm, const ShiftLightState& shiftState,
                                              bool obdConnected) {
    const uint16_t barBg = shiftState.bgColorRgb565;
    spriteRpmBar_.fillSprite(barBg);

    if (!obdConnected) {
        spriteRpmBar_.setTextDatum(MC_DATUM);
        spriteRpmBar_.setTextColor(COLOR_BAR_HI, barBg);
        spriteRpmBar_.drawString("OBD: RECONECTANDO...",
                                 Config::SPRITE_RPM_BAR_W / 2,
                                 Config::SPRITE_RPM_BAR_H / 2,
                                 2);
        spriteRpmBar_.pushSprite(8, 19);
        return;
    }

    const uint16_t clampedRpm = (rpm > Config::RPM_MAX_SCALE) ? Config::RPM_MAX_SCALE : rpm;
    const int32_t maxFillW = Config::SPRITE_RPM_BAR_W - 4;
    const int32_t fillW = (static_cast<int32_t>(clampedRpm) * maxFillW) / Config::RPM_MAX_SCALE;

    uint16_t barColor = COLOR_BAR_OK;
    if (shiftState.zone == ShiftZone::PREP) {
        barColor = TFT_BLACK;
    } else if (shiftState.zone == ShiftZone::SHIFT_SOLID ||
               shiftState.zone == ShiftZone::SHIFT_BLINK) {
        barColor = COLOR_VALUE;
    }

    if (fillW > 0) {
        spriteRpmBar_.fillRect(2, 1, fillW, Config::SPRITE_RPM_BAR_H - 2, barColor);
    }

    spriteRpmBar_.pushSprite(8, 19);
}

void DisplayManager::renderRacing(const VehicleData& data, uint32_t nowMs) {
    if (!initialized_) {
        return;
    }

    if (lastMode_ != OperatingMode::MODE_RACING) {
        shiftLight_.reset();
    }

    if (data.obd_connected) {
        displayRpm_ = ObdParser::interpolateRpmEma(
            displayRpm_, data.rpm_raw, ObdParser::emaAlphaForMode(OperatingMode::MODE_RACING));
    } else {
        displayRpm_ = 0.0f;
    }

    const uint16_t smoothedRpm = static_cast<uint16_t>(std::lround(displayRpm_));
    const ShiftLightState shiftState =
        shiftLight_.update(data.obd_connected ? data.rpm_raw : 0, nowMs);
    const bool overheat =
        (data.alert_flags & ALERT_OVERHEAT) != 0 ||
        (data.obd_connected && data.coolant_temp_c >= Config::COOLANT_OVERHEAT_C);

    if (needsStaticRedraw_ || lastMode_ != OperatingMode::MODE_RACING ||
        shiftState.backgroundChanged || overheat != lastOverheat_) {
        drawRacingStaticLayout(shiftState, overheat);
    }

    renderRacingRpmBarSprite(smoothedRpm, shiftState, data.obd_connected);

    char buf[16];
    if (data.obd_connected) {
        std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(smoothedRpm));
    } else {
        std::snprintf(buf, sizeof(buf), "----");
    }
    renderNumericCell(8, 82, 176, 48, buf, shiftState.fgColorRgb565, 6, shiftState.bgColorRgb565);

    spriteNumeric_.fillSprite(shiftState.bgColorRgb565);
    spriteNumeric_.setTextDatum(MC_DATUM);
    spriteNumeric_.setTextColor(shiftState.fgColorRgb565, shiftState.bgColorRgb565);
    spriteNumeric_.drawString(shiftState.label, 60, 24, 4);
    spriteNumeric_.pushSprite(194, 90, 0, 0, 120, 48);
}

void DisplayManager::renderNormal(const VehicleData& data, uint32_t nowMs) {
    if (!initialized_) {
        return;
    }

    if (needsStaticRedraw_ || lastMode_ != OperatingMode::MODE_NORMAL ||
        data.normal_subview != lastSubView_) {
        drawNormalStaticLayout(data.normal_subview);
    }

    if (data.obd_connected) {
        displayRpm_ = ObdParser::interpolateRpmEma(
            displayRpm_, data.rpm_raw, ObdParser::emaAlphaForMode(data.current_mode));
    } else {
        displayRpm_ = 0.0f;
        gearEstimator_.reset();
    }

    const uint16_t smoothedRpm = static_cast<uint16_t>(std::lround(displayRpm_));
    const char gear = data.obd_connected
                          ? gearEstimator_.update(data.rpm_raw, data.speed_kmh, nowMs)
                          : '-';
    renderRpmBarSprite(smoothedRpm, GearEstimator::gearLabel(gear), data.obd_connected);

    char buf[24];
    if (data.obd_connected) {
        const uint16_t coolantColor =
            (data.coolant_temp_c >= Config::COOLANT_OVERHEAT_C || (data.alert_flags & ALERT_OVERHEAT))
                ? COLOR_BAR_MAX
                : COLOR_VALUE;
        std::snprintf(buf, sizeof(buf), "%d C", static_cast<int>(data.coolant_temp_c));
        renderNumericCell(8, 76, 148, 32, buf, coolantColor);

        std::snprintf(buf, sizeof(buf), "%.1f V", static_cast<double>(data.battery_v));
        renderNumericCell(168, 76, 148, 32, buf, COLOR_ACCENT);

        if (data.normal_subview == NormalSubView::VIEW_TRIP) {
            std::snprintf(buf, sizeof(buf), "%u km/h", static_cast<unsigned>(data.speed_kmh));
            renderNumericCell(8, 134, 148, 32, buf, COLOR_VALUE);

            if (data.speed_kmh < SpeedDensity::STOPPED_SPEED_KMH ||
                data.fuel_lh <= SpeedDensity::MIN_FUEL_LH_FOR_KML) {
                std::snprintf(buf, sizeof(buf), "%.1f L/h", static_cast<double>(data.fuel_lh));
            } else {
                std::snprintf(buf, sizeof(buf), "%.1f km/L", static_cast<double>(data.fuel_kml));
            }
            renderNumericCell(168, 134, 148, 32, buf, COLOR_VALUE);
        } else {
            std::snprintf(buf, sizeof(buf), "%.1f L/h", static_cast<double>(data.fuel_lh));
            renderNumericCell(8, 138, 94, 28, buf, COLOR_VALUE, 2);

            std::snprintf(buf, sizeof(buf), "%u kPa", static_cast<unsigned>(data.map_kpa));
            renderNumericCell(114, 138, 94, 28, buf, COLOR_ACCENT, 2);

            std::snprintf(buf, sizeof(buf), "%d C", static_cast<int>(data.iat_temp_c));
            renderNumericCell(220, 138, 94, 28, buf, COLOR_VALUE, 2);
        }
    } else {
        renderNumericCell(8, 76, 148, 32, "-- C", COLOR_VALUE);
        renderNumericCell(168, 76, 148, 32, "--.- V", COLOR_ACCENT);
        if (data.normal_subview == NormalSubView::VIEW_TRIP) {
            renderNumericCell(8, 134, 148, 32, "-- km/h", COLOR_VALUE);
            renderNumericCell(168, 134, 148, 32, "--.- km/L", COLOR_VALUE);
        } else {
            renderNumericCell(8, 138, 94, 28, "--.- L/h", COLOR_VALUE, 2);
            renderNumericCell(114, 138, 94, 28, "--- kPa", COLOR_ACCENT, 2);
            renderNumericCell(220, 138, 94, 28, "-- C", COLOR_VALUE, 2);
        }
    }
}

void DisplayManager::renderNormalPlaceholder(const VehicleData& data) {
    renderNormal(data, millis());
}

#endif  // ARDUINO
