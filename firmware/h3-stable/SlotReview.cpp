#include "h3-stable/SlotReview.hpp"
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <cstring>

#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE || CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK
#error Unexpected rollback policy
#endif

namespace koko::h3 {
static_assert(ESP_OTA_IMG_PENDING_VERIFY == 1 && ESP_OTA_IMG_VALID == 2);
namespace {
bool matches(const esp_partition_t* p, const char* name, unsigned address, unsigned size, const esp_partition_t* running) {
    return p && esp_partition_verify(p) == p && p->flash_chip == running->flash_chip && p->address == address &&
        p->size == size && p->erase_size == 4096 && !p->encrypted && !p->readonly && std::strcmp(p->label, name) == 0;
}
}
h1::Review inspectSlots() {
    const auto* app = esp_ota_get_running_partition();
    const auto* fallback = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, "ota_1");
    const auto* meta = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, "otadata");
    if (!app || app->type != ESP_PARTITION_TYPE_APP || app->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_0 ||
        !matches(app, "ota_0", 0x20000, 0x4f0000, app) || !matches(fallback, "ota_1", 0x510000, 0x4f0000, app) ||
        !matches(meta, "otadata", 0xd000, 8192, app)) return h1::Review::blocked;
    h1::Record a{}, b{};
    esp_ota_img_states_t candidateState{}, fallbackState{};
    if (esp_partition_read(meta, 0, &a, sizeof a) != ESP_OK || esp_partition_read(meta, 4096, &b, sizeof b) != ESP_OK ||
        esp_ota_get_state_partition(app, &candidateState) != ESP_OK ||
        esp_ota_get_state_partition(fallback, &fallbackState) != ESP_OK) return h1::Review::blocked;
    return classifySlots(a, b, candidateState, fallbackState, esp_ota_check_rollback_is_possible());
}
}
