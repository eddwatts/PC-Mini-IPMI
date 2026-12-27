"""Compile the actual PSU trip startup helper into a mocked GPIO model.
Checks that a simulated GPIO becomes HIGH immediately when output is enabled
for both persisted manual and thermal latches, and LOW when neither applies.
This is not an ESP32 hardware integration test.
"""
from pathlib import Path
import subprocess, re, tempfile
root=Path(__file__).resolve().parents[1]
text=(root/'MiniIPMIMatter/ThermalRuntime.h').read_text()
match=re.search(r'inline void initialisePsuTripOutput\(\)\s*\{.*?\n\}',text,re.S)
assert match
helper=match.group(0)
cpp='''#include <cassert>
#include <cstdint>
constexpr uint8_t PSU_TRIP_GPIO=10;
constexpr int HIGH=1, LOW=0, OUTPUT=2;
constexpr int GPIO_OUT_W1TS_REG=1, GPIO_OUT_W1TC_REG=2;
static bool manualPcLocked=false, thermalLatched=false, psuTripStorageFailed=false;
static bool outputEnabled=false, outputLatch=false, padLevel=false;
static int writesBeforeEnable=0;
static bool psuTripRequested(){return manualPcLocked||thermalLatched||psuTripStorageFailed;}
static void REG_WRITE(int reg, uint32_t mask){assert(!outputEnabled);assert(mask==(1u << 10));outputLatch=(reg==GPIO_OUT_W1TS_REG);++writesBeforeEnable;}
static void pinMode(int pin,int mode){assert(pin==10&&mode==OUTPUT);assert(writesBeforeEnable==1);outputEnabled=true;padLevel=outputLatch;}
static void digitalWrite(int pin,int value){assert(pin==10);if(outputEnabled){outputLatch=(value==HIGH);padLevel=outputLatch;}}
static void applyPsuTrip(){digitalWrite(PSU_TRIP_GPIO,psuTripRequested()?HIGH:LOW);}
'''+helper+'''
static void check(bool ml,bool tl,bool failed,bool expected){
 manualPcLocked=ml;thermalLatched=tl;psuTripStorageFailed=failed;
 outputEnabled=outputLatch=padLevel=false;writesBeforeEnable=0;
 initialisePsuTripOutput();
 assert(outputEnabled && writesBeforeEnable==1 && padLevel==expected);
}
int main(){
 check(false,false,false,false); // normal restart
 check(true,false,false,true); // persisted manual lock
 check(false,true,false,true); // persisted thermal latch
 check(true,true,false,true); // independent locks
 check(false,false,true,true); // NVS read failed: protective assert
}
'''
with tempfile.TemporaryDirectory() as d:
    src=Path(d)/'test.cpp'; binary=Path(d)/'test';src.write_text(cpp)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(src),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('PASS: GPIO10 startup output model with normal/manual/thermal/NVS-failure states')
