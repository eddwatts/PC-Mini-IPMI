#pragma once
#include <stddef.h>
#include <stdlib.h>
#include <new>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#endif

namespace ipmi {
// Only for ordinary task-context data, never an ISR, DMA buffer, or a buffer
// passed to a flash driver. Do not change the SDK's global allocation policy.
enum class RamLocation { Unavailable, Internal, Psram };
inline const char *ramLocationName(RamLocation location) {
    switch(location){
        case RamLocation::Internal:return "internal";
        case RamLocation::Psram:return "psram";
        default:return "unavailable";
    }
}
struct TaskRamAllocator {
    static void *external(size_t size) {
#if defined(ARDUINO_ARCH_ESP32)
        if(heap_caps_get_total_size(MALLOC_CAP_SPIRAM)==0)return nullptr;
        return heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#else
        (void)size;return nullptr;
#endif
    }
    static void *internal(size_t size) {
#if defined(ARDUINO_ARCH_ESP32)
        return heap_caps_malloc(size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
#else
        return malloc(size);
#endif
    }
    static void release(void *ptr) {
#if defined(ARDUINO_ARCH_ESP32)
        heap_caps_free(ptr);
#else
        free(ptr);
#endif
    }
};
// Own a single constructed object, lazily allocated after Arduino initialises
// PSRAM. No duplicate static fallback object consumes internal .bss/.data.
template<class T,class Allocator=TaskRamAllocator>
class PreferredObject {
    T *object=nullptr;
    RamLocation location_=RamLocation::Unavailable;
public:
    PreferredObject()=default;
    PreferredObject(const PreferredObject&)=delete;
    PreferredObject& operator=(const PreferredObject&)=delete;
    ~PreferredObject(){reset();}
    T *ensure(){
        if(object)return object;
        void *raw=Allocator::external(sizeof(T));
        if(raw)location_=RamLocation::Psram;
        else {
            raw=Allocator::internal(sizeof(T));
            if(raw)location_=RamLocation::Internal;
        }
        if(raw)object=new(raw) T{};
        return object;
    }
    void reset(){
        if(object){object->~T();Allocator::release(object);}
        object=nullptr;location_=RamLocation::Unavailable;
    }
    T *get() const{return object;}
    RamLocation location() const{return location_;}
    size_t bytes() const{return object?sizeof(T):0;}
};
}
