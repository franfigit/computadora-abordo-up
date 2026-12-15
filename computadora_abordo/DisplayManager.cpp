#include "DisplayManager.h"

#ifdef ARDUINO

#include <cmath>
#include <cstdio>
#include <cstring>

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
    bootAnimation_.reset();
    bootStarted_ = false;
    lastBootPhase_ = BootPhase::SPLASH_REVEAL;
    lastSplashRailHalfW_ = 0;
    lastSplashBarW_ = 0;
    lastWipeY_ = 0;
    wipeLabelsTopDrawn_ = false;
    wipeLabelsBottomDrawn_ = false;
    return initialized_;
}

void DisplayManager::drawNormalStaticChrome(NormalSubView subView) {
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

void DisplayManager::drawNormalStaticLayout(NormalSubView subView) {
    tft_.fillScreen(COLOR_BG);
    drawNormalStaticChrome(subView);
}

void DisplayManager::drawBootBrandSprite(float brightness) {
    const uint16_t brandColor = BootAnimation::scaleRgb565(COLOR_VALUE, brightness);
    const uint16_t shadowColor = BootAnimation::scaleRgb565(COLOR_ACCENT, brightness * 0.35f);

    spriteRpmBar_.fillSprite(COLOR_BG);
    spriteRpmBar_.setFreeFont(&FreeSansBoldOblique24pt7b);
    spriteRpmBar_.setTextDatum(MC_DATUM);

    const int32_t cx = Config::SPRITE_RPM_BAR_W / 2;
    const int32_t cy = (Config::SPRITE_RPM_BAR_H / 2) - 1;
    spriteRpmBar_.setTextColor(shadowColor, COLOR_BG);
    spriteRpmBar_.drawString(Config::BOOT_BRAND_TEXT, cx + 2, cy + 1);
    spriteRpmBar_.setTextColor(brandColor, COLOR_BG);
    spriteRpmBar_.drawString(Config::BOOT_BRAND_TEXT, cx, cy);
    spriteRpmBar_.pushSprite(8, 26);
    spriteRpmBar_.setTextFont(4);
}

void DisplayManager::drawBootTaglineSprite(float brightness) {
    constexpr int32_t kSliceH = 22;
    const uint16_t tagColor = BootAnimation::scaleRgb565(COLOR_VALUE, brightness);

    spriteRpmBar_.setFreeFont(&FreeSansBoldOblique24pt7b);
    const int32_t targetW = spriteRpmBar_.textWidth(Config::BOOT_BRAND_TEXT);

    spriteRpmBar_.setFreeFont(&FreeSansBoldOblique9pt7b);
    const int32_t rawW = spriteRpmBar_.textWidth(Config::BOOT_BRAND_TAGLINE);
    const size_t len = std::strlen(Config::BOOT_BRAND_TAGLINE);
    const int32_t extraTotal = (targetW > rawW) ? (targetW - rawW) : 0;
    const int32_t totalW = (targetW > rawW) ? targetW : rawW;
    const int32_t startX = (Config::SPRITE_RPM_BAR_W - totalW) / 2;

    spriteRpmBar_.fillRect(0, 0, Config::SPRITE_RPM_BAR_W, kSliceH, COLOR_BG);
    spriteRpmBar_.setTextDatum(L_BASELINE);
    spriteRpmBar_.setTextColor(tagColor, COLOR_BG);

    int32_t cursorX = 0;
    char chStr[2] = {'\0', '\0'};
    for (size_t i = 0; i < len; ++i) {
        chStr[0] = Config::BOOT_BRAND_TAGLINE[i];
        const int32_t trackOffset =
            (len > 1) ? static_cast<int32_t>((extraTotal * static_cast<int32_t>(i)) /
                                             static_cast<int32_t>(len - 1))
                      : 0;
        spriteRpmBar_.drawString(chStr, startX + cursorX + trackOffset, 17);
        cursorX += spriteRpmBar_.textWidth(chStr);
    }

    spriteRpmBar_.pushSprite(8, 70, 0, 0, Config::SPRITE_RPM_BAR_W, kSliceH);
    spriteRpmBar_.setTextFont(4);
}

void DisplayManager::renderBootAnimation(const BootFrame& frame) {
    const bool phaseChanged = (!bootStarted_) || (frame.phase != lastBootPhase_);
    bootStarted_ = true;
    lastBootPhase_ = frame.phase;

    constexpr int32_t kRailHalfMax = 144;
    constexpr int32_t kRailLeft = 160 - kRailHalfMax;  // 16
    constexpr int32_t kRailWidth = kRailHalfMax * 2;   // 288
    constexpr int32_t kTopRailY = 18;
    constexpr int32_t kBotRailY = 97;
    constexpr int32_t kProgBarY = 107;
    constexpr int32_t kProgBarH = 5;
    constexpr int32_t kSubtitleY = 134;

    if (frame.phase == BootPhase::SPLASH_REVEAL) {
        if (phaseChanged) {
            tft_.fillScreen(COLOR_BG);
            lastSplashRailHalfW_ = 0;
            lastSplashBarW_ = 0;
            lastWipeY_ = 0;
            wipeLabelsTopDrawn_ = false;
            wipeLabelsBottomDrawn_ = false;
        }

        const float lineT = (frame.phaseProgress < 0.65f) ? (frame.phaseProgress / 0.65f) : 1.0f;
        const int32_t halfW =
            static_cast<int32_t>(std::lround(BootAnimation::easeOutCubic(lineT) * kRailHalfMax));
        if (halfW > lastSplashRailHalfW_) {
            const int32_t delta = halfW - lastSplashRailHalfW_;
            tft_.fillRect(160 - halfW, kTopRailY, delta, 2, COLOR_ACCENT);
            tft_.fillRect(160 + lastSplashRailHalfW_, kTopRailY, delta, 2, COLOR_ACCENT);
            tft_.fillRect(160 - halfW, kBotRailY, delta, 2, COLOR_ACCENT);
            tft_.fillRect(160 + lastSplashRailHalfW_, kBotRailY, delta, 2, COLOR_ACCENT);
            lastSplashRailHalfW_ = halfW;
        }

        const float brandT =
            (frame.phaseProgress > 0.15f) ? ((frame.phaseProgress - 0.15f) / 0.85f) : 0.0f;
        drawBootBrandSprite(BootAnimation::easeOutCubic(brandT));

        if (frame.phaseProgress > 0.28f) {
            const float tagT = (frame.phaseProgress - 0.28f) / 0.72f;
            drawBootTaglineSprite(BootAnimation::easeOutCubic(tagT));
        }

        if (frame.phaseProgress > 0.45f) {
            const float subT = (frame.phaseProgress - 0.45f) / 0.55f;
            const uint16_t subColor =
                BootAnimation::scaleRgb565(COLOR_LABEL, BootAnimation::easeOutCubic(subT));
            tft_.setTextDatum(MC_DATUM);
            tft_.setTextColor(subColor, COLOR_BG);
            tft_.drawString(Config::BOOT_SUBTITLE_TEXT, Config::DISPLAY_WIDTH / 2, kSubtitleY, 2);
        }
        return;
    }

    if (frame.phase == BootPhase::SPLASH_HOLD) {
        if (phaseChanged) {
            tft_.fillRect(kRailLeft, kTopRailY, kRailWidth, 2, COLOR_ACCENT);
            tft_.fillRect(kRailLeft, kBotRailY, kRailWidth, 2, COLOR_ACCENT);
            drawBootBrandSprite(1.0f);
            drawBootTaglineSprite(1.0f);
            tft_.setTextDatum(MC_DATUM);
            tft_.setTextColor(COLOR_LABEL, COLOR_BG);
            tft_.drawString(Config::BOOT_SUBTITLE_TEXT, Config::DISPLAY_WIDTH / 2, kSubtitleY, 2);
            tft_.fillRect(kRailLeft, kProgBarY, kRailWidth, kProgBarH, COLOR_GRID);
            lastSplashBarW_ = 0;
        }

        const int32_t targetW = static_cast<int32_t>(
            std::lround(BootAnimation::easeInOutCubic(frame.phaseProgress) * kRailWidth));
        if (targetW > lastSplashBarW_) {
            constexpr int32_t kYellowX =
                (kRailWidth * static_cast<int32_t>(Config::RPM_PRE_ALERT)) /
                static_cast<int32_t>(Config::RPM_MAX_SCALE);
            constexpr int32_t kRedX =
                (kRailWidth * static_cast<int32_t>(Config::RPM_SHIFT_OPTIMAL)) /
                static_cast<int32_t>(Config::RPM_MAX_SCALE);

            for (int32_t x = lastSplashBarW_; x < targetW; ++x) {
                uint16_t col = COLOR_BAR_OK;
                if (x >= kRedX) {
                    col = COLOR_BAR_MAX;
                } else if (x >= kYellowX) {
                    col = COLOR_BAR_HI;
                }
                tft_.drawFastVLine(kRailLeft + x, kProgBarY, kProgBarH, col);
            }
            lastSplashBarW_ = targetW;
        }
        return;
    }

    if (frame.phase == BootPhase::TRANSITION_WIPE) {
        if (phaseChanged) {
            lastWipeY_ = 0;
            wipeLabelsTopDrawn_ = false;
            wipeLabelsBottomDrawn_ = false;
        }

        const int32_t targetY = static_cast<int32_t>(
            std::lround(BootAnimation::easeInOutCubic(frame.phaseProgress) * Config::DISPLAY_HEIGHT));
        if (targetY > lastWipeY_) {
            const int32_t clearEndY =
                (targetY > (lastWipeY_ + 2)) ? targetY : (lastWipeY_ + 2);
            const int32_t clampedClearEnd =
                (clearEndY > Config::DISPLAY_HEIGHT) ? Config::DISPLAY_HEIGHT : clearEndY;
            tft_.fillRect(0, lastWipeY_, Config::DISPLAY_WIDTH, clampedClearEnd - lastWipeY_, COLOR_BG);

            // Reveal Normal VIEW_TRIP chrome directly behind the cyan scanline
            if (lastWipeY_ <= 54 && targetY > 54) {
                tft_.drawFastHLine(0, 54, Config::DISPLAY_WIDTH, COLOR_GRID);
            }
            if (lastWipeY_ <= 112 && targetY > 112) {
                tft_.drawFastHLine(0, 112, Config::DISPLAY_WIDTH, COLOR_GRID);
            }
            if (targetY > 54) {
                const int32_t vStart = (lastWipeY_ > 54) ? lastWipeY_ : 54;
                const int32_t vEnd = (targetY > Config::DISPLAY_HEIGHT) ? Config::DISPLAY_HEIGHT : targetY;
                if (vEnd > vStart) {
                    tft_.drawFastVLine(160, vStart, vEnd - vStart, COLOR_GRID);
                }
            }
            if (!wipeLabelsTopDrawn_ && targetY >= 74) {
                tft_.setTextDatum(TL_DATUM);
                tft_.setTextColor(COLOR_LABEL, COLOR_BG);
                tft_.drawString("TEMP AGUA", 8, 58, 2);
                tft_.drawString("BATERIA", 168, 58, 2);
                wipeLabelsTopDrawn_ = true;
            }
            if (!wipeLabelsBottomDrawn_ && targetY >= 132) {
                tft_.setTextDatum(TL_DATUM);
                tft_.setTextColor(COLOR_LABEL, COLOR_BG);
                tft_.drawString("VELOCIDAD", 8, 116, 2);
                tft_.drawString("CONSUMO", 168, 116, 2);
                wipeLabelsBottomDrawn_ = true;
            }

            if (targetY + 2 <= Config::DISPLAY_HEIGHT) {
                tft_.fillRect(0, targetY, Config::DISPLAY_WIDTH, 2, COLOR_ACCENT);
            }
            lastWipeY_ = targetY;
        }
        return;
    }

    if (frame.phase == BootPhase::GAUGE_SWEEP) {
        if (phaseChanged) {
            if (lastWipeY_ < Config::DISPLAY_HEIGHT) {
                tft_.fillRect(0, lastWipeY_, Config::DISPLAY_WIDTH,
                              Config::DISPLAY_HEIGHT - lastWipeY_, COLOR_BG);
            }
            drawNormalStaticChrome(NormalSubView::VIEW_TRIP);
        }

        const char* gearText =
            Config::SHOW_GEAR_INDICATOR ? GearEstimator::gearLabel(frame.gear) : "";
        renderRpmBarSprite(frame.rpm, gearText, true);

        char buf[24];
        const uint16_t coolantColor =
            (frame.coolantTempC >= Config::COOLANT_OVERHEAT_C) ? COLOR_BAR_MAX : COLOR_VALUE;
        std::snprintf(buf, sizeof(buf), "%d C", static_cast<int>(frame.coolantTempC));
        renderNumericCell(8, 76, 148, 32, buf, coolantColor);

        std::snprintf(buf, sizeof(buf), "%.1f V", static_cast<double>(frame.batteryV));
        renderNumericCell(168, 76, 148, 32, buf, COLOR_ACCENT);

        std::snprintf(buf, sizeof(buf), "%u km/h", static_cast<unsigned>(frame.speedKmh));
        renderNumericCell(8, 134, 148, 32, buf, COLOR_VALUE);

        std::snprintf(buf, sizeof(buf), "%.1f km/L", static_cast<double>(frame.fuelKml));
        renderNumericCell(168, 134, 148, 32, buf, COLOR_VALUE);
    }
}

uint16_t DisplayManager::updateSmoothedRpm(const VehicleData& data, OperatingMode mode) {
    if (data.obd_connected) {
        displayRpm_ = ObdParser::interpolateRpmEma(
            displayRpm_, data.rpm_raw, ObdParser::emaAlphaForMode(mode));
    } else {
        displayRpm_ = 0.0f;
    }
    return static_cast<uint16_t>(std::lround(displayRpm_));
}

bool DisplayManager::drawRpmBarBase(uint16_t rpm, uint16_t bgColor, uint16_t barColor,
                                    int32_t fillY, int32_t fillH, int32_t pushY,
                                    bool obdConnected, bool drawBorder) {
    spriteRpmBar_.fillSprite(bgColor);
    if (drawBorder) {
        spriteRpmBar_.drawRect(0, 0, Config::SPRITE_RPM_BAR_W, Config::SPRITE_RPM_BAR_H, COLOR_GRID);
    }

    if (!obdConnected) {
        spriteRpmBar_.setTextDatum(MC_DATUM);
        spriteRpmBar_.setTextColor(COLOR_BAR_HI, bgColor);
        spriteRpmBar_.drawString("OBD: RECONECTANDO...",
                                 Config::SPRITE_RPM_BAR_W / 2,
                                 Config::SPRITE_RPM_BAR_H / 2,
                                 2);
        spriteRpmBar_.pushSprite(8, pushY);
        return false;
    }

    const uint16_t clampedRpm = (rpm > Config::RPM_MAX_SCALE) ? Config::RPM_MAX_SCALE : rpm;
    const int32_t maxFillW = Config::SPRITE_RPM_BAR_W - 4;
    const int32_t fillW = (static_cast<int32_t>(clampedRpm) * maxFillW) / Config::RPM_MAX_SCALE;

    if (fillW > 0) {
        spriteRpmBar_.fillRect(2, fillY, fillW, fillH, barColor);
    }
    return true;
}

void DisplayManager::renderRpmBarSprite(uint16_t rpm, const char* gearLabel, bool obdConnected) {
    const uint16_t clampedRpm = (rpm > Config::RPM_MAX_SCALE) ? Config::RPM_MAX_SCALE : rpm;
    uint16_t barColor = COLOR_BAR_OK;
    if (clampedRpm >= Config::RPM_SHIFT_OPTIMAL) {
        barColor = COLOR_BAR_MAX;
    } else if (clampedRpm >= Config::RPM_PRE_ALERT) {
        barColor = COLOR_BAR_HI;
    }

    if (!drawRpmBarBase(clampedRpm, COLOR_BG, barColor, 2, Config::SPRITE_RPM_BAR_H - 4,
                        6, obdConnected, true)) {
        return;
    }

    char buf[24];
    std::snprintf(buf, sizeof(buf), "RPM %u", static_cast<unsigned>(rpm));
    spriteRpmBar_.setTextDatum(ML_DATUM);
    spriteRpmBar_.setTextColor(COLOR_VALUE);
    spriteRpmBar_.drawString(buf, 10, Config::SPRITE_RPM_BAR_H / 2, 4);

    if (gearLabel != nullptr && gearLabel[0] != '\0') {
        spriteRpmBar_.setTextDatum(MR_DATUM);
        spriteRpmBar_.setTextColor(COLOR_ACCENT);
        spriteRpmBar_.drawString(gearLabel, Config::SPRITE_RPM_BAR_W - 10, Config::SPRITE_RPM_BAR_H / 2, 4);
    }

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
    if (!initialized_) {
        return;
    }

    if (!bootAnimation_.isDone()) {
        if (data.current_mode == OperatingMode::MODE_RACING) {
            bootAnimation_.skip();
            needsStaticRedraw_ = true;
        } else {
            const BootFrame frame = bootAnimation_.update(nowMs);
            if (frame.phase != BootPhase::DONE) {
                renderBootAnimation(frame);
                return;
            }
            displayRpm_ = 0.0f;
            if (data.normal_subview != NormalSubView::VIEW_TRIP) {
                needsStaticRedraw_ = true;
            }
        }
    }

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
    uint16_t barColor = COLOR_BAR_OK;
    if (shiftState.zone == ShiftZone::PREP) {
        barColor = TFT_BLACK;
    } else if (shiftState.zone == ShiftZone::SHIFT_SOLID ||
               shiftState.zone == ShiftZone::SHIFT_BLINK) {
        barColor = COLOR_VALUE;
    }

    if (drawRpmBarBase(rpm, shiftState.bgColorRgb565, barColor, 1,
                       Config::SPRITE_RPM_BAR_H - 2, 19, obdConnected, false)) {
        spriteRpmBar_.pushSprite(8, 19);
    }
}

void DisplayManager::renderRacing(const VehicleData& data, uint32_t nowMs) {
    if (!initialized_) {
        return;
    }

    if (lastMode_ != OperatingMode::MODE_RACING) {
        shiftLight_.reset();
    }

    const uint16_t smoothedRpm = updateSmoothedRpm(data, OperatingMode::MODE_RACING);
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

    const uint16_t smoothedRpm = updateSmoothedRpm(data, OperatingMode::MODE_NORMAL);
    const char* gearText = "";
    if (Config::SHOW_GEAR_INDICATOR) {
        if (!data.obd_connected) {
            gearEstimator_.reset();
        }
        const char gear = data.obd_connected
                              ? gearEstimator_.update(data.rpm_raw, data.speed_kmh, nowMs)
                              : '-';
        gearText = GearEstimator::gearLabel(gear);
    }
    renderRpmBarSprite(smoothedRpm, gearText, data.obd_connected);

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

#endif  // ARDUINO
