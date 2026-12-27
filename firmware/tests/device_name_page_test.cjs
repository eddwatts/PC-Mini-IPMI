'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const code=fs.readFileSync(__dirname+'/../web/SettingsPage.html','utf8').split('<script>')[1].split('</script>')[0].replace('initialisePreview();load();loadDeviceName();loadColours();pollStatus();loadHistory();','').replace('thermalLoad();refreshThermalLockout();','');
const nodes=new Map(),requests=[];let consent=true,success=true;
function node(id){if(!nodes.has(id))nodes.set(id,{value:'',textContent:'',disabled:true,listeners:{},addEventListener(k,f){this.listeners[k]=f},replaceChildren(){},append(){}});return nodes.get(id);}
const ctx=vm.createContext({document:{getElementById:node,createElement:()=>node(Symbol())},TextEncoder,URLSearchParams,Number,String,Set,Error,location:{reload(){}},setTimeout(){},confirm:()=>consent,fetch:async(u,o)=>{requests.push({u,o});return{ok:success,json:async()=>success?{device_name:'Edd Gaming PC',saved:true}:{error:'Storage failed'}}}});
vm.runInContext(code,ctx);
(async()=>{
 await vm.runInContext('loadDeviceName()',ctx);assert.equal(node('device-name').value,'Edd Gaming PC');assert(!node('device-name-save').disabled);
 for(const name of ['', ' Ed PC', 'Ed PC ', '\nPC', 'é'.repeat(17)]){node('device-name').value=name;const before=requests.length;await node('device-name-form').listeners.submit({preventDefault(){}});assert.equal(requests.length,before);assert(!node('device-name-save').disabled);}
 node('device-name').value='Office PC';consent=false;const before=requests.length;await node('device-name-form').listeners.submit({preventDefault(){}});assert.equal(requests.length,before);
 consent=true;success=false;await node('device-name-form').listeners.submit({preventDefault(){}});assert.equal(node('device-name-message').textContent,'Storage failed');assert(!node('device-name-save').disabled);
 success=true;await node('device-name-form').listeners.submit({preventDefault(){}});const post=requests.at(-1);assert.equal(post.u,'/api/device-name');assert.equal(post.o.method,'POST');assert.equal(post.o.headers['X-Mini-IPMI'],'1');assert.equal(post.o.headers['X-Confirm'],'YES');assert.equal(post.o.body.get('device_name'),'Office PC');assert(node('device-name-save').disabled&&node('save').disabled);assert(node('device-name-message').textContent.includes('Restarting'));
 console.log('PASS: name load, UTF-8 byte/space/control validation, cancel, exact save payload, error recovery and restart locks');
})().catch(e=>{console.error(e);process.exitCode=1});
