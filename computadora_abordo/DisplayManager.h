#pragma once

#include "BootAnimation.h"
#include "Config.h"
#include "GearEstimator.h"
#include "ShiftLight.h"
#include "VehicleData.h"

#ifdef ARDUINO
#include <TFT_eSPI.h>
#endif

/**
 * Manages the 320x170 ST7789 landscape display using two reusable partial SRAM
 * sprites (~42.8 KB total) instead of a full-screen framebuffer.
 */
class DisplayManager {
public:
    DisplayManager() = default;

    /**
     * Initializes TFT_eSPI in landscape RGB565 and allocates spriteRpmBar (304x42)
     * and spriteNumeric (180x48). Returns false if either sprite fails to allocate.
     */
    bool begin();

    /**
     * Dispatches rendering for the active mode (MODE_NORMAL or MODE_RACING).
     */
    void render(const VehicleData& data, uint32_t nowMs);

    /**
     * Renders the full MODE_NORMAL 320x170 layout using partial sprites
     * (RPM bar + numeric RPM + MQ200 gear, coolant, battery, speed, km/L or L/h).
     */
    void renderNormal(const VehicleData& data, uint32_t nowMs);

    /**
     * Renders the MODE_RACING 320x170 layout: 304x44 RPM bar (alpha = 0.50 EMA),
     * large numeric RPM, right-hand Shift-Light block, and TEMP ALTA! banner.
     */
    void renderRacing(const VehicleData& data, uint32_t nowMs);

    void invalidateStaticLayout() { needsStaticRedraw_ = true; }

private:
#ifdef ARDUINO
    void drawNormalStaticChrome(NormalSubView subView);
    void drawNormalStaticLayout(NormalSubView subView);
    void drawRacingStaticLayout(const ShiftLightState& shiftState, bool overheat);
    void drawBootBrandSprite(float brightness);
    void drawBootTaglineSprite(float brightness);
    void renderBootAnimation(const BootFrame& frame);
    bool drawRpmBarBase(uint16_t rpm, uint16_t bgColor, uint16_t barColor,
                        int32_t fillY, int32_t fillH, int32_t pushY,
                        bool obdConnected, bool drawBorder);
    uint16_t updateSmoothedRpm(const VehicleData& data, OperatingMode mode);
    void renderRpmBarSprite(uint16_t rpm, const char* gearLabel, bool obdConnected);
    void renderRacingRpmBarSprite(uint16_t rpm, const ShiftLightState& shiftState, bool obdConnected);
    void renderNumericCell(int32_t x, int32_t y, int32_t w, int32_t h,
                           const char* text, uint16_t fgColor, uint8_t font = 4,
                           uint16_t bgColor = 0x0000);

    TFT_eSPI tft_{};
    TFT_eSprite spriteRpmBar_{&tft_};
    TFT_eSprite spriteNumeric_{&tft_};
#endif
    BootAnimation bootAnimation_{};
    GearEstimator gearEstimator_{};
    ShiftLightController shiftLight_{};
    bool initialized_ = false;
    bool needsStaticRedraw_ = true;
    bool bootStarted_ = false;
    BootPhase lastBootPhase_ = BootPhase::SPLASH_REVEAL;
    int32_t lastSplashRailHalfW_ = 0;
    int32_t lastSplashBarW_ = 0;
    int32_t lastWipeY_ = 0;
    bool wipeLabelsTopDrawn_ = false;
    bool wipeLabelsBottomDrawn_ = false;
    OperatingMode lastMode_ = OperatingMode::MODE_NORMAL;
    NormalSubView lastSubView_ = NormalSubView::VIEW_TRIP;
    bool lastOverheat_ = false;
    float displayRpm_ = 0.0f;
};
