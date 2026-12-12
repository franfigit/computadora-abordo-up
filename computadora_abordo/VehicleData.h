#pragma once

#include <cstdint>

#ifdef ARDUINO
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#else
#include <mutex>
#endif

enum class OperatingMode : uint8_t {
    MODE_NORMAL = 0,
    MODE_RACING = 1
};

enum class NormalSubView : uint8_t {
    VIEW_TRIP = 0,  // km/L + Speed
    VIEW_DIAG = 1   // L/h + MAP + IAT
};

enum AlertFlag : uint8_t {
    ALERT_NONE     = 0,
    ALERT_OVERHEAT = 1 << 0
};

/**
 * Plain copyable snapshot of all vehicle telemetry and UI state shared
 * between Core 0 (BT_OBD_Task) and Core 1 (UI_Render_Task).
 */
struct VehicleData {
    uint16_t rpm_raw = 0;
    uint32_t rpm_timestamp_ms = 0;
    int16_t  coolant_temp_c = 0;
    uint16_t speed_kmh = 0;
    float    battery_v = 0.0f;
    float    fuel_kml = 0.0f;
    float    fuel_lh = 0.0f;
    uint16_t map_kpa = 0;
    int16_t  iat_temp_c = 0;
    OperatingMode current_mode = OperatingMode::MODE_NORMAL;
    NormalSubView normal_subview = NormalSubView::VIEW_TRIP;
    uint8_t  alert_flags = ALERT_NONE;
    bool     obd_connected = false;
};

/**
 * Mutex-protected store for VehicleData.
 * Uses FreeRTOS mutex on ESP32 (ARDUINO) and std::mutex on native host builds.
 */
class VehicleDataStore {
public:
    VehicleDataStore() {
#ifdef ARDUINO
        mutex_ = xSemaphoreCreateMutex();
#endif
    }

    ~VehicleDataStore() {
#ifdef ARDUINO
        if (mutex_ != nullptr) {
            vSemaphoreDelete(mutex_);
            mutex_ = nullptr;
        }
#endif
    }

    VehicleDataStore(const VehicleDataStore&) = delete;
    VehicleDataStore& operator=(const VehicleDataStore&) = delete;

    VehicleData snapshot() const {
        LockGuard lock(*this);
        return data_;
    }

    void write(const VehicleData& next) {
        LockGuard lock(*this);
        data_ = next;
    }

    template <typename Fn>
    void update(Fn&& fn) {
        LockGuard lock(*this);
        fn(data_);
    }

private:
    class LockGuard {
    public:
        explicit LockGuard(const VehicleDataStore& store) : store_(store) {
#ifdef ARDUINO
            if (store_.mutex_ != nullptr) {
                xSemaphoreTake(store_.mutex_, portMAX_DELAY);
            }
#else
            store_.mutex_.lock();
#endif
        }

        ~LockGuard() {
#ifdef ARDUINO
            if (store_.mutex_ != nullptr) {
                xSemaphoreGive(store_.mutex_);
            }
#else
            store_.mutex_.unlock();
#endif
        }

        LockGuard(const LockGuard&) = delete;
        LockGuard& operator=(const LockGuard&) = delete;

    private:
        const VehicleDataStore& store_;
    };

    VehicleData data_{};
#ifdef ARDUINO
    mutable SemaphoreHandle_t mutex_ = nullptr;
#else
    mutable std::mutex mutex_{};
#endif
};
