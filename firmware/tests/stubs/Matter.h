#pragma once
#include <stdint.h>
struct esp_matter_attr_val_t {unsigned value=0;};
struct espRgbColor_t {uint8_t r,g,b;};
class MatterColorLight {
public:
    unsigned baseCalls=0;
    bool failPublication=false,on=false;
    espRgbColor_t rgb={0,0,0};
    virtual ~MatterColorLight()=default;
    virtual bool attributeChangeCB(uint16_t,uint32_t,uint32_t,esp_matter_attr_val_t *) {
        ++baseCalls;return true;
    }
    bool setOnOff(bool value) {
        esp_matter_attr_val_t attr;
        if(!attributeChangeCB(6,6,0,&attr) || failPublication)return false;
        on=value;return true;
    }
    bool setColorRGB(espRgbColor_t value) {
        esp_matter_attr_val_t attr;
        if(!attributeChangeCB(6,0x300,0,&attr) || failPublication)return false;
        rgb=value;return true;
    }
};
