#include "PowerManager.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <esp_sleep.h>
#endif

void PowerManager::begin() {
#ifdef ARDUINO
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    const bool attached = ledcAttach(
        Config::PIN_TFT_BLK, Config::PWM_BLK_FREQ_HZ, Config::PWM_BLK_RES_BITS);
    if (Config::ENABLE_SERIAL_DEBUG) {
        Serial.printf("[PWR] Backlight LEDC attach GPIO %u (%lu Hz, %u-bit) -> %s\n",
                      static_cast<unsigned>(Config::PIN_TFT_BLK),
                      static_cast<unsigned long>(Config::PWM_BLK_FREQ_HZ),
                      static_cast<unsigned>(Config::PWM_BLK_RES_BITS),
                      attached ? "OK" : "FAIL");
    }
#else
    ledcSetup(Config::PWM_BLK_CHANNEL, Config::PWM_BLK_FREQ_HZ, Config::PWM_BLK_RES_BITS);
    ledcAttachPin(Config::PIN_TFT_BLK, Config::PWM_BLK_CHANNEL);
#endif
#endif
    initialized_ = true;
    applyBrightness();
}

BrightnessMode PowerManager::toggleBrightness() {
    mode_ = (mode_ == BrightnessMode::DAY) ? BrightnessMode::NIGHT : BrightnessMode::DAY;
    applyBrightness();
    return mode_;
}

void PowerManager::setBrightnessMode(BrightnessMode mode) {
    mode_ = mode;
    applyBrightness();
}

uint8_t PowerManager::dutyCycle() const {
    if (engineOffState_ == EngineOffState::SLEEP_REQUESTED) {
        return 0;
    }
    if (engineOffState_ == EngineOffState::DIMMED_10) {
        return Config::PWM_DUTY_DIM_10;
    }
    return (mode_ == BrightnessMode::DAY) ? Config::PWM_DUTY_DAY
                                          : Config::PWM_DUTY_NIGHT;
}

void PowerManager::updateEngineOffState(float batteryVoltageV, uint32_t nowMs) {
    // Ignore 0.0f sentinel before first ATRV reading, and reset when voltage >= 12.6 V.
    if (batteryVoltageV <= 0.0f || batteryVoltageV >= Config::ENGINE_OFF_VOLTAGE_V) {
        lowVoltageActive_ = false;
        lowVoltageSinceMs_ = 0;
        if (engineOffState_ != EngineOffState::NORMAL) {
            engineOffState_ = EngineOffState::NORMAL;
            applyBrightness();
        }
        return;
    }

    if (!lowVoltageActive_) {
        lowVoltageActive_ = true;
        lowVoltageSinceMs_ = nowMs;
        return;
    }

    const uint32_t elapsedMs = nowMs - lowVoltageSinceMs_;
    if (elapsedMs >= Config::ENGINE_OFF_SLEEP_MS) {
        if (engineOffState_ != EngineOffState::SLEEP_REQUESTED) {
            engineOffState_ = EngineOffState::SLEEP_REQUESTED;
            applyBrightness();
        }
    } else if (elapsedMs >= Config::ENGINE_OFF_DIM_MS) {
        if (engineOffState_ != EngineOffState::DIMMED_10) {
            engineOffState_ = EngineOffState::DIMMED_10;
            applyBrightness();
        }
    }
}

void PowerManager::enterDeepSleep() {
    engineOffState_ = EngineOffState::SLEEP_REQUESTED;
    applyBrightness();
#ifdef ARDUINO
    pinMode(Config::PIN_TFT_BLK, OUTPUT);
    digitalWrite(Config::PIN_TFT_BLK, LOW);
    esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(Config::PIN_BTN), 0);
    esp_deep_sleep_start();
#endif
}

void PowerManager::applyBrightness() {
#ifdef ARDUINO
    if (!initialized_) {
        return;
    }
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    const uint8_t duty = dutyCycle();
    if (!ledcWrite(Config::PIN_TFT_BLK, duty)) {
        ledcAttach(Config::PIN_TFT_BLK, Config::PWM_BLK_FREQ_HZ, Config::PWM_BLK_RES_BITS);
        ledcWrite(Config::PIN_TFT_BLK, duty);
    }
#else
    ledcWrite(Config::PWM_BLK_CHANNEL, dutyCycle());
#endif
#endif
}
