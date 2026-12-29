#include <cassert>
#include <string>
#include <cstdio>
#include "MemoryDiagnostics.h"
MemoryFakeEsp ESP;
MemoryFakeSerial Serial;
unsigned calls=0;
bool metadataOK=true;
uint32_t imageSize=1990000;
const char *historyRamLocation(){return ESP.external?"psram":"internal";}
unsigned historyRamBytes(){return 4168;}
int esp_image_get_metadata(const esp_partition_pos_t *pos,esp_image_metadata_t *meta){
    assert(pos->offset==0x10000 && pos->size==0x3e0000);
    ++calls;meta->image_len=imageSize;return metadataOK?ESP_OK:1;
}
int main(){
    esp_partition_t running{0x10000,0x3e0000};
    cacheFirmwareUsage(&running);
    String json="{\"status\":true";appendMemoryJson(json);json+="}";
    assert(json.find("\"heap_free\":130592")!=String::npos);
    assert(json.find("\"heap_min\":59664")!=String::npos);
    assert(json.find("\"psram_bytes\":2097152")!=String::npos);
    assert(json.find("\"psram_free\":1800000")!=String::npos);
    assert(json.find("\"history_ram\":\"psram\"")!=String::npos);
    assert(json.find("\"firmware_used\":1990000")!=String::npos);
    assert(json.find("\"firmware_slot\":4063232")!=String::npos);
    printMemoryDiagnostic();
    assert(Serial.text.find("MEM_INTERNAL: total=330000 free=130592 min=59664 largest=32756")!=String::npos);
    assert(Serial.text.find("MEM_PSRAM: total=2097152 free=1800000 min=1700000 largest=1600000")!=String::npos);
    assert(Serial.text.find("MEM_HISTORY: location=psram bytes=4168")!=String::npos);
    assert(Serial.text.find("MEM_FIRMWARE: image=1990000 slot=4063232 spare=2073232")!=String::npos);
    // Live stats may change without rescanning the running image.
    ESP.external=false;json="{";appendMemoryJson(json);
    assert(json.find("\"psram_bytes\":0")!=String::npos && json.find("\"psram_largest\":0")!=String::npos);
    assert(json.find("\"history_ram\":\"internal\"")!=String::npos && calls==1);
    metadataOK=false;cacheFirmwareUsage(&running);assert(firmwareImageBytes==0&&firmwareSlotBytes==4063232);
    metadataOK=true;imageSize=4100000;cacheFirmwareUsage(&running);assert(firmwareImageBytes==0);
    cacheFirmwareUsage(nullptr);assert(firmwareSlotBytes==0&&firmwareImageBytes==0);
    puts("PASS: separate internal/PSRAM metrics, no-PSRAM, cached partition image length, invalid metadata and serial/API fields");
}
