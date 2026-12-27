#include <cassert>
#include "../MiniIPMIMatter/ThermalProtection.h"
int main(){
    using namespace ipmi;
    PinSettings p=preset(BoardProfile::Zero);
    assert(validatePins(p)==nullptr);
    p.power=10;assert(validatePins(p));
    p=preset(BoardProfile::Zero);p.reset=10;assert(validatePins(p));
    p=preset(BoardProfile::Zero);p.rgb=10;assert(validatePins(p));
    p=preset(BoardProfile::Zero);p.externalRgb=10;assert(validatePins(p));
    p=preset(BoardProfile::Zero);p.casePled=10;assert(validatePins(p));
    p=preset(BoardProfile::Zero);
    ThermalSettings t;
    t.options=0;t.sensorTypeA=THERMISTOR_B3950;t.gpioA=10;
    assert(thermalSettingsError(t,p));
    t.gpioA=1;t.sensorTypeB=THERMISTOR_104GT2;t.gpioB=10;
    assert(thermalSettingsError(t,p));
    t.gpioB=2;assert(thermalSettingsError(t,p)==nullptr);
}
