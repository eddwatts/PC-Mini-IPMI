#include <cassert>
#include "../MiniIPMIMatter/CasePowerButton.h"
using ipmi::CasePowerButton;
using ipmi::CaseButtonEvent;
static CaseButtonEvent step(CasePowerButton &b,bool down,bool locked,bool on,
                            uint32_t ms,bool safety=false,bool busy=false) {
    return b.poll(down,locked,on,safety,busy,ms);
}
int main() {
    CasePowerButton b;
    // Boot: don't replay already-held press.
    assert(step(b,false,false,false,100)==CaseButtonEvent::None);
    assert(step(b,true,false,false,103)==CaseButtonEvent::None);
    assert(step(b,false,false,false,110)==CaseButtonEvent::None);
    assert(step(b,true,false,false,120)==CaseButtonEvent::None);
    assert(step(b,true,false,false,150)==CaseButtonEvent::Forward);
    assert(!b.shutdownHold()); // started with the PC OFF
    assert(step(b,true,false,true,9000)==CaseButtonEvent::None); // long hold
    assert(step(b,false,false,true,9040)==CaseButtonEvent::None);
    assert(step(b,false,false,true,9070)==CaseButtonEvent::Release);
    assert(!b.forwarding());
    // Locked and OFF: no start. Unlocking mid-hold does not replay the press.
    assert(step(b,true,true,false,9100)==CaseButtonEvent::None);
    assert(step(b,true,true,false,9130)==CaseButtonEvent::None);
    assert(step(b,true,false,false,9150)==CaseButtonEvent::None);
    assert(step(b,false,false,false,9200)==CaseButtonEvent::None);
    assert(step(b,false,false,false,9230)==CaseButtonEvent::None);
    assert(step(b,true,false,false,9270)==CaseButtonEvent::None);
    assert(step(b,true,false,false,9300)==CaseButtonEvent::Forward);
    // Lock engages while the press was an OFF->ON action: cancel its hold.
    assert(step(b,true,true,true,9330)==CaseButtonEvent::Release);
    assert(step(b,true,false,true,9400)==CaseButtonEvent::None);
    assert(step(b,false,false,true,9440)==CaseButtonEvent::None);
    assert(step(b,false,false,true,9470)==CaseButtonEvent::None);
    // Locked but PC confirmed ON: physical shutdown must always work.
    assert(step(b,true,true,true,9500)==CaseButtonEvent::None);
    assert(step(b,true,true,true,9530)==CaseButtonEvent::Forward);
    assert(b.shutdownHold());
    assert(step(b,true,true,true,12500)==CaseButtonEvent::None);
    assert(step(b,true,true,false,16000)==CaseButtonEvent::None); // PLED went off
    assert(b.forwarding()); // hold stays on for forced power-off
    assert(step(b,false,true,false,16040)==CaseButtonEvent::None);
    assert(step(b,false,true,false,16070)==CaseButtonEvent::Release);
    // Lock engages DURING an existing shutdown hold: still allow shutoff.
    assert(step(b,true,false,true,16100)==CaseButtonEvent::None);
    assert(step(b,true,false,true,16130)==CaseButtonEvent::Forward);
    assert(step(b,true,true,true,17000)==CaseButtonEvent::None);
    assert(step(b,true,true,false,20000)==CaseButtonEvent::None);
    assert(b.forwarding());
    assert(step(b,false,true,false,20050)==CaseButtonEvent::None);
    assert(step(b,false,true,false,20080)==CaseButtonEvent::Release);
    // Locked, unknown/transition/sleep counts as not confirmed ON.
    assert(step(b,true,true,false,20100)==CaseButtonEvent::None);
    assert(step(b,true,true,false,20130)==CaseButtonEvent::None);
    assert(!b.forwarding());
    assert(step(b,false,true,false,20160)==CaseButtonEvent::None);
    assert(step(b,false,true,false,20190)==CaseButtonEvent::None);
    // Firmware maintenance cancels even a shutdown hold.
    assert(step(b,true,true,true,20230)==CaseButtonEvent::None);
    assert(step(b,true,true,true,20260)==CaseButtonEvent::Forward);
    assert(step(b,true,true,true,20270,true)==CaseButtonEvent::Release);
    assert(step(b,true,true,true,20280)==CaseButtonEvent::None);
    assert(step(b,false,true,true,20300)==CaseButtonEvent::None);
    assert(step(b,false,true,true,20330)==CaseButtonEvent::None);
    // Another output owns the GPIO: skip physical press until released.
    assert(step(b,true,false,true,20360,false,true)==CaseButtonEvent::None);
    assert(step(b,true,false,true,20390,false,true)==CaseButtonEvent::None);
    assert(step(b,true,false,true,20410,false,false)==CaseButtonEvent::None);
    assert(step(b,false,false,true,20440)==CaseButtonEvent::None);
    assert(step(b,false,false,true,20470)==CaseButtonEvent::None);
    // Boot with case switch down: require a release and new press.
    CasePowerButton startup;
    assert(step(startup,true,true,true,1000)==CaseButtonEvent::None);
    assert(step(startup,true,true,true,2000)==CaseButtonEvent::None);
    assert(step(startup,false,true,true,2010)==CaseButtonEvent::None);
    assert(step(startup,false,true,true,2040)==CaseButtonEvent::None);
    assert(step(startup,true,true,true,2050)==CaseButtonEvent::None);
    assert(step(startup,true,true,true,2080)==CaseButtonEvent::Forward);
    // millis() wrap-around.
    CasePowerButton wrap;
    assert(step(wrap,false,true,true,0xfffffff0u)==CaseButtonEvent::None);
    assert(step(wrap,true,true,true,0xfffffff5u)==CaseButtonEvent::None);
    assert(step(wrap,true,true,true,0x00000013u)==CaseButtonEvent::Forward);
    return 0;
}
