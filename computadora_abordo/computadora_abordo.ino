#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "AutoRacingSwitcher.h"
#include "BtObdManager.h"
#include "ButtonManager.h"
#include "Config.h"
#include "DisplayManager.h"
#include "PowerManager.h"
#include "VehicleData.h"

namespace {

VehicleDataStore gVehicleStore;
DisplayManager gDisplay;
BtObdManager gBtObd(gVehicleStore);
ButtonManager gButton;
PowerManager gPower;
AutoRacingSwitcher gAutoRacing(Config::AUTO_RACING_ENABLED);

void BT_OBD_Task(void* /*pvParameters*/) {
    gBtObd.begin();
    for (;;) {
        gBtObd.tick();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void UI_Render_Task(void* /*pvParameters*/) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t framePeriod = pdMS_TO_TICKS(Config::UI_FRAME_PERIOD_MS);

    for (;;) {
        const uint32_t nowMs = millis();
        const ButtonGesture gesture = gButton.poll(nowMs);
        if (gesture != ButtonGesture::NONE) {
            bool redraw = false;
            OperatingMode newMode = OperatingMode::MODE_NORMAL;
            NormalSubView newSubView = NormalSubView::VIEW_TRIP;
            gVehicleStore.update([&](VehicleData& d) {
                redraw = ButtonManager::applyGesture(gesture, d, gPower);
                if (gesture == ButtonGesture::LONG_PRESS) {
                    gAutoRacing.notifyManualModeChange(d.current_mode);
                }
                newMode = d.current_mode;
                newSubView = d.normal_subview;
            });
            if (Config::ENABLE_SERIAL_DEBUG) {
                if (gesture == ButtonGesture::SHORT_PRESS) {
                    Serial.printf("[BTN] SHORT_PRESS -> subview=%s\n",
                                  newSubView == NormalSubView::VIEW_TRIP ? "TRIP" : "DIAG");
                } else if (gesture == ButtonGesture::LONG_PRESS) {
                    Serial.printf("[BTN] LONG_PRESS -> mode=%s\n",
                                  newMode == OperatingMode::MODE_RACING ? "RACING" : "NORMAL");
                } else if (gesture == ButtonGesture::DOUBLE_TAP) {
                    Serial.printf("[BTN] DOUBLE_TAP -> brightness=%s (duty=%u)\n",
                                  gPower.brightnessMode() == BrightnessMode::DAY ? "DAY" : "NIGHT",
                                  static_cast<unsigned>(gPower.dutyCycle()));
                }
            }
            if (redraw) {
                gDisplay.invalidateStaticLayout();
            }
        }

        VehicleData snap = gVehicleStore.snapshot();
        OperatingMode autoMode = snap.current_mode;
        if (gAutoRacing.update(snap.rpm_raw, snap.obd_connected, nowMs, autoMode)) {
            gVehicleStore.update([autoMode](VehicleData& d) { d.current_mode = autoMode; });
            snap.current_mode = autoMode;
            gDisplay.invalidateStaticLayout();
            if (Config::ENABLE_SERIAL_DEBUG) {
                Serial.printf("[AUTO] Switched mode -> %s (rpm=%u)\n",
                              autoMode == OperatingMode::MODE_RACING ? "RACING" : "NORMAL",
                              static_cast<unsigned>(snap.rpm_raw));
            }
        }

        gPower.updateEngineOffState(snap.battery_v, nowMs);
        if (gPower.shouldEnterDeepSleep()) {
            if (Config::ENABLE_SERIAL_DEBUG) {
                Serial.printf("[PWR] Entering Deep Sleep (battery=%.2fV)\n",
                              static_cast<double>(snap.battery_v));
                Serial.flush();
            }
            gPower.enterDeepSleep();
        }

        gDisplay.render(snap, nowMs);
        vTaskDelayUntil(&lastWakeTime, framePeriod);
    }
}

}  // namespace

void setup() {
    if (Config::ENABLE_SERIAL_DEBUG) {
        Serial.begin(115200);
        delay(200);
        Serial.println("\n=== VW Take up! OBD-II Dashboard ===");
        Serial.printf("[BOOT] Target ELM327 MAC=%s (useMac=%s) PIN=%s\n",
                      Config::ELM327_MAC_ADDRESS_STR,
                      Config::ELM327_USE_MAC_ADDRESS ? "true" : "false",
                      Config::ELM327_PIN);
    }

    gButton.begin();

    if (!gDisplay.begin()) {
        if (Config::ENABLE_SERIAL_DEBUG) {
            Serial.println("[DisplayManager] ERROR: Failed to allocate partial SRAM sprites");
        }
    } else if (Config::ENABLE_SERIAL_DEBUG) {
        Serial.printf("[DisplayManager] OK (sprites=%u bytes)\n",
                      static_cast<unsigned>(Config::SPRITE_TOTAL_BYTES));
    }

    // Initialize backlight LEDC PWM AFTER DisplayManager::begin() because TFT_eSPI::init()
    // calls pinMode(TFT_BL, OUTPUT), which detaches GPIO 15 from LEDC on arduino-esp32 3.x/4.x.
    gPower.begin();

    xTaskCreatePinnedToCore(
        BT_OBD_Task,
        "BT_OBD_Task",
        Config::BT_OBD_TASK_STACK,
        nullptr,
        Config::BT_OBD_TASK_PRIORITY,
        nullptr,
        Config::BT_OBD_TASK_CORE);

    xTaskCreatePinnedToCore(
        UI_Render_Task,
        "UI_Render_Task",
        Config::UI_RENDER_TASK_STACK,
        nullptr,
        Config::UI_RENDER_TASK_PRIORITY,
        nullptr,
        Config::UI_RENDER_TASK_CORE);
}

void loop() {
    // FreeRTOS tasks handle execution on Core 0 and Core 1.
    vTaskDelay(pdMS_TO_TICKS(1000));
}
