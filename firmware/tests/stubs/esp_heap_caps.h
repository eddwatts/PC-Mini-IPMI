#pragma once
#include <stddef.h>
#include <stdint.h>
constexpr uint32_t MALLOC_CAP_SPIRAM=1<<0,MALLOC_CAP_INTERNAL=1<<1,MALLOC_CAP_8BIT=1<<2;
size_t heap_caps_get_total_size(uint32_t caps);
void *heap_caps_malloc(size_t size,uint32_t caps);
void heap_caps_free(void *ptr);
