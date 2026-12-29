#pragma once
#include <stddef.h>
#include <stdint.h>
using esp_err_t=int;
constexpr esp_err_t ESP_OK=0;
struct nvs_stats_t {
    size_t used_entries=0;
    size_t free_entries=0;
    size_t available_entries=0;
    size_t total_entries=0;
    size_t namespace_count=0;
};
esp_err_t nvs_get_stats(const char *,nvs_stats_t *);
