#include "OtaReview.hpp"
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <cstring>

#if !CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE || CONFIG_BOOTLOADER_APP_ANTI_ROLLBACK
#error Unexpected rollback policy
#endif

namespace koko::h1 {
static_assert(ESP_OTA_IMG_PENDING_VERIFY == 1 && ESP_OTA_IMG_VALID == 2);
static bool matches(const esp_partition_t* p, const char* name, unsigned address,
                    unsigned size, const esp_partition_t* running) {
    return p && esp_partition_verify(p) == p && p->flash_chip == running->flash_chip &&
           p->address == address && p->size == size && p->erase_size == 4096 &&
           !p->encrypted && !p->readonly && std::strcmp(p->label, name) == 0;
}
Review inspectOta() {
    const auto* app = esp_ota_get_running_partition();
    const auto* factory = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, "ota_0");
    const auto* meta = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, "otadata");
    if (!app || app->type != ESP_PARTITION_TYPE_APP || app->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_1 ||
        !matches(app, "ota_1", 0x510000, 0x4f0000, app) ||
        !matches(factory, "ota_0", 0x20000, 0x4f0000, app) ||
        !matches(meta, "otadata", 0xd000, 8192, app)) return Review::blocked;
    Record a{}, b{};
    esp_ota_img_states_t fa{}, ca{};
    if (esp_partition_read(meta, 0, &a, sizeof a) != ESP_OK ||
        esp_partition_read(meta, 4096, &b, sizeof b) != ESP_OK ||
        esp_ota_get_state_partition(factory, &fa) != ESP_OK ||
        esp_ota_get_state_partition(app, &ca) != ESP_OK) return Review::blocked;
    return classify(a, b, fa, ca, esp_ota_check_rollback_is_possible());
}
}
