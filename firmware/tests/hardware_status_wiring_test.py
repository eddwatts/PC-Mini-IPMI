from pathlib import Path
root=Path(__file__).resolve().parents[1]
ino=(root/'MiniIPMIMatter/MiniIPMIMatter.ino').read_text()
handler=(root/'MiniIPMIMatter/HardwareStatusWeb.h').read_text()
boot=ino.split('void setup() {',1)[1].split('void loop()',1)[0]
assert boot.index('loadPinSettings();')<boot.index('loadThermalSettings();')<boot.index('pinMode(pinConfig.casePower,INPUT_PULLUP)')
led=boot.split('if(pinConfig.casePled) {',1)[1].split('}',1)[0]
assert led.index('GPIO_OUT_W1TC_REG')<led.index('pinMode(pinConfig.casePled,OUTPUT)')
assert led.index('GPIO_OUT1_W1TC_REG')<led.index('pinMode(pinConfig.casePled,OUTPUT)')
assert 'server.on("/api/hardware",HTTP_GET,sendHardwareStatus);' in ino
assert 'if(!authorised())return;' in handler
assert not any(x in handler for x in ('digitalWrite(', 'pinMode(', 'analogRead(', 'REG_WRITE(', 'prefs.'))
print("PASS: read-only authenticated GET and safe persisted case LED/switch boot ordering")
