'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const code=fs.readFileSync(__dirname+'/../web/Dashboard.html','utf8').split('<script>')[1].split('</script>')[0].replace(/tick\(\);\s*$/,'');
function setup(demo=false){
 const nodes=new Map(),requests=[];
 function node(id){if(!nodes.has(id))nodes.set(id,{style:{},dataset:{},disabled:true,textContent:'',innerHTML:'',events:{},setAttribute(){},addEventListener(k,f){this.events[k]=f},append(){},replaceChildren(){}});return nodes.get(id);}
 const ctx=vm.createContext({document:{getElementById:node,querySelectorAll:()=>[],createElement:()=>node(Symbol())},location:{search:demo?'?demo=1':'',reload(){}},URLSearchParams,Date,Math,Number,String,FormData:class{},setTimeout(){},confirm:()=>false,fetch:async(u,o)=>{requests.push({u,o});return{status:202,ok:true,json:async()=>({accepted:true,restarting:true})}}});
 vm.runInContext(code,ctx);
 const run=s=>vm.runInContext(s,ctx);
 return{node,ctx,requests,run,button:node('matter-reset-button')};
}
(async()=>{
 const preview=setup(true);preview.run('render(simulated())');await preview.button.events.click();assert(preview.button.disabled&&preview.requests.length===0);
 const s=setup();s.run('render(simulated())');assert(!s.button.disabled);
 for(const override of ['matter_started:false','maintenance:true','relay_active:true','lockout_ms:5']){s.run('render({...simulated(),'+override+'})');assert(s.button.disabled);}
 s.run('disconnected(new Error("offline"))');assert(s.button.disabled);
 s.run('render(simulated())');await s.button.events.click();assert(s.requests.length===0); // Cancelled confirmation.
 s.ctx.confirm=()=>true;await s.button.events.click();assert(s.requests.length===1);
 assert.equal(s.requests[0].u,'/api/matter/reset');assert.equal(s.requests[0].o.method,'POST');assert.equal(s.requests[0].o.headers['X-Mini-IPMI'],'1');assert.equal(s.requests[0].o.headers['X-Confirm'],'YES');assert(s.button.disabled&&s.node('matter-reset-message').textContent.includes('accepted'));
 const fail=setup();fail.run('render(simulated())');fail.ctx.confirm=()=>true;fail.ctx.fetch=async()=>({status:409,ok:false,json:async()=>({error:'Wait for cooldown'})});await fail.button.events.click();assert(!fail.button.disabled&&fail.node('matter-reset-message').textContent.includes('Wait for cooldown'));
 console.log('PASS: pairing reset UI disabled states, confirmation cancel, exact POST payload, restart lock and failure recovery');
})().catch(e=>{console.error(e);process.exitCode=1});
