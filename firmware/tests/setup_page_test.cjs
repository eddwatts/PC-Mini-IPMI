'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const code=fs.readFileSync(__dirname+'/../web/SetupPage.html','utf8').split('<script>')[1].split('</script>')[0].replace(/loadDeviceName\(\);\s*$/,'');
const nodes=new Map();function node(id){if(!nodes.has(id))nodes.set(id,{value:'',textContent:'',disabled:false,listeners:{},addEventListener(k,f){this.listeners[k]=f}});return nodes.get(id)}
const requests=[];let accepted=true,confirmAccepted=true;
const context=vm.createContext({document:{getElementById:node},TextEncoder,URLSearchParams,Error,confirm:()=>confirmAccepted,fetch:async(url,options)=>{requests.push({url,options});return{ok:accepted,json:async()=>accepted?(options?.method==='POST'?{saved:true}:{device_name:'Gaming PC'}):{error:'Storage failed'}}}});
vm.runInContext(code,context);
const fill=()=>{node('device_name').value='Edd Gaming PC';node('ssid').value='Home WiFi';node('wifi_password').value='12345678';node('web_username').value='admin';node('web_password').value='long secure password'};
(async()=>{
    await vm.runInContext('loadDeviceName()',context);assert.equal(node('device_name').value,'Gaming PC');requests.length=0;
    fill();node('device_name').listeners.input();await vm.runInContext('loadDeviceName()',context);assert.equal(node('device_name').value,'Edd Gaming PC');requests.length=0;assert.equal(vm.runInContext('setupValues()',context).ssid,'Home WiFi');
    node('device_name').value='é'.repeat(17);assert.throws(()=>vm.runInContext('setupValues()',context),/1-32 UTF-8 bytes/);fill();
    node('ssid').value='é'.repeat(17);assert.throws(()=>vm.runInContext('setupValues()',context),/1-32 bytes/);
    fill();node('wifi_password').value='short';assert.throws(()=>vm.runInContext('setupValues()',context),/Wi-Fi password/);
    node('wifi_password').value='';assert.equal(vm.runInContext('setupValues()',context).wifi_password,'');
    node('web_username').value='name:bad';assert.throws(()=>vm.runInContext('setupValues()',context),/Login name/);
    fill();node('web_password').value='short';assert.throws(()=>vm.runInContext('setupValues()',context),/Dashboard password/);
    fill();confirmAccepted=false;await node('setup-form').listeners.submit({preventDefault(){}});assert.equal(requests.length,0);
    confirmAccepted=true;await node('setup-form').listeners.submit({preventDefault(){}});
    assert(node('save').disabled);assert.equal(requests[0].url,'/api/setup');assert.equal(requests[0].options.headers['X-Confirm'],'YES');assert.equal(requests[0].options.body.get('web_username'),'admin');assert.equal(requests[0].options.body.get('device_name'),'Edd Gaming PC');assert(node('message').textContent.includes('Reconnect'));
    accepted=false;await node('setup-form').listeners.submit({preventDefault(){}});assert(!node('save').disabled);assert.equal(node('message').textContent,'Storage failed');
    console.log('PASS: setup byte lengths, credentials, cancelled confirmation, save payload and failure retry');
})().catch(e=>{console.error(e);process.exitCode=1});
