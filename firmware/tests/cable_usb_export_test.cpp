#include "../MiniIPMIMatter/CableTelemetry.h"
#include <cassert>
int main(){
 ipmi::ThermalProbe probe{};
 assert(ipmi::cableTenths(probe,true)==-1);
 probe.state=ipmi::ProbeState::Active;probe.tempC=37.45f;
 assert(ipmi::cableTenths(probe,true)==375);
 assert(ipmi::cableTenths(probe,false)==-1);
 probe.tempC=NAN;assert(ipmi::cableTenths(probe,true)==-1);
 probe.tempC=-2.0f;assert(ipmi::cableTenths(probe,true)==-1);
 probe.state=ipmi::ProbeState::Fault;probe.tempC=55.0f;
 assert(ipmi::cableTenths(probe,true)==-2);
}
