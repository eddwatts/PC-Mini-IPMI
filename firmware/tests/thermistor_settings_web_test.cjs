'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(__dirname+'/../web/SettingsPage.html','utf8');
const code=html.split('const thermalPins=')[1].split('</script>')[0];
const els=new Map(),posts=[];
function node(id){if(!els.has(id))els.set(id,{value:'',disabled:false,textContent:'',listeners:{},addEventListener(name,cb){this.listeners[name]=cb}});return els.get(id)}
const sample={gpio_a:1,gpio_b:2,sensor_type_a:1,sensor_type_b:2,warning_c:55,critical_c:70,rise_tenths:20,auto_shutdown:false,protection_enabled:true,pin_conflict:false,outputs_enabled:false};
const ctx=vm.createContext({
  $:node,Number,String,Error,URLSearchParams,
  fill(id,pins,current){assert(pins.includes(current));node(id).value=String(current)},
  confirm(){return true},setTimeout(){},
  fetch:async(url,options={})=>{posts.push({url,options});return{ok:true,json:async()=>url==='/api/thermal'?sample:url==='/api/status'?{thermal_latched:false,thermal_level:'normal'}:{saved:true}}}
});
vm.runInContext('const thermalPins='+code,ctx);
(async()=>{
    assert(html.includes('value="2">Disabled — no probe installed'));
    await vm.runInContext('thermalLoad()',ctx);
    assert.equal(node('sensor_type_a').value,'1');assert.equal(node('sensor_type_b').value,'2');
    assert.equal(node('protection_enabled').value,'1');
    await node('thermal-form').listeners.submit({preventDefault(){}});
    let p=posts.at(-1);assert.equal(p.url,'/api/thermal');assert.equal(p.options.method,'POST');
    assert.equal(p.options.body.get('sensor_type_a'),'1');
    assert.equal(p.options.body.get('sensor_type_b'),'2');
    assert.equal(p.options.body.get('protection_enabled'),'1');
    assert.equal([...p.options.body.keys()].length,9);
    node('protection_enabled').value='0';node('sensor_type_a').value='2';
    await node('thermal-form').listeners.submit({preventDefault(){}});
    p=posts.at(-1);assert.equal(p.options.body.get('protection_enabled'),'0');
    assert.equal(p.options.body.get('sensor_type_a'),'2');
    node('sensor_type_b').value='3';let n=posts.length;
    await node('thermal-form').listeners.submit({preventDefault(){}});
    assert.equal(posts.length,n);assert(node('thermal-message').textContent.includes('supported'));
    node('sensor_type_b').value='2';node('auto_shutdown').value='1';
    await node('thermal-form').listeners.submit({preventDefault(){}});
    assert.equal(posts.length,n);assert(node('thermal-message').textContent.includes('Enable monitoring'));
    console.log('PASS: disabled probe inputs, master switch, independent types, API request and cutoff guard');
})().catch(e=>{console.error(e);process.exitCode=1});
