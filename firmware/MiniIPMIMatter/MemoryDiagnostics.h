#pragma once
#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>

// This reflects the running application's image, not the whole 4 MiB
// flash or unrelated partition contents. Cache once at boot, not every poll.
static unsigned firmwareImageBytes=0,firmwareSlotBytes=0;
inline void cacheFirmwareUsage(const esp_partition_t *running) {
    firmwareImageBytes=firmwareSlotBytes=0;
    if(!running)return;
    firmwareSlotBytes=running->size;
    esp_partition_pos_t pos{};pos.offset=running->address;pos.size=running->size;
    esp_image_metadata_t metadata{};
    if(esp_image_get_metadata(&pos,&metadata)==ESP_OK && metadata.image_len<=pos.size)
        firmwareImageBytes=metadata.image_len;
}
const char *historyRamLocation();
unsigned historyRamBytes();

inline void printMemoryDiagnostic() {
    Serial.printf("MEM_INTERNAL: total=%u free=%u min=%u largest=%u\n",
        unsigned(ESP.getHeapSize()),unsigned(ESP.getFreeHeap()),
        unsigned(ESP.getMinFreeHeap()),unsigned(ESP.getMaxAllocHeap()));
    Serial.printf("MEM_PSRAM: total=%u free=%u min=%u largest=%u\n",
        unsigned(ESP.getPsramSize()),unsigned(ESP.getFreePsram()),
        unsigned(ESP.getMinFreePsram()),unsigned(ESP.getMaxAllocPsram()));
    Serial.printf("MEM_HISTORY: location=%s bytes=%u\n",historyRamLocation(),historyRamBytes());
    Serial.printf("MEM_FIRMWARE: image=%u slot=%u spare=%u\n",
        firmwareImageBytes,firmwareSlotBytes,
        firmwareImageBytes?firmwareSlotBytes-firmwareImageBytes:0);
}
inline void appendMemoryJson(String &out) {
    // All values are integers or a fixed location name. Use one bounded
    // stack formatter rather than many temporary heap-allocated Strings.
    char buf[480];
    const int n=snprintf(buf,sizeof(buf),
        ",\"heap_free\":%u,\"heap_largest\":%u,\"heap_total\":%u,\"heap_min\":%u"
        ",\"flash_bytes\":%u,\"psram_bytes\":%u,\"psram_free\":%u,\"psram_min\":%u,\"psram_largest\":%u"
        ",\"history_ram\":\"%s\",\"history_ram_bytes\":%u,\"firmware_used\":%u,\"firmware_slot\":%u",
        unsigned(ESP.getFreeHeap()),unsigned(ESP.getMaxAllocHeap()),
        unsigned(ESP.getHeapSize()),unsigned(ESP.getMinFreeHeap()),
        unsigned(ESP.getFlashChipSize()),unsigned(ESP.getPsramSize()),
        unsigned(ESP.getFreePsram()),unsigned(ESP.getMinFreePsram()),unsigned(ESP.getMaxAllocPsram()),
        historyRamLocation(),historyRamBytes(),firmwareImageBytes,firmwareSlotBytes);
    if(n>0 && size_t(n)<sizeof(buf))out+=buf;
}
