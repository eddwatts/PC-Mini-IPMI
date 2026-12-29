#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../MiniIPMIMatter/PinSettings.h"
using namespace ipmi;
int main() {
    auto zero=preset(BoardProfile::Zero),mini=preset(BoardProfile::SuperMini),custom=preset(BoardProfile::Custom);
    assert(!validatePins(zero) && zero.rgb==21);
    assert(!validatePins(mini) && mini.rgb==48);
    assert(!validatePins(custom));
    for(unsigned p:{0U,3U,19U,20U,22U,25U,26U,32U,33U,37U,43U,44U,45U,46U,49U,255U}) {
        custom.power=p;assert(validatePins(custom));
    }
    custom=preset(BoardProfile::Custom);custom.power=38;custom.reset=47;custom.hdd=48;custom.rgb=21;
    assert(!validatePins(custom));
    assert(pinMaskLow(38)==0 && pinMaskHigh(38)==64);
    assert(pinMaskLow(4)==16 && pinMaskHigh(4)==0);
    assert(pinMaskHigh(48)==65536);
    assert(pinMaskHigh(255)==0);
    zero.reset=zero.power;assert(validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.rgb=zero.hdd;assert(validatePins(zero));
    zero.rgbEnabled=0;assert(validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.brightness=65;assert(!validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.magic=0;assert(validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.casePower=10;assert(validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.casePled=9;assert(!validatePins(zero));
    zero.casePled=8;assert(validatePins(zero));
    zero.casePled=1;assert(!validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.profile=4;assert(validatePins(zero));
    zero=preset(BoardProfile::Zero);zero.rgbOrder=2;assert(validatePins(zero));
    auto pcb=preset(BoardProfile::RevMN);assert(!validatePins(pcb));
    assert(pcb.profile==3 && pcb.casePled==9 && pcb.casePower==11 && pcb.rgb==21);
    pcb.casePower=9;assert(validatePins(pcb));pcb.casePower=10;assert(validatePins(pcb));
    pcb.casePower=0;assert(!validatePins(pcb));pcb.casePower=12;assert(!validatePins(pcb));
    pcb.casePower=38;assert(validatePins(pcb));pcb.profile=2;assert(!validatePins(pcb));
    uint8_t parsed=99;
    for(const char *bad:{"","-1","256","9999999999","5x"," 4","4.0","+5"})assert(!parseSetting(bad,parsed));
    assert(parseSetting("48",parsed) && parsed==48);
    assert(parseSetting("0",parsed) && parsed==0);
    puts("PASS: GPIO reservations, conflicts, profiles, corrupt records, strict parsing, both GPIO banks");
}
