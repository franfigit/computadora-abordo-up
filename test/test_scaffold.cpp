#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <thread>

#include "Config.h"
#include "VehicleData.h"

namespace {

void test_pin_mapping_and_memory_budget() {
    // Safe ST7789 VSPI & button pin mapping
    assert(Config::PIN_TFT_SCK == 18);
    assert(Config::PIN_TFT_MOSI == 23);
    assert(Config::PIN_TFT_CS == 5);
    assert(Config::PIN_TFT_RST == 4);
    assert(Config::PIN_TFT_DC == 16);
    assert(Config::PIN_TFT_BLK == 15);
    assert(Config::PIN_BTN == 27);

    // Landscape 320x170 RGB565 @ 40 MHz
    assert(Config::DISPLAY_WIDTH == 320);
    assert(Config::DISPLAY_HEIGHT == 170);
    assert(Config::SPI_FREQ_HZ == 40000000U);

    // Partial sprite dimensions & SRAM budget (~43 KB, <= 45 KB, no full-screen 108.8 KB framebuffer)
    assert(Config::SPRITE_RPM_BAR_W == 304);
    assert(Config::SPRITE_RPM_BAR_H == 42);
    assert(Config::SPRITE_NUMERIC_W == 180);
    assert(Config::SPRITE_NUMERIC_H == 48);

    constexpr uint32_t rpm_bar_bytes =
        static_cast<uint32_t>(Config::SPRITE_RPM_BAR_W) * Config::SPRITE_RPM_BAR_H * 2U;
    constexpr uint32_t numeric_bytes =
        static_cast<uint32_t>(Config::SPRITE_NUMERIC_W) * Config::SPRITE_NUMERIC_H * 2U;
    constexpr uint32_t total_sprite_bytes = rpm_bar_bytes + numeric_bytes;
    constexpr uint32_t full_screen_bytes =
        static_cast<uint32_t>(Config::DISPLAY_WIDTH) * Config::DISPLAY_HEIGHT * 2U;

    assert(rpm_bar_bytes == 25536U);
    assert(numeric_bytes == 17280U);
    assert(total_sprite_bytes == 42816U);
    assert(total_sprite_bytes <= 45U * 1024U);
    assert(total_sprite_bytes < full_screen_bytes / 2U);
}

void test_vehicle_data_store_default_and_write_snapshot() {
    VehicleDataStore store;
    const VehicleData initial = store.snapshot();

    assert(initial.rpm_raw == 0);
    assert(initial.rpm_timestamp_ms == 0);
    assert(initial.coolant_temp_c == 0);
    assert(initial.speed_kmh == 0);
    assert(initial.battery_v == 0.0f);
    assert(initial.fuel_kml == 0.0f);
    assert(initial.fuel_lh == 0.0f);
    assert(initial.map_kpa == 0);
    assert(initial.iat_temp_c == 0);
    assert(initial.current_mode == OperatingMode::MODE_NORMAL);
    assert(initial.normal_subview == NormalSubView::VIEW_TRIP);
    assert(initial.alert_flags == ALERT_NONE);
    assert(initial.obd_connected == false);

    VehicleData next;
    next.rpm_raw = 3250;
    next.rpm_timestamp_ms = 12345;
    next.coolant_temp_c = 89;
    next.speed_kmh = 78;
    next.battery_v = 14.2f;
    next.fuel_kml = 14.8f;
    next.fuel_lh = 5.27f;
    next.map_kpa = 45;
    next.iat_temp_c = 28;
    next.current_mode = OperatingMode::MODE_RACING;
    next.normal_subview = NormalSubView::VIEW_DIAG;
    next.alert_flags = ALERT_OVERHEAT;
    next.obd_connected = true;

    store.write(next);
    const VehicleData read_back = store.snapshot();

    assert(read_back.rpm_raw == 3250);
    assert(read_back.rpm_timestamp_ms == 12345);
    assert(read_back.coolant_temp_c == 89);
    assert(read_back.speed_kmh == 78);
    assert(std::fabs(read_back.battery_v - 14.2f) < 0.001f);
    assert(std::fabs(read_back.fuel_kml - 14.8f) < 0.001f);
    assert(std::fabs(read_back.fuel_lh - 5.27f) < 0.001f);
    assert(read_back.map_kpa == 45);
    assert(read_back.iat_temp_c == 28);
    assert(read_back.current_mode == OperatingMode::MODE_RACING);
    assert(read_back.normal_subview == NormalSubView::VIEW_DIAG);
    assert(read_back.alert_flags == ALERT_OVERHEAT);
    assert(read_back.obd_connected == true);
}

void test_vehicle_data_store_update_and_concurrent_snapshots() {
    VehicleDataStore store;
    store.update([](VehicleData& d) {
        d.coolant_temp_c = 88;
        d.battery_v = 13.9f;
    });

    const VehicleData after_init = store.snapshot();
    assert(after_init.coolant_temp_c == 88);
    assert(std::fabs(after_init.battery_v - 13.9f) < 0.001f);
    assert(after_init.rpm_raw == 0);

    std::atomic<bool> writer_done{false};
    constexpr uint16_t kIterations = 5000;

    std::thread writer([&]() {
        for (uint16_t i = 1; i <= kIterations; ++i) {
            store.update([i](VehicleData& d) {
                d.rpm_raw = i;
                d.rpm_timestamp_ms = static_cast<uint32_t>(i) * 10U;
            });
        }
        writer_done.store(true, std::memory_order_release);
    });

    std::thread reader([&]() {
        while (!writer_done.load(std::memory_order_acquire)) {
            const VehicleData snap = store.snapshot();
            assert(snap.rpm_timestamp_ms == static_cast<uint32_t>(snap.rpm_raw) * 10U);
            assert(snap.coolant_temp_c == 88);
        }
    });

    writer.join();
    reader.join();

    const VehicleData final_snap = store.snapshot();
    assert(final_snap.rpm_raw == kIterations);
    assert(final_snap.rpm_timestamp_ms == static_cast<uint32_t>(kIterations) * 10U);
}

}  // namespace

int main() {
    test_pin_mapping_and_memory_budget();
    std::cout << "test_pin_mapping_and_memory_budget: PASS\n";
    test_vehicle_data_store_default_and_write_snapshot();
    std::cout << "test_vehicle_data_store_default_and_write_snapshot: PASS\n";
    test_vehicle_data_store_update_and_concurrent_snapshots();
    std::cout << "test_vehicle_data_store_update_and_concurrent_snapshots: PASS\n";
    return 0;
}
