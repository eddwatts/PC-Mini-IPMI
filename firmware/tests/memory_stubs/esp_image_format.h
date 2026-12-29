#pragma once
#include <stdint.h>
struct esp_partition_pos_t {uint32_t offset,size;};
struct esp_image_metadata_t {uint32_t image_len;};
constexpr int ESP_OK=0;
int esp_image_get_metadata(const esp_partition_pos_t*,esp_image_metadata_t*);
