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
            gVehicleStore.update([&](VehicleData& d) {
                redraw = ButtonManager::applyGesture(gesture, d, gPower);
                if (gesture == ButtonGesture::LONG_PRESS) {
                    gAutoRacing.notifyManualModeChange(d.current_mode);
                }
            });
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
        }

        gPower.updateEngineOffState(snap.battery_v, nowMs);
        if (gPower.shouldEnterDeepSleep()) {
            gPower.enterDeepSleep();
        }

        gDisplay.render(snap, nowMs);
        vTaskDelayUntil(&lastWakeTime, framePeriod);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);

    gButton.begin();
    gPower.begin();

    if (!gDisplay.begin()) {
        Serial.println("[DisplayManager] ERROR: Failed to allocate partial SRAM sprites");
    }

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
