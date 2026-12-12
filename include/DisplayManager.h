#pragma once

#include "Config.h"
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
     * Renders the Normal Mode layout (or placeholder telemetry when disconnected)
     * using partial sprites without full-screen redraws.
     */
    void renderNormalPlaceholder(const VehicleData& data);

    void invalidateStaticLayout() { needsStaticRedraw_ = true; }

private:
#ifdef ARDUINO
    void drawNormalStaticLayout();
    void renderRpmBarSprite(uint16_t rpm, bool obdConnected);
    void renderNumericCell(int32_t x, int32_t y, int32_t w, int32_t h,
                           const char* text, uint16_t fgColor);

    TFT_eSPI tft_{};
    TFT_eSprite spriteRpmBar_{&tft_};
    TFT_eSprite spriteNumeric_{&tft_};
#endif
    bool initialized_ = false;
    bool needsStaticRedraw_ = true;
    float displayRpm_ = 0.0f;
};
