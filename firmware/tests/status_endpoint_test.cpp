#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../MiniIPMIMatter/StatusLightEndpoint.h"
int main() {
    StatusLightEndpoint endpoint;esp_matter_attr_val_t value;
    for(uint32_t cluster:{6U,8U,0x300U,3U})
        for(uint32_t attribute:{0U,1U,3U,4U,8U,15U})assert(!endpoint.attributeChangeCB(6,cluster,attribute,&value));
    assert(endpoint.baseCalls==0); // Rejected before SDK cache mutation.
    assert(endpoint.publish({0,255,0}));assert(endpoint.on && endpoint.rgb.g==255);
    const auto calls=endpoint.baseCalls;
    assert(!endpoint.attributeChangeCB(6,0x300,0,&value));assert(endpoint.baseCalls==calls);
    endpoint.failPublication=true;assert(!endpoint.publish({255,0,0}));
    assert(!endpoint.attributeChangeCB(6,6,0,&value));
    endpoint.failPublication=false;assert(endpoint.publish({255,100,0}));assert(endpoint.rgb.r==255 && endpoint.rgb.g==100);
    puts("PASS: actual indicator wrapper rejects every external attribute before SDK cache writes and restores its guard after publication/failure");
}
