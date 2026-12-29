'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(__dirname+'/../web/Dashboard.html','utf8');
const code=html.split('<script>')[1].split('</script>')[0];
function makeContext(demo){
  const nodes=new Map();
  function node(id){if(!nodes.has(id))nodes.set(id,{textContent:'',innerHTML:'',style:{},attributes:{},disabled:true,dataset:{},setAttribute(k,v){this.attributes[k]=v},addEventListener(){},replaceChildren(){},append(){}});return nodes.get(id)}
  const buttons=['on','shutdown','reset','forceoff'].map(action=>{const b=node(action);b.dataset.action=action;return b});
  const context=vm.createContext({document:{getElementById:node,querySelectorAll:()=>buttons,createElement:()=>node(Symbol())},location:{search:demo?'?demo=1':'',reload(){}},URLSearchParams,Date,Math,Number,String,FormData:class{},confirm:()=>false,setTimeout(){},fetch:async()=>{throw Error('No hardware in test')}});
  vm.runInContext(code.replace(/tick\(\);\s*$/, ''),context);
  return{context,node,buttons,run:s=>vm.runInContext(s,context)};
}
const demo=makeContext(true);demo.run('render(simulated())');assert(demo.buttons.every(b=>b.disabled));assert(demo.node('update-button').disabled);assert.equal(demo.node('status-light').textContent,'Fresh PC telemetry');assert.equal(demo.node('status-light').style.color,'rgb(0,255,0)');
const live=makeContext(false);
for(const rgb of [[0,255,0],[255,100,0],[0,0,255],[180,0,255],[255,0,0],[0,255,255],[255,255,255]]){live.run('render({...simulated(),device:"Edd Gaming PC",status_rgb:'+JSON.stringify(rgb)+'})');assert.equal(live.node('controller-led').style.backgroundColor,'rgb('+rgb.join(',')+')');assert.equal(live.node('status-light').style.color,live.node('controller-led').style.backgroundColor);assert.equal(live.node('device').textContent,'Edd Gaming PC');}
live.run('render({...simulated(),status_rgb:[999,0,0]})');assert.equal(live.node('controller-led').style.backgroundColor,'var(--muted)');

live.run("render({...simulated(),hardware:'off',agent:false,relays_enabled:true})");assert(!live.node('on').disabled);assert(live.node('shutdown').disabled);
assert.equal(live.node('pc-lock-toggle').disabled,false);assert.equal(live.node('pc-lock-toggle').checked,false);
live.run("render({...simulated(),hardware:'off',agent:false,pc_lock:true,psu_trip:true,relays_enabled:true})");
assert(live.buttons.every(b=>b.disabled));assert.equal(live.node('pc-lock-toggle').disabled,false);
assert.equal(live.node('pc-lock-toggle').checked,true);assert(live.node('pc-lock-note').textContent.includes('saved'));
live.run("render({...simulated(),hardware:'off',agent:false,thermal_latched:true,pc_lock:true,relays_enabled:true})");
assert.equal(live.node('pc-lock-toggle').disabled,false);assert(live.node('pc-lock-note').textContent.includes('will NOT clear'));
live.run("render({...simulated(),hardware:'on',pc_lock:false,relays_enabled:true})");
assert.equal(live.node('pc-lock-toggle').disabled,true);
live.run("render({...simulated(),hardware:'off',pc_lock:false,agent:true,relays_enabled:true})");
assert.equal(live.node('pc-lock-toggle').disabled,true);
live.run("render({...simulated(),hardware:'off',psu_trip_storage_failed:true,relays_enabled:true})");
assert.equal(live.node('pc-lock-toggle').disabled,true);assert(live.node('pc-lock-note').textContent.includes('storage unavailable'));
live.run("render({...simulated(),hardware:'on',relays_enabled:true,lockout_ms:15000})");assert(live.buttons.every(b=>b.disabled));
live.run("render({...simulated(),agent:false,hdd_percent:25,hdd_pulses:1,hdd_window_ms:1000})");assert.equal(live.node('cpu_temp-value').textContent,'N/A');assert.equal(live.node('hdd').textContent,'25.0%');assert.equal(live.node('hdd-bar').style.width,'25%');assert(live.node('alexa').textContent.includes('locked'));
live.run("render({...simulated(),hdd_percent:null,hdd_pulses:null,hdd_window_ms:null})");assert.equal(live.node('hdd').textContent,'N/A');assert.equal(live.node('hdd-bar').style.width,'0%');

// Five top gauges, including independent dual-probe GPU cable summary.
// All three temperature gauges have a 100°C display scale; utilization remains 100%.
assert.equal(demo.run('specs.map(s=>s[3]).join(",")'),'100,100,100,100,100');
assert(demo.node('gauges').innerHTML.includes('CPU temperature'));
assert(demo.node('gauges').innerHTML.includes('GPU temperature'));
assert.equal((demo.node('gauges').innerHTML.match(/0–100/g)||[]).length,5);
live.run('render({...simulated(), cpu_temp:85, gpu_temp:95})');
assert.equal(live.node('cpu_temp-arc').attributes['stroke-dasharray'],'85 100');
assert.equal(live.node('gpu_temp-arc').attributes['stroke-dasharray'],'95 100');
assert.equal((html.match(/gpu_cable','GPU cable/g)||[]).length,1);
assert(html.includes('id="gpu_cable-detail"'));
assert(demo.run('specs.map(s=>s[0]).join(",")').includes('gpu_temp,gpu_cable,cpu_load'));
demo.run('render(simulated())');
assert.equal(demo.node('gpu_cable-value').textContent,'40');
assert.equal(demo.node('gpu_cable-detail').textContent,'A 37.2°C · B 40.1°C');
assert.equal(demo.node('gpu_cable-arc').attributes['stroke-dasharray'],'40.1 100');
live.run("render({...simulated(),agent:false,thermal_level:'normal',thermal_sensors:[{state:'active',temp_c:58.2},{state:'disabled'}]})");
assert.equal(live.node('gpu_cable-value').textContent,'58'); // available without Scarab
assert.equal(live.node('gpu_cable-detail').textContent,'A 58.2°C · B off');
live.run("render({...simulated(),thermal_level:'warning',thermal_sensors:[{state:'active',temp_c:56.1},{state:'active',temp_c:52.3}]})");
assert.equal(live.node('gpu_cable-arc').style.stroke,'var(--amber)');
assert.equal(live.node('gpu_cable-value').textContent,'56');
live.run("render({...simulated(),thermal_level:'sensor_fault',thermal_sensors:[{state:'fault'},{state:'active',temp_c:41.4}]})");
assert.equal(live.node('gpu_cable-detail').textContent,'A fault · B 41.4°C');
assert.equal(live.node('gpu_cable-arc').style.stroke,'var(--amber)');
live.run("render({...simulated(),thermal_enabled:false,thermal_level:'disabled'})");
assert.equal(live.node('gpu_cable-value').textContent,'Off');
assert.equal(live.node('gpu_cable-detail').textContent,'Monitoring off');
live.run("render({...simulated(),thermal_level:'critical',thermal_latched:true,thermal_sensors:[{state:'fault'},{state:'disabled'}]})");
assert.equal(live.node('gpu_cable-value').textContent,'FAULT');
assert.equal(live.node('gpu_cable-arc').style.stroke,'var(--red)');
assert(live.node('gpu_cable-svg').attributes['aria-label'].includes('critical thermal alarm'));

live.run("render({...simulated(),heap_free:131072,heap_total:262144,heap_min:65536,heap_largest:32768,psram_bytes:2097152,psram_free:1048576,psram_min:524288,psram_largest:262144,history_ram:'psram',history_ram_bytes:4168,firmware_used:1990000,firmware_slot:2031616})");
assert.equal(live.node('heap-free').textContent,'128.0 KiB / 256.0 KiB');
assert.equal(live.node('heap-min').textContent,'64.0 KiB');
assert.equal(live.node('psram-free').textContent,'1024.0 KiB / 2048.0 KiB');
assert.equal(live.node('history-ram').textContent,'PSRAM · 4.1 KiB');
assert(live.node('firmware-space').textContent.includes('98.0%'));
live.run("render({...simulated(),psram_bytes:0,psram_free:0,history_ram:'internal',history_ram_bytes:4168})");
assert.equal(live.node('psram-free').textContent,'Not available');
assert.equal(live.node('psram-largest').textContent,'—');
assert(live.node('history-ram').textContent.includes('Internal RAM'));
live.run("render({...simulated(),psram_bytes:undefined,history_ram:undefined,firmware_used:0})");
assert.equal(live.node('psram-free').textContent,'—');assert.equal(live.node('firmware-space').textContent,'—');
live.run("disconnected(new Error('Offline'))");assert(live.buttons.every(b=>b.disabled));assert(live.node('pc-lock-toggle').disabled);assert.equal(live.node('hdd').textContent,'N/A');assert.equal(live.node('alexa').textContent,'Unknown');assert.equal(live.node('psram-free').textContent,'—');assert.equal(live.node('heap-min').textContent,'—');assert.equal(live.node('status-light').textContent,'Unknown');assert.equal(live.node('controller-led').style.backgroundColor,'var(--muted)');assert.equal(live.node('gpu_cable-detail').textContent,'Controller offline');assert(live.node('controller-led').title.includes('unknown'));
live.run("render(simulated())");assert(!live.node('update-button').disabled);
assert(live.run('usbFlasherUrl(simulated())').endsWith('board=s3-4m-psram2&mode=update'));
assert(live.run('usbFlasherUrl({psram_bytes:0})').endsWith('board=s3-4m&mode=update'));
live.run("render({...simulated(),pc_lock:true})");assert(live.node('update-button').disabled);
console.log('PASS: dashboard preview, controls, stale telemetry, independent HDD samples and disconnect handling');

live.run('renderHardware({profile:3,power:[4,1],reset:[5,0],case_led:[9,1],trip:[10,0],pled:[6,0,true,true],hdd:[7,1,false,25.5,9],case_button:[11,0,true,true,true],rgb:[21,true,0,16,0,16],external_rgb:[8,true,0,0,0,2],thermistors:[[1,"active",37.2,1200],[2,"disabled",null,null]],remote_enabled:false,trip_requested:false})');
assert.equal(live.node('hw-case-button-value').textContent,'Held');
assert(live.node('hw-case-button-desc').textContent.includes('Forwarded'));
assert.equal(live.node('hw-power-value').textContent,'Asserted');
assert.equal(live.node('hw-reset-value').textContent,'Released');
assert.equal(live.node('hw-case-led-value').textContent,'On');
assert.equal(live.node('hw-pled-value').textContent,'Lit');
assert.equal(live.node('hw-rgb-dot').style.backgroundColor,'rgb(0,16,0)');
assert.equal(live.node('hw-external-rgb-value').textContent,'Off');
assert.equal(live.node('hw-ntc-b-value').textContent,'Disabled');
assert(live.node('hw-hdd-desc').textContent.includes('9 pulses'));
live.run('clearHardware("Sample stale")');assert.equal(live.node('hw-case-button-value').textContent,'Unknown');
console.log('PASS: live hardware view renders sampled levels, held/forwarded input, RGB, ADC and clears stale values');
