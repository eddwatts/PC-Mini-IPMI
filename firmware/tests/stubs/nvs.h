#pragma once
#include "nvs_flash.h"
#include <stddef.h>
#include <stdint.h>
using nvs_handle_t=uint32_t;
struct FakeNvsIterator;
using nvs_iterator_t=FakeNvsIterator*;
enum nvs_open_mode_t{NVS_READONLY,NVS_READWRITE};
enum nvs_type_t{NVS_TYPE_ANY=0xff};
constexpr esp_err_t ESP_ERR_NVS_NOT_FOUND=0x1102;
struct nvs_entry_info_t {char namespace_name[16];char key[16];nvs_type_t type;};
esp_err_t nvs_entry_find(const char*,const char*,nvs_type_t,nvs_iterator_t*);
esp_err_t nvs_entry_info(nvs_iterator_t,nvs_entry_info_t*);
esp_err_t nvs_entry_next(nvs_iterator_t*);
void nvs_release_iterator(nvs_iterator_t);
esp_err_t nvs_open(const char*,nvs_open_mode_t,nvs_handle_t*);
void nvs_close(nvs_handle_t);
esp_err_t nvs_get_used_entry_count(nvs_handle_t,size_t*);
