#pragma once

#include <cstdint>

namespace Config {

// Safe ESP32-WROOM-32 Pin Mapping (avoids GPIO 2 strapping, 6-11 flash, 34-39 input-only)
constexpr uint8_t PIN_TFT_SCK  = 18;  // VSPI SCLK
constexpr uint8_t PIN_TFT_MOSI = 23;  // VSPI MOSI
constexpr uint8_t PIN_TFT_CS   = 5;   // VSPI Chip Select
constexpr uint8_t PIN_TFT_RST  = 4;   // Hardware Reset
constexpr uint8_t PIN_TFT_DC   = 16;  // Data/Command
constexpr uint8_t PIN_TFT_BLK  = 15;  // Backlight LEDC PWM
constexpr uint8_t PIN_BTN      = 27;  // Single multifunction button (INPUT_PULLUP)

// ST7789 Landscape Display Configuration (320x170 RGB565, VSPI @ 40 MHz)
constexpr uint16_t DISPLAY_WIDTH    = 320;
constexpr uint16_t DISPLAY_HEIGHT   = 170;
constexpr uint8_t  DISPLAY_ROTATION = 1;
constexpr uint32_t SPI_FREQ_HZ      = 40000000U;

// Partial SRAM Sprites (~42.8 KB total, no full-screen 108.8 KB framebuffer)
constexpr uint16_t SPRITE_RPM_BAR_W = 304;
constexpr uint16_t SPRITE_RPM_BAR_H = 42;
constexpr uint16_t SPRITE_NUMERIC_W = 180;
constexpr uint16_t SPRITE_NUMERIC_H = 48;

constexpr uint32_t SPRITE_RPM_BAR_BYTES =
    static_cast<uint32_t>(SPRITE_RPM_BAR_W) * SPRITE_RPM_BAR_H * 2U;
constexpr uint32_t SPRITE_NUMERIC_BYTES =
    static_cast<uint32_t>(SPRITE_NUMERIC_W) * SPRITE_NUMERIC_H * 2U;
constexpr uint32_t SPRITE_TOTAL_BYTES = SPRITE_RPM_BAR_BYTES + SPRITE_NUMERIC_BYTES;
constexpr uint32_t SPRITE_BUDGET_MAX_BYTES = 45U * 1024U;

static_assert(SPRITE_TOTAL_BYTES <= SPRITE_BUDGET_MAX_BYTES,
              "Partial sprites exceed 45 KB SRAM budget");

// FreeRTOS Dual-Core Task Configuration
constexpr uint8_t  BT_OBD_TASK_CORE       = 0;
constexpr uint8_t  UI_RENDER_TASK_CORE    = 1;
constexpr uint32_t BT_OBD_TASK_STACK      = 4096;
constexpr uint32_t UI_RENDER_TASK_STACK   = 4096;
constexpr uint8_t  BT_OBD_TASK_PRIORITY   = 2;
constexpr uint8_t  UI_RENDER_TASK_PRIORITY = 2;
constexpr uint32_t UI_FRAME_PERIOD_MS     = 16;  // ~60 FPS

// Engine & Shift-Light Thresholds (VW 1.0 MPI EA211)
constexpr uint16_t RPM_MAX_SCALE          = 6600;
constexpr uint16_t RPM_PRE_ALERT          = 5200;
constexpr uint16_t RPM_SHIFT_OPTIMAL      = 5700;
constexpr uint16_t RPM_OVER_REV           = 6000;
constexpr int16_t  COOLANT_OVERHEAT_C     = 103;

}  // namespace Config
