'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const code=fs.readFileSync(__dirname+'/../web/Dashboard.html','utf8').split('<script>')[1].split('</script>')[0].replace(/tick\(\);\s*$/,'');
function setup(demo=false){
 const nodes=new Map(),requests=[],timers=[];
 function node(id){if(!nodes.has(id))nodes.set(id,{style:{},dataset:{},disabled:true,value:'',textContent:'',innerHTML:'',events:{},setAttribute(){},addEventListener(k,f){this.events[k]=f},append(){},replaceChildren(){}});return nodes.get(id);}
 const ctx=vm.createContext({document:{getElementById:node,querySelectorAll:()=>[],createElement:()=>node(Symbol())},location:{search:demo?'?demo=1':'',hash:'',reload(){}},URLSearchParams,Date,Math,Number,String,FormData:class{},AbortController,setTimeout(f,t){timers.push({f,t});return timers.length},clearTimeout(){},confirm:()=>true,fetch:async(u,o)=>{requests.push({u,o});return{status:200,ok:true,json:async()=>u==='/api/matter/prepare'?{pairing_code:'34970112332',expires_seconds:300}:{accepted:true,restarting:true}}}});
 vm.runInContext(code,ctx);
 const run=s=>vm.runInContext(s,ctx);
 return{node,ctx,requests,timers,run};
}
(async()=>{
 const s=setup();
 s.run('render({...simulated(),matter_enabled:false,matter_started:false,matter_paired:false,matter_supported:true})');
 const prepare=s.node('pairing-button'),start=s.node('matter-start-button');
 assert(!prepare.disabled&&start.disabled);
 await prepare.events.click();assert.equal(s.requests[0].u,'/api/matter/prepare');assert.equal(s.requests[0].o.method,'POST');
 assert.equal(s.requests[0].o.headers['X-Confirm'],'YES');
 assert.equal(s.node('pairing-code').textContent,'34970112332');assert(!start.disabled);
 s.ctx.confirm=()=>false;await start.events.click();assert.equal(s.requests.length,1);
 s.ctx.confirm=()=>true;s.node('matter-transport').value='ble';
 await start.events.click();assert.equal(s.requests[1].u,'/api/matter/start');
 assert.equal(s.requests[1].o.body.get('transport'),'ble');assert.equal(s.requests[1].o.body.get('pairing_code'),'34970112332');
 assert(start.disabled&&prepare.disabled&&s.node('pairing-code').textContent==='34970112332');
 assert(s.timers.some(t=>t.t===10000));
 assert(s.node('pairing-message').textContent.includes('60 seconds'));
 assert(code.includes('waitForMatterWeb(Date.now()+420000)')); // no reload while HTTP is intentionally down
 const probe=s.timers.find(t=>t.t===10000);
 s.ctx.fetch=async()=>{throw Error('offline')};await probe.f();
 assert.equal(s.node('pairing-code').textContent,'34970112332');assert(s.timers.some(t=>t.t===4000));
 s.ctx.fetch=async()=>({status:200,ok:true,json:async()=>({paired:false})});await s.timers.find(t=>t.t===4000).f();
 assert.equal(s.node('pairing-code').textContent,'—');
 assert(s.node('pairing-message').textContent.includes('Matter is disabled'));
 const t=setup();t.run('render({...simulated(),matter_enabled:false,matter_started:false,matter_paired:false,matter_supported:true})');await t.node('pairing-button').events.click();
 t.run('preparedUntil=Date.now()-1;controls()');assert(t.node('matter-start-button').disabled&&t.node('pairing-code').textContent==='—');
 const u=setup();u.run('render(simulated())');assert(u.node('pairing-button').disabled&&!u.node('matter-disable-button').disabled);
 await u.node('matter-disable-button').events.click();assert.equal(u.requests[0].u,'/api/matter/disable');
 assert(u.node('matter-disable-button').disabled&&u.node('matter-reset-button').disabled);
 const demo=setup(true);demo.run('render({...simulated(),matter_started:false})');assert(demo.node('pairing-button').disabled);
 console.log('PASS: Matter UI private code preview, explicit confirmed start, Bluetooth fallback, offline polling, timeout recovery, expiry and disable');
})().catch(e=>{console.error(e);process.exitCode=1});
