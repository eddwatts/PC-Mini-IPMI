'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(__dirname+'/../web/SettingsPage.html','utf8');
const code=html.split('<script>')[1].split('</script>')[0];
const nodes=new Map();
function node(id){if(!nodes.has(id))nodes.set(id,{value:'',disabled:true,textContent:'',style:{},attributes:{},children:[],listeners:{},setAttribute(k,v){this.attributes[k]=v},addEventListener(k,f){this.listeners[k]=f},replaceChildren(){this.children=[]},append(c){this.children.push(c)}});return nodes.get(id)}
const requests=[];
const saved={profile:0,power:4,reset:5,pled:6,hdd:7,rgb:21,rgb_order:0,external_rgb:8,external_rgb_order:0,case_pled_out:0,on_brightness:16,off_brightness:2,power_control_enabled:false};
const status={status_rgb:[255,100,0],status_state:6,status_text:'PLED lit; telemetry missing'};
const palette=[['Red',[255,0,0]],['Orange',[255,100,0]],['Amber',[255,185,0]],['Yellow',[255,255,0]],['Lime',[128,255,0]],['Green',[0,255,0]],['Mint',[0,255,135]],['Teal',[0,190,165]],['Cyan',[0,255,255]],['Sky blue',[0,160,255]],['Blue',[0,0,255]],['Indigo',[85,0,255]],['Purple',[180,0,255]],['Pink',[255,0,150]],['White',[255,255,255]]];
const colours={states:['Updating / restarting','Power/reset action active or recent','Setup Wi-Fi active','Wi-Fi disconnected / connecting','Waiting for Matter pairing','Fresh PC telemetry','PLED lit; telemetry missing','PLED unlit; telemetry missing','PLED state uncertain; telemetry missing'].map((name,id)=>({id,name,colour:[8,0,14,10,12,5,1,10,12][id]})),palette:palette.map(([name,rgb])=>({name,rgb})),defaults:[8,0,14,10,12,5,1,10,12]};
const context=vm.createContext({document:{getElementById:node,createElement:()=>{const el=node(Symbol());Object.defineProperty(el,'id',{set(v){nodes.set(v,el)},get(){for(const [k,e]of nodes)if(e===el)return k}});return el}},URLSearchParams,TextEncoder,Number,String,Set,Error,confirm:()=>true,location:{reload(){}},setTimeout(){},fetch:async(url,options)=>{requests.push({url,options});return{ok:true,json:async()=>url==='/api/device-name'?{device_name:'Gaming PC'}:url==='/api/status'?status:url==='/api/colours'?colours:saved}}});
vm.runInContext(code.replace(/initialisePreview\(\);load\(\);loadDeviceName\(\);loadColours\(\);pollStatus\(\);(?:loadHistory\(\);)?\s*$/,''),context);
(async()=>{
    vm.runInContext('initialisePreview()',context);
    await vm.runInContext('load()',context);
    await vm.runInContext('loadColours()',context);
    assert.equal(node('colour-list').children.length,9);assert.equal(node('colour-5').value,'5');assert.equal(node('swatch-5').style.backgroundColor,'rgb(0,255,0)');
    node('colour-5').value='13';node('colour-5').listeners.change();
    assert.equal(node('swatch-5').style.backgroundColor,'rgb(255,0,150)');
    assert.equal(node('preview-pixel').style.backgroundColor,'rgb(255,0,150)');
    await node('colours-form').listeners.submit({preventDefault(){}});
    let cpost=requests.at(-2); // POST then the GET /api/status refresh
    assert.equal(cpost.url,'/api/colours');assert.equal(cpost.options.method,'POST');
    assert.equal(cpost.options.body.get('state_5'),'13');assert.equal([...cpost.options.body.keys()].length,9);
    assert.equal(cpost.options.headers['X-Mini-IPMI'],'1');
    assert.equal(node('colours-save').disabled,false);
    node('colours-defaults').listeners.click();assert.equal(node('colour-5').value,'5');
    assert(!node('save').disabled);assert.equal(node('power').value,'4');assert.equal(node('rgb').value,'21');assert.equal(node('external_rgb').value,'8');assert.equal(node('off_brightness').value,'2');assert(node('control-note').textContent.includes('locked'));
    // Live preview interaction (independent of the saved configuration).
    assert.equal(node('preview-reading').textContent,'16 / 64');
    node('preview-off').listeners.click();assert.equal(node('preview-reading').textContent,'2 / 64');assert.equal(node('preview-off').attributes['aria-pressed'],'true');
    node('off_brightness').value='5';node('off_brightness').listeners.input();assert.equal(node('preview-reading').textContent,'5 / 64');assert.equal(node('off-level').textContent,'5');
    vm.runInContext('previewOverride=null',context);await vm.runInContext('pollStatus()',context);assert.equal(node('preview-pixel').style.backgroundColor,'rgb(255,100,0)');assert(node('preview-status').textContent.includes('PLED lit'));
    node('profile').value='1';node('profile').listeners.change();assert.equal(node('rgb').value,'48');assert(node('profile-note').textContent.includes('assumption'));
    assert(node('power').children.every(o=>!['0','3','19','20','21','26','45','46','48'].includes(o.value)));
    node('reset').value='4';assert.throws(()=>vm.runInContext('validate()',context),/must differ/);
    node('reset').value='5';node('rgb').value='7';assert.throws(()=>vm.runInContext('validate()',context),/conflicts/);
    node('rgb').value='48';node('on_brightness').value='65';assert.throws(()=>vm.runInContext('validate()',context),/brightness/);
    node('on_brightness').value='16';node('external_rgb').value='4';assert.throws(()=>vm.runInContext('validate()',context),/External LED GPIO conflicts/);
    node('external_rgb').value='8';node('on_brightness').value='65';assert.throws(()=>vm.runInContext('validate()',context),/brightness/);
    node('on_brightness').value='32';node('off_brightness').value='64';node('external_rgb_order').value='1';
    await node('settings').listeners.submit({preventDefault(){}});
    const post=requests.at(-1);assert.equal(post.options.method,'POST');assert.equal(post.options.headers['X-Confirm'],'YES');assert.equal(post.options.headers['X-Mini-IPMI'],'1');assert.equal(post.options.body.get('rgb'),'48');assert.equal(post.options.body.get('profile'),'1');assert.equal(post.options.body.get('external_rgb'),'8');assert.equal(post.options.body.get('on_brightness'),'32');assert.equal(post.options.body.get('off_brightness'),'64');assert.equal(post.options.body.get('external_rgb_order'),'1');assert.equal([...post.options.body.keys()].length,12);assert(node('save').disabled);
    assert(node('message').textContent.includes('Restarting'));
    console.log('PASS: redesigned settings page, dynamic status preview, board presets, pin validation and 12-field save/restart');
})().catch(e=>{console.error(e);process.exitCode=1});
