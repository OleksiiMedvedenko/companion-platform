#include <esp_err.h>
#include <esp_partition.h>
#include <esp_flash.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <atomic>

// All application writes are denied in this link-only image. No OTA exception.
// Compile against installed headers; wrapper prototypes are checked below.
namespace {
std::atomic<bool> startupBlocked{false};
std::atomic<unsigned> denies{0};
esp_err_t deny() {
    denies.fetch_add(1, std::memory_order_relaxed);
    return ESP_ERR_NOT_ALLOWED;
}
}
extern "C" bool koko_radio_startup_blocked() { return startupBlocked.load(); }
extern "C" unsigned koko_radio_denies() { return denies.load(); }

extern "C" esp_err_t __wrap_nvs_flash_init() {
    startupBlocked.store(true);
    // Not NO_FREE_PAGES/NEW_VERSION_FOUND: Arduino must not format.
    return ESP_ERR_INVALID_STATE;
}
extern "C" esp_err_t __wrap_nvs_flash_init_partition(const char*) { return deny(); }
extern "C" esp_err_t __wrap_nvs_flash_erase() { return deny(); }
extern "C" esp_err_t __wrap_nvs_flash_erase_partition(const char*) { return deny(); }
extern "C" esp_err_t __wrap_nvs_open(const char*, nvs_open_mode_t, nvs_handle_t*) {
    return ESP_ERR_NVS_NOT_INITIALIZED;
}
extern "C" esp_err_t __wrap_nvs_open_from_partition(const char*, const char*, nvs_open_mode_t, nvs_handle_t*) {
    return ESP_ERR_NVS_NOT_INITIALIZED;
}
extern "C" esp_err_t __wrap_nvs_commit(nvs_handle_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_erase_all(nvs_handle_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_erase_key(nvs_handle_t, const char*) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_blob(nvs_handle_t, const char*, const void*, size_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_u8(nvs_handle_t, const char*, uint8_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_u32(nvs_handle_t, const char*, uint32_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_i8(nvs_handle_t, const char*, int8_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_i16(nvs_handle_t, const char*, int16_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_i32(nvs_handle_t, const char*, int32_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_i64(nvs_handle_t, const char*, int64_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_u16(nvs_handle_t, const char*, uint16_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_u64(nvs_handle_t, const char*, uint64_t) { return deny(); }
extern "C" esp_err_t __wrap_nvs_set_str(nvs_handle_t, const char*, const char*) { return deny(); }

extern "C" esp_err_t __wrap_esp_partition_write(const esp_partition_t*, size_t, const void*, size_t) { return deny(); }
extern "C" esp_err_t __wrap_esp_partition_write_raw(const esp_partition_t*, size_t, const void*, size_t) { return deny(); }
extern "C" esp_err_t __wrap_esp_partition_erase_range(const esp_partition_t*, size_t, size_t) { return deny(); }
extern "C" esp_err_t __wrap_esp_flash_write(esp_flash_t*, const void*, uint32_t, uint32_t) { return deny(); }
extern "C" esp_err_t __wrap_esp_flash_erase_region(esp_flash_t*, uint32_t, uint32_t) { return deny(); }
extern "C" esp_err_t __wrap_esp_flash_erase_chip(esp_flash_t*) { return deny(); }
extern "C" esp_err_t __wrap_esp_flash_write_encrypted(esp_flash_t*, uint32_t, const void*, uint32_t) { return deny(); }

// Prevent Arduino startup from validating this image on a trial boot.
extern "C" bool verifyRollbackLater() { return true; }

#include <type_traits>
#define MATCH(api) static_assert(std::is_same_v<decltype(&api), decltype(&__wrap_##api)>, #api " signature changed")
MATCH(nvs_flash_init);
MATCH(nvs_flash_init_partition);
MATCH(nvs_flash_erase);
MATCH(nvs_flash_erase_partition);
MATCH(nvs_open);
MATCH(nvs_open_from_partition);
MATCH(nvs_commit);
MATCH(nvs_erase_all);
MATCH(nvs_erase_key);
MATCH(nvs_set_blob);
MATCH(nvs_set_u8);
MATCH(nvs_set_u32);
MATCH(nvs_set_i8);
MATCH(nvs_set_i16);
MATCH(nvs_set_i32);
MATCH(nvs_set_i64);
MATCH(nvs_set_u16);
MATCH(nvs_set_u64);
MATCH(nvs_set_str);
MATCH(esp_partition_write);
MATCH(esp_partition_write_raw);
MATCH(esp_partition_erase_range);
MATCH(esp_flash_write);
MATCH(esp_flash_erase_region);
MATCH(esp_flash_erase_chip);
MATCH(esp_flash_write_encrypted);
#undef MATCH
