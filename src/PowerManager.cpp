#include "PowerManager.h"

#ifdef ARDUINO
#include <Arduino.h>
#endif

void PowerManager::begin() {
#ifdef ARDUINO
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttach(Config::PIN_TFT_BLK, Config::PWM_BLK_FREQ_HZ, Config::PWM_BLK_RES_BITS);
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

void PowerManager::applyBrightness() {
#ifdef ARDUINO
    if (!initialized_) {
        return;
    }
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcWrite(Config::PIN_TFT_BLK, dutyCycle());
#else
    ledcWrite(Config::PWM_BLK_CHANNEL, dutyCycle());
#endif
#endif
}
