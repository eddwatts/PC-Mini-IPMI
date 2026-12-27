#include <cassert>
#include <cstdio>
#include "../MiniIPMIMatter/CasePledIndicator.h"
int main(){
 using namespace ipmi;
 assert(ordinaryCaseLedOn(true,true,false,0));
 assert(!ordinaryCaseLedOn(true,false,false,0));
 assert(!ordinaryCaseLedOn(false,true,false,0));
 assert(ordinaryCaseLedOn(true,false,true,0));
 assert(!ordinaryCaseLedOn(true,true,true,540));
 assert(ordinaryCaseLedOn(true,false,true,720));
 assert(!ordinaryCaseLedOn(true,false,true,GPU_FAULT_CYCLE_UNITS*GPU_FAULT_DOT_MS-180));
 assert(ordinaryCaseLedOn(true,false,true,GPU_FAULT_CYCLE_UNITS*GPU_FAULT_DOT_MS));
 puts("PASS: 2-wire case LED normally mirrors PLED; thermal lockout Morse overrides");
}
