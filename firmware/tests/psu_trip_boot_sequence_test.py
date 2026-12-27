"""Source-order regression for the specific Arduino-ESP32 3.x PSU trip boot bug.
Not a substitute for compiling/flashing and electrically testing the ESP32 board.
"""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
text=(r/'MiniIPMIMatter/ThermalRuntime.h').read_text()
ino=(r/'MiniIPMIMatter/MiniIPMIMatter.ino').read_text()
helper=re.search(r'inline void initialisePsuTripOutput\(\)\s*\{(.*?)\n\}',text,re.S)
assert helper, 'Missing PSU trip startup helper'
body=helper.group(1)
for fragment in ('REG_WRITE(GPIO_OUT_W1TS_REG,mask)','REG_WRITE(GPIO_OUT_W1TC_REG,mask)','pinMode(PSU_TRIP_GPIO,OUTPUT)','applyPsuTrip()'):
    assert fragment in body, fragment
assert body.index('REG_WRITE(GPIO_OUT_W1TS_REG,mask)') < body.index('pinMode(PSU_TRIP_GPIO,OUTPUT)') < body.index('applyPsuTrip()')
assert body.index('REG_WRITE(GPIO_OUT_W1TC_REG,mask)') < body.index('pinMode(PSU_TRIP_GPIO,OUTPUT)')
setup=re.search(r'void setup\(\)\s*\{(.*?)(?:\n\}\nvoid loop\(\))',ino,re.S)
assert setup
boot=setup.group(1)
assert boot.index('loadThermalSettings();') < boot.index('initialisePsuTripOutput();') < boot.index('loadStatusColours();')
assert 'applyPsuTrip();\n    pinMode(PSU_TRIP_GPIO,OUTPUT);' not in boot
print('PASS: NVS before trip restore; GPIO output latch primed before output enabled; post-enable reassertion')
