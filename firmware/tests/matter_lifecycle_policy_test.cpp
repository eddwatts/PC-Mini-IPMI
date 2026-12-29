#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "MatterLifecyclePolicy.h"
using namespace ipmi;
int main(){
    char code[12];
    assert(matterManualCode({20202021,0xf00},code));
    assert(!strcmp(code,"34970112332")); // CHIP public test vector, not a shipped PIN.
    assert(matterManualCode({1,0},code) && strlen(code)==11);
    assert(matterManualCode({99999998,4095},code) && strlen(code)==11);
    assert(!matterManualCode({0,1},code));
    assert(!matterManualCode({11111111,1},code));
    assert(!matterManualCode({12345678,1},code));
    assert(!matterManualCode({87654321,1},code));
    assert(!matterManualCode({20202021,4096},code));
    for(unsigned d=0;d<4096;d+=7) {
        const uint32_t pin=48290000+d;
        assert(matterManualCode({pin,uint16_t(d)},code));
        // Decode the three numeric chunks, ensuring the PIN and short
        // discriminator are not accidentally truncated or transposed.
        const unsigned a=unsigned(code[0]-'0');
        const unsigned b=std::stoul(std::string(code+1,5));
        const unsigned c=std::stoul(std::string(code+6,4));
        assert((a<<2 | b>>14)==d>>8);
        assert((c<<14 | (b&0x3fff))==pin);
        assert(code[10]=='0'+matterCheckDigit(code,10));
    }
    MatterPairPreview p;
    assert(!p.valid(0));
    p.prepare({20202021,0xf00},UINT32_MAX-100);
    assert(p.matches("34970112332",50));
    assert(!p.matches("34970112331",50));
    assert(!p.matches("34970112332",UINT32_MAX-100+MATTER_PAIR_WINDOW_MS));
    p.clear();assert(!p.valid(0));
    assert(validMatterRecord(matterRecord(MatterIntent::Disabled)));
    assert(consumeMatterBoot(matterRecord(MatterIntent::Disabled),false)==MatterIntent::Disabled);
    assert(consumeMatterBoot(matterRecord(MatterIntent::Enabled),false)==MatterIntent::Enabled);
    for(auto intent:{MatterIntent::PairWifi,MatterIntent::PairBle}){
        auto r=matterRecord(intent,{20202021,0xf00});
        assert(validMatterRecord(r));
        assert(consumeMatterBoot(r,false)==MatterIntent::Disabled);
        assert(consumeMatterBoot(r,true)==intent);
        r.passcode=0;assert(!validMatterRecord(r));
        assert(consumeMatterBoot(r,true)==MatterIntent::Disabled);
    }
    assert(!matterExpired(298999,0));assert(matterExpired(300000,0));
    assert(!matterExpired(UINT32_MAX-200+299999,UINT32_MAX-200));
    assert(matterExpired(UINT32_MAX-200+300000,UINT32_MAX-200));
    assert(matterSettleRemaining(0,0)==60000U);
    assert(matterSettleRemaining(59999,0)==1U);
    assert(matterSettleRemaining(60000,0)==0U);
    assert(matterSettleRemaining(UINT32_MAX-200+59999,UINT32_MAX-200)==1U);
    assert(matterSettleRemaining(UINT32_MAX-200+60000,UINT32_MAX-200)==0U);
    assert(!matterWebHasHeadroom(32767,30708));
    assert(!matterWebHasHeadroom(94656,12287));
    assert(matterWebHasHeadroom(32768,12288));
    puts("PASS: independent Matter manual code vector, PIN bounds, short discriminator, preview expiry and one-shot consumption");
}
