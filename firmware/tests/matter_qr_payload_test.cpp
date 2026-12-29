#include <cassert>
#include <cstdio>
#include <cstring>
#include "MatterQrPayload.h"
int main(){
    char out[23],fromUrl[23];
    ipmi::MatterQrId id{};
    // Independently derived from the Matter standard field offsets and
    // Base38 groups, same PIN/discriminator, differing transport bits.
    ipmi::matterQrPayload({0xfff1,0x8001},{20202021,3840},false,out);
    assert(!strcmp(out,"MT:-24J0AFN00KA0648G00"));
    assert(ipmi::matterQrReadId(out,id)&&id.vid==0xfff1&&id.pid==0x8001);
    assert(ipmi::matterQrFromUrl("https://example.invalid/?data=MT%3A-24J0AFN00KA0648G00",fromUrl));
    assert(!strcmp(out,fromUrl));
    ipmi::matterQrPayload({0xfff1,0x8001},{20202021,3840},true,out);
    assert(!strcmp(out,"MT:-24J0GSY00KA0648G00"));
    // Official connectedhomeip parser fixture encodes VID=12 PID=1.
    assert(ipmi::matterQrReadId("MT:M5L90MP500K64J00000",id)&&id.vid==12&&id.pid==1);
    assert(!ipmi::matterQrFromUrl("https://example.invalid/?data=MT%3AINVALID",fromUrl));
    assert(!ipmi::matterQrFromUrl("MT:-24J0AFN00KA0648G0!",fromUrl));
    puts("PASS: standard fixed-size Matter QR payload, network/ BLE flags, ID extraction and SDK URL decoding");
}
