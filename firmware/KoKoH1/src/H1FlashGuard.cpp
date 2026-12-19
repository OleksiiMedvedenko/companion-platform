#include "H1FlashGuard.hpp"
#include <esp_err.h>
#include <esp_partition.h>
#include <nvs_flash.h>

#include "Confirm.hpp"
#include "OtaReview.hpp"
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <cstring>

// Linker guards apply to wrapped app calls only. Bootloader and raw flash
// interfaces are outside this policy. No other task receives an exception.
namespace {
volatile bool startupBlocked = false;
}
namespace koko::h1 {
bool startupNvsWasBlocked() noexcept { return startupBlocked; }
}
extern "C" esp_err_t __wrap_nvs_flash_init(void) {
    startupBlocked = true;
    // Deliberately not an error that triggers the Arduino NVS format fallback.
    return ESP_ERR_INVALID_STATE;
}
extern "C" esp_err_t __wrap_nvs_flash_init_partition(const char*) {
    return ESP_ERR_INVALID_STATE;
}
extern "C" esp_err_t __real_esp_partition_erase_range(const esp_partition_t*,size_t,size_t);
extern "C" esp_err_t __real_esp_partition_write(const esp_partition_t*,size_t,const void*,size_t);

namespace {
enum class Phase { closed, erase, write, complete };
Phase phase = Phase::closed;
const esp_partition_t* metadata = nullptr;
std::atomic<TaskHandle_t> owner{nullptr};
bool ours() {
    auto task = owner.load();
    return task && task == xTaskGetCurrentTaskHandle();
}
esp_err_t deny() {
    if (ours()) phase = Phase::closed;
    return ESP_ERR_NOT_ALLOWED;
}
}
extern "C" esp_err_t __wrap_esp_partition_write_raw(const esp_partition_t*,size_t,const void*,size_t) {
    return deny();
}
extern "C" esp_err_t __wrap_esp_partition_erase_range(const esp_partition_t* p,size_t off,size_t n) {
    if (!ours() || phase != Phase::erase || p != metadata || off != 4096 || n != 4096)
        return deny();
    phase = Phase::closed;
    auto err = __real_esp_partition_erase_range(p,off,n);
    if (err == ESP_OK) phase = Phase::write;
    return err;
}
extern "C" esp_err_t __wrap_esp_partition_write(const esp_partition_t* p,size_t off,const void* src,size_t n) {
    if (!ours() || phase != Phase::write || p != metadata || off != 4096 ||
        !src || n != sizeof(koko::h1::Record)) return deny();
    phase = Phase::closed;
    koko::h1::Record copy{};
    std::memcpy(&copy,src,n);
    if (copy.sequence != 2 || copy.state != 2 || copy.crc != 0x55f63774) return deny();
    for (auto v : copy.label) if (v != 0xff) return deny();
    auto err = __real_esp_partition_write(p,off,&copy,n);
    if (err == ESP_OK) phase = Phase::complete;
    return err;
}
namespace koko::h1 {
bool confirmOnce() {
    static std::atomic_flag spent = ATOMIC_FLAG_INIT;
    if (spent.test_and_set() || !startupNvsWasBlocked() || inspectOta()!=Review::trial)
        return false;
    metadata = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_OTA,"otadata");
    if (!metadata || metadata->address!=0xd000 || metadata->size!=8192 ||
        metadata->erase_size!=4096 || metadata->encrypted || metadata->readonly) return false;
    // Refuse to erase any unknown bytes beyond the reviewed 32-byte entry.
    unsigned char buf[128];
    for (size_t pos=4096+sizeof(Record); pos<8192;) {
        const size_t n = 8192-pos < sizeof buf ? 8192-pos : sizeof buf;
        if (esp_partition_read(metadata,pos,buf,n)!=ESP_OK) return false;
        for (size_t i=0;i<n;++i) if (buf[i]!=0xff) return false;
        pos+=n;
    }
    phase = Phase::erase;
    owner.store(xTaskGetCurrentTaskHandle());
    const auto rc = esp_ota_mark_app_valid_cancel_rollback();
    owner.store(nullptr);
    const bool complete = phase == Phase::complete;
    phase = Phase::closed;
    return rc == ESP_OK && complete && inspectOta()==Review::alreadyValid;
}
}
extern "C" bool verifyRollbackLater(void) { return true; }
