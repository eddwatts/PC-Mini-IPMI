#pragma once
#include <Matter.h>
#include "FeedbackPolicy.h"
// Reject controller writes BEFORE the RGB base class sees them: the pinned SDK
// mutates its cached hue/saturation before calling user onChange callbacks.
// Only CHIP-task publication may update this informational endpoint.
class StatusLightEndpoint : public MatterColorLight {
    bool publishing=false;
public:
    bool attributeChangeCB(uint16_t endpoint,uint32_t cluster,uint32_t attribute,
                           esp_matter_attr_val_t *value) override {
        if(!ipmi::statusLightWriteAllowed(publishing))return false;
        return MatterColorLight::attributeChangeCB(endpoint,cluster,attribute,value);
    }
    bool publish(ipmi::FeedbackColor color) {
        publishing=true;
        bool onOk=setOnOff(true);
        bool colorOk=setColorRGB({color.r,color.g,color.b});
        publishing=false;
        return onOk && colorOk;
    }
};
