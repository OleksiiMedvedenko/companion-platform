#include "RadioStation.hpp"
#include "NetworkDiagnostics.hpp"
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <esp_wifi_default.h>
#include <esp_err.h>

namespace {
// Single worker owns the radio. This is a link root only: the review sketch
// never calls it. No retry, scanning, SmartConfig, AP or internet service.
bool spent = false;
esp_netif_t* station = nullptr;
bool initialized = false;
bool started = false;
std::atomic<bool> stopping{false};
esp_event_handler_instance_t wifiEvents = nullptr, ipEvents = nullptr;

void events(void*, esp_event_base_t base, int32_t id, void* data) {
    if (stopping.load(std::memory_order_acquire)) return;
    auto& d = koko::radio::diagnostics;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        d.associated.fetch_add(1);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (data) d.disconnectReason.store(static_cast<wifi_event_sta_disconnected_t*>(data)->reason);
        d.disconnects.fetch_add(1);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        d.gotIp.fetch_add(1);
    }
}

void wipe(void* buffer, std::size_t size) {
    auto* p = static_cast<volatile unsigned char*>(buffer);
    while (size--) *p++ = 0;
}
}

extern "C" esp_err_t koko_radio_stop() {
    // Faults are sticky; failed teardown cannot authorize another start.
    stopping.store(true,std::memory_order_release);
    const auto stopped = started ? esp_wifi_stop() : ESP_OK;
    if (stopped != ESP_OK) return stopped;
    started = false;
    const auto deinit = initialized ? esp_wifi_deinit() : ESP_OK;
    if (deinit != ESP_OK) return deinit;
    initialized = false;
    if (wifiEvents) {
        const auto rc = esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifiEvents);
        if (rc != ESP_OK) return rc;
        wifiEvents = nullptr;
    }
    if (ipEvents) {
        const auto rc = esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, ipEvents);
        if (rc != ESP_OK) return rc;
        ipEvents = nullptr;
    }
    if (station) {
        esp_netif_destroy_default_wifi(station);
        station = nullptr;
    }
    return ESP_OK;
}

extern "C" esp_err_t koko_radio_start(const char* ssid, std::size_t ssidSize,
                                       const char* pass, std::size_t passSize) {
    if (spent) return ESP_ERR_INVALID_STATE;
    if (!koko::radio::validCredentials(ssid, ssidSize, pass, passSize))
        return ESP_ERR_INVALID_ARG;
    spent = true;
    auto rc = esp_netif_init();
    if (rc != ESP_OK) return rc;
    rc = esp_event_loop_create_default();
    if (rc != ESP_OK && rc != ESP_ERR_INVALID_STATE) return rc;
    station = esp_netif_create_default_wifi_sta();
    if (!station) return ESP_ERR_NO_MEM;
    rc = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, events, nullptr, &wifiEvents);
    if (rc == ESP_OK)
        rc = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, events, nullptr, &ipEvents);
    if (rc != ESP_OK) {
        const auto cleanup = koko_radio_stop();
        return cleanup == ESP_OK ? rc : cleanup;
    }
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = false;
    rc = esp_wifi_init(&init);
    if (rc == ESP_OK) {
        initialized = true;
        rc = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    }
    if (rc == ESP_OK) rc = esp_wifi_set_mode(WIFI_MODE_STA);
    wifi_config_t config{};
    std::memcpy(config.sta.ssid, ssid, ssidSize);
    std::memcpy(config.sta.password, pass, passSize);
    config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    config.sta.pmf_cfg.capable = true;
    if (rc == ESP_OK) rc = esp_wifi_set_config(WIFI_IF_STA, &config);
    wipe(&config, sizeof config);
    if (rc == ESP_OK) {
        rc = esp_wifi_start();
        started = rc == ESP_OK;
    }
    if (rc == ESP_OK) rc = esp_wifi_connect();
    if (rc != ESP_OK) {
        const auto cleanup = koko_radio_stop();
        if (cleanup != ESP_OK) return cleanup;
    }
    return rc;
}

extern "C" bool koko_radio_has_ip() {
    wifi_ap_record_t record{};
    esp_netif_ip_info_t ip{};
    return started && station && esp_wifi_sta_get_ap_info(&record) == ESP_OK &&
        esp_netif_get_ip_info(station, &ip) == ESP_OK && ip.ip.addr != 0;
}

// Reuses only the driver's RAM profile. The single network worker calls this
// on a bounded reconnect attempt, never from an event callback or renderer.
extern "C" esp_err_t koko_radio_reconnect() {
    return started ? esp_wifi_connect() : ESP_ERR_INVALID_STATE;
}
