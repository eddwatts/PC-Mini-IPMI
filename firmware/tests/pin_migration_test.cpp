#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "../MiniIPMIMatter/PinSettings.h"
int main(){
 using namespace ipmi;
 LegacyPinSettings old;old.profile=2;old.power=38;old.reset=47;old.pled=4;old.hdd=48;old.rgb=21;old.brightness=32;old.rgbOrder=1;
 PinSettings decoded;assert(!decodePinRecord(&old,sizeof(old),decoded));
 assert(decoded.profile==2&&decoded.power==38&&decoded.reset==47&&decoded.pled==4&&decoded.hdd==48&&decoded.rgb==21&&decoded.brightness==32&&decoded.rgbOrder==1);
 assert(decoded.externalOffBrightness==2);
 PreviousPinSettings v2;v2.profile=2;v2.externalRgbEnabled=1;v2.externalBrightness=47;v2.externalRgbOrder=1;assert(!decodePinRecord(&v2,sizeof(v2),decoded));assert(decoded.externalBrightness==47&&decoded.externalOffBrightness==2&&decoded.externalRgbEnabled==1);
 assert(decoded.externalRgb==8&&decoded.externalRgbEnabled&&decoded.externalBrightness==47&&decoded.externalRgbOrder==1);
 decoded.externalRgbEnabled=1;decoded.externalRgb=42;decoded.externalBrightness=32;decoded.externalRgbOrder=1;
 PinSettings roundTrip;assert(!decodePinRecord(&decoded,sizeof(decoded),roundTrip));assert(!memcmp(&decoded,&roundTrip,sizeof(decoded)));
 auto bad=old;bad.reserved[0]=1;assert(decodePinRecord(&bad,sizeof(bad),roundTrip));bad=old;bad.magic=0;assert(decodePinRecord(&bad,sizeof(bad),roundTrip));bad=old;bad.rgbEnabled=2;assert(!decodePinRecord(&bad,sizeof(bad),roundTrip));
 assert(decodePinRecord(&decoded,sizeof(decoded)-1,roundTrip));
 for(unsigned p:{0U,3U,19U,20U,26U,45U,46U,49U}){auto s=decoded;s.externalRgb=p;assert(validatePins(s));}
 auto s=preset(BoardProfile::Zero);s.externalRgbEnabled=1;for(unsigned p:{4U,5U,6U,7U,21U}){s.externalRgb=p;assert(validatePins(s));}
 s=preset(BoardProfile::Custom);s.externalRgbEnabled=1;s.externalRgb=s.rgb;s.rgbEnabled=0;assert(validatePins(s));
 s=preset(BoardProfile::Zero);s.power=8;assert(validatePins(s));s.externalRgbEnabled=1;assert(validatePins(s));
 s=preset(BoardProfile::Zero);s.externalBrightness=65;assert(validatePins(s));s=preset(BoardProfile::Zero);s.externalRgbOrder=2;assert(validatePins(s));s=preset(BoardProfile::Zero);s.externalRgbEnabled=2;assert(!validatePins(s));
 Preview6PinSettings v3;v3.casePled=0;v3.externalBrightness=24;
 assert(!decodePinRecord(&v3,sizeof(v3),decoded));
 assert(decoded.casePled==0&&decoded.casePower==11&&decoded.externalBrightness==24&&decoded.profile==0);
 v3.profile=2;v3.power=11;assert(!decodePinRecord(&v3,sizeof(v3),decoded));
 assert(decoded.power==11&&decoded.casePower==0&&decoded.profile==2);
 v3.reserved[0]=1;assert(decodePinRecord(&v3,sizeof(v3),decoded));
 puts("PASS: old pin record migration retains assignments/brightness/order, legacy enable flags ignored, new record round-trip, reserved pins/conflicts and bounds");
}
