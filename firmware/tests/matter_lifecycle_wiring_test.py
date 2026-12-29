from pathlib import Path
root=Path(__file__).resolve().parents[1]/'MiniIPMIMatter'
ino=(root/'MiniIPMIMatter.ino').read_text()
control=(root/'MatterControl.h').read_text()
network=(root/'NetworkStartup.h').read_text()
life=(root/'MatterLifecycle.h').read_text()
setup=ino[ino.index('void setup() {'):ino.index('void loop() {')]
assert setup.index('loadMatterBoot();')<setup.index('startNormalNetwork()')<setup.index('if(!matterBootPending()) {')<setup.index('btMemRelease(BT_MODE_BLE)')<setup.index('setupWeb();')
assert 'setupMatter();' not in setup+network
assert 'if(webStarted && (setupActive || WiFi.status()==WL_CONNECTED))server.handleClient();' in ino
assert 'Matter.selectNetwork(MATTER_NETWORK_WIFI,!useBle)' in control
assert control.index('Matter.setSetupPasscode')<control.index('matterPower.begin')<control.index('Matter.begin();')
assert 'MATTER_COMMISSIONING_COMPLETE' in control
assert 'GetFailSafeContext().IsFailSafeFullyDisarmed()' in control
assert 'actual!=expected' in control
assert 'matterOperational.load() && matterFabricConfirmed.load() && ENABLE_POWER_CONTROL' in control
assert 'Matter.waitForNetwork(0)' in life
assert 'if(matterInPairingBoot())' in life
assert 'if(!matterFabricConfirmed.load())return;' in life
assert 'traceMatterEvent(event);' in control
assert 'startMatterTrace();' in control
assert 'pollMatterTrace(millis());' in ino
assert 'matterSettleRemainingMs(now)' in life
assert life.index('if(matterFabricLost.exchange(false))')<life.index('if(matterFinishPending)')
settle=life[life.index('if(matterSettling) {'):life.index('if(matterOperational.load())return;')]
assert 'setupWeb();' in settle and 'scheduleMatterRestart();' not in settle
assert 'matterBootIntent=ipmi::MatterIntent::Enabled;' in settle
assert 'matterWebHasHeadroom' in settle
print('PASS: actual sketch boot guards, web-only BLE release, confirmed fabric gate and Wi-Fi-only transport wiring')
