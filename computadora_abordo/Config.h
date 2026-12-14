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
constexpr uint8_t PIN_BTN      = 0;   // Onboard BOOT button (INPUT_PULLUP); swap to 27 for external button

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
constexpr float    RPM_EMA_ALPHA_NORMAL   = 0.30f;
constexpr float    RPM_EMA_ALPHA_RACING   = 0.50f;
constexpr uint32_t RACING_COOLANT_INTERVAL_MS    = 5000;
constexpr uint32_t RACING_IDLE_ATRV_TRIGGER_MS   = 5000;
constexpr uint32_t RACING_IDLE_ATRV_INTERVAL_MS  = 5000;
constexpr uint32_t SHIFT_BLINK_HALF_PERIOD_MS    = 50;  // 10 Hz (50 ms on / 50 ms off)

// Optional Auto-Racing Mode Switching
constexpr bool     AUTO_RACING_ENABLED      = false;
constexpr uint16_t AUTO_RACING_ENTER_RPM    = 4200;
constexpr uint16_t AUTO_RACING_EXIT_RPM     = 2500;
constexpr uint32_t AUTO_RACING_EXIT_HOLD_MS = 4000;

// Diagnostic Serial Logging (set false for final in-car build)
constexpr bool     ENABLE_SERIAL_DEBUG          = true;
constexpr uint32_t SERIAL_TELEMETRY_INTERVAL_MS = 1000;

// Bluetooth SPP ELM327 Reconnect & Timeouts
constexpr const char* ELM327_DEVICE_NAME     = "OBDII";
constexpr const char* ELM327_MAC_ADDRESS_STR = "5C:8E:57:9E:0C:FC";
constexpr uint8_t     ELM327_MAC_ADDRESS[6]  = {0x5C, 0x8E, 0x57, 0x9E, 0x0C, 0xFC};
constexpr bool        ELM327_USE_MAC_ADDRESS = true;
constexpr const char* ELM327_PIN             = "1234";
constexpr uint32_t    BT_RECONNECT_INTERVAL_MS = 2500;
constexpr uint32_t    ELM_RESPONSE_TIMEOUT_MS  = 1000;

// Single-Button Gesture Timings (GPIO 27, INPUT_PULLUP)
constexpr uint32_t BTN_DEBOUNCE_MS          = 50;
constexpr uint32_t BTN_SHORT_PRESS_MAX_MS   = 400;
constexpr uint32_t BTN_DOUBLE_TAP_WINDOW_MS = 350;
constexpr uint32_t BTN_LONG_PRESS_MS        = 900;

// Backlight LEDC PWM (GPIO 15, 5 kHz, 8-bit)
constexpr uint8_t  PWM_BLK_CHANNEL  = 0;
constexpr uint32_t PWM_BLK_FREQ_HZ  = 5000;
constexpr uint8_t  PWM_BLK_RES_BITS = 8;
constexpr uint8_t  PWM_DUTY_DAY     = 255;  // 100%
constexpr uint8_t  PWM_DUTY_NIGHT   = 64;   // ~25%
constexpr uint8_t  PWM_DUTY_DIM_10  = 26;   // ~10% pre-sleep dim

// Engine-Off Detection & Deep Sleep (ATRV < 12.6 V)
constexpr float    ENGINE_OFF_VOLTAGE_V = 12.6f;
constexpr uint32_t ENGINE_OFF_DIM_MS    = 30000;  // 30 s -> 10% PWM dim
constexpr uint32_t ENGINE_OFF_SLEEP_MS  = 60000;  // 60 s -> Deep Sleep

}  // namespace Config
