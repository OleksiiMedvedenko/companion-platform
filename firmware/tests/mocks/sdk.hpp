#pragma once
#include <cstddef>
#include <cstdint>
using esp_err_t=int;
using TaskHandle_t=void*;
constexpr int ESP_OK=0,ESP_ERR_INVALID_STATE=259,ESP_ERR_NOT_ALLOWED=269;
constexpr int ESP_PARTITION_TYPE_DATA=1, ESP_PARTITION_SUBTYPE_DATA_OTA=0;
struct esp_partition_t { unsigned address,size,erase_size; bool encrypted,readonly; };
TaskHandle_t xTaskGetCurrentTaskHandle();
const esp_partition_t* esp_partition_find_first(int,int,const char*);
int esp_partition_read(const esp_partition_t*,size_t,void*,size_t);
int esp_ota_mark_app_valid_cancel_rollback();
