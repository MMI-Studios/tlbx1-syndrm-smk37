import assert from 'node:assert/strict';
import {enterSelectedLoader} from '../web/loader-entry.js';
let sends=[],opened=0,closed=0,reply=true;
const port={name:'Melodee',state:'connected',async open(){opened++;},async close(){closed++;},send(x){sends.push(x);}};
function midi(outs,ins=[]){
 return Object.assign(new EventTarget(),{sysexEnabled:true,outputs:new Map(outs.map(p=>[p.id,p])),inputs:new Map(ins.map(p=>[p.id,p]))});
}
function notifyPort(bus,port,state){
 port.state=state;
 bus.dispatchEvent(Object.assign(new Event('statechange'),{port}));
}
function transition(access,selected,name=selected.name.replace(/^\d+- /,'').replace(/ In$/,'')+' Update'){
 selected.type='output';
 notifyPort(access,selected,'disconnected');
 access.outputs.delete(selected.id);
 const link={closed:false,async close(){this.closed=true;}};
 for(const type of ['input','output']){
  const p={name,id:'fresh-'+type,type,state:'connected'};
  link[type]=p;
  access[type+'s'].set(p.id,p);
  access.dispatchEvent(Object.assign(new Event('statechange'),{port:p}));
 }
 return link;
}
port.id='smk';
const access=midi([port,{...port,id:'ssl',name:'SSL 12 MIDI'}]);
class Probe{async waitForAny(filter,ms){assert.equal(ms,30000);assert(!filter({model:'SMK-37',version:982}));assert(!filter({model:'ota-FM-1',version:982}));assert(!filter({model:'ota-SMK-37',version:921}));const id={model:'ota-SMK-37',version:982,text:'ota-SMK-37_982'};return reply&&filter(id)?{id,link:transition(access,port)}:null;}}
const run=(id='smk',confirmed=true)=>enterSelectedLoader(access,id,Probe,()=>{},{confirmed});
await assert.rejects(run('smk',false),/Confirm/);
await assert.rejects(run('missing'),/no longer/);
await assert.rejects(run('ssl'),/Select/);
assert.equal(sends.length,0);
assert.equal((await run()).id.model,'ota-SMK-37');
assert.deepEqual(sends,[[0xf0,0x22,0x24,0x35,0x7f,0xf7]]);
assert.equal(opened,1);assert.equal(closed,1);
port.state='connected';access.outputs.clear();access.inputs.clear();access.outputs.set(port.id,port);
reply=false;await assert.rejects(run(),/No programming started/);
assert.equal(sends.length,2);assert.equal(closed,2);
console.log('PASS explicit selected-port entry, confirmation, wrong-port rejection, loader identity gate and no-reply failure');

// Default route: automatic output choice, already-running updater, ambiguity and absence.
import {startDeviceUpdater,sameLoader} from '../web/loader-entry.js';
{
 const mk=(name,state='connected')=>({type:"output",id:name,name,state,async open(){},async close(){},sent:[],send(x){this.sent.push(x);}});
 let waits=[];
 class P{
  constructor(access){this.access=access;}
  async waitForAny(filter,ms){
   waits.push(ms);
   assert(!filter({model:'SMK-37',version:982}));
   const id={model:'ota-SMK-37',version:982,text:'ota-SMK-37_982'};
   if(!filter(id))return null;
   const outputs=[...this.access.outputs.values()];
   if(ms===30000)return {id,link:transition(this.access,outputs.find(p=>p.sent.length))};
   const input=[...this.access.inputs.values()][0];
   const output=outputs.find(p=>p.name===input.name)||mk(input.name);
   this.access.outputs.set(output.id,output);
   return {id,link:{input,output}};
  }
 }
 const acc=midi;
 const go=(a,o={})=>startDeviceUpdater(a,P,()=>{},{confirmed:true,...o});
 await assert.rejects(startDeviceUpdater(acc([mk('TLBX-1 Animate SMK37')]),P,()=>{},{}),/Confirm/);
 const app=mk('TLBX-1 Animate SMK37'),ssl=mk('SSL 12 MIDI');
 assert.equal((await go(acc([ssl,app]))).id.model,'ota-SMK-37');
 assert.deepEqual(app.sent,[[0xf0,0x22,0x24,0x35,0x7f,0xf7]]);assert.equal(ssl.sent.length,0);assert.deepEqual(waits,[30000]);
 const old=mk('Melodee In');assert.equal((await go(acc([old]))).id.version,982);assert.equal(old.sent.length,1);
 const a=mk('TLBX-1 Animate SMK37 In'),b=mk('Melodee');
 await assert.rejects(go(acc([a,b])),/Several SMK outputs/);assert.equal(a.sent.length+b.sent.length,0);
 assert.equal((await go(acc([a,b]),{outputId:'Melodee'})).id.model,'ota-SMK-37');assert.equal(b.sent.length,1);assert.equal(a.sent.length,0);
 await assert.rejects(go(acc([ssl,mk('TLBX-1 Animate SMK37','disconnected')])),/No TLBX-1 … SMK37/);assert.equal(ssl.sent.length,0);
 waits=[];const ld=mk('TLBX-1 Animate SMK37 Update');
 assert.equal((await go(acc([ld],[ld]))).id.model,'ota-SMK-37');assert.equal(ld.sent.length,0);assert.deepEqual(waits,[10000]);
 const ldOld=mk('Melodee Update');assert.equal((await go(acc([ssl],[ldOld]))).id.model,'ota-SMK-37');assert.equal(ssl.sent.length,0);
 for(const scenario of ['inputs','outputs','app','replacement','input replacement']){
  const input={...mk(ld.name),type:'input'},output=mk(ld.name);
  const bus=acc([output],[input]);
  let closed=0;
  const messages=[];
  class Resume{
   async waitForAny(filter,ms){
    assert.equal(ms,10000);
    const extra=mk(scenario==='app'?'TLBX-1 MonoMI SMK37':'TLBX-1 MonoMI SMK37 Update');
    if(scenario==='replacement')bus.outputs.delete(output.id);
    if(scenario==='input replacement')bus.inputs.delete(input.id);
    if(scenario==='inputs'||scenario==='input replacement')extra.type='input';
    bus[extra.type+'s'].set(extra.id,extra);
    return {id:{model:'ota-SMK-37',version:982,text:'ota-SMK-37_982'},
     link:{input:scenario==='input replacement'?extra:input,output:scenario==='replacement'?extra:output,async close(){closed++;}}};
   }
  }
  await assert.rejects(startDeviceUpdater(bus,Resume,m=>messages.push(m),{confirmed:true}),
   scenario==='inputs'||scenario==='outputs'?/Several device updaters/:/connection changed/);
  assert.equal(closed,1);
  assert.ok(!messages.some(m=>m.includes('Ready for Install')));
  assert.equal(output.sent.length,0);
 }
 class Mute{async waitForAny(){return null;}}
 await assert.rejects(startDeviceUpdater(acc([ld]),Mute,()=>{},{confirmed:true}),/did not reply/);assert.equal(ld.sent.length,0);
 for(const name of ['TLBX-1 Void-Seed SMK37','TLBX-1 FMMI SMK37 In','TLBX-1 MonoMI SMK37','TLBX-1 SynDRM SMK37','TLBX-1 Tape-Deck SMK37','2- TLBX-1 Tape-Deck SMK37 In']){const o=mk(name);assert.equal((await go(acc([ssl,o]))).id.model,'ota-SMK-37');assert.equal(o.sent.length,1);}
 waits=[];const ldv=mk('TLBX-1 FMMI SMK37 Update');assert.equal((await go(acc([ldv],[ldv]))).id.model,'ota-SMK-37');assert.equal(ldv.sent.length,0);assert.deepEqual(waits,[10000]);
 const target=mk('TLBX-1 MonoMI SMK37'),other=mk('TLBX-1 SynDRM SMK37 Update');
 waits=[];
 for(const access of [acc([target,other]),acc([target],[other])]){
  await assert.rejects(go(access,{outputId:target.id}),/SynDRM SMK37 Update/);
  await assert.rejects(go(access),/SynDRM SMK37 Update/);
 }
 await assert.rejects(go(acc([ld,other])),/Several device updaters/);
 assert.deepEqual(waits,[]);
 assert.equal(target.sent.length+other.sent.length,0);
 other.state='disconnected';
 await go(acc([target,other]),{outputId:target.id});
 assert.equal(target.sent.length,1);
 for(const name of ['SMK-37 Midi','2- SMK-37 Pro','SMK-37 Elite Midi']){
  const stock=mk(name);
  const bus=acc([stock]);
  class Stock{async waitForAny(){
   return {link:transition(bus,stock,'TLBX-1 Void-Seed SMK37 Update'),id:{model:'ota-SMK-37',version:983,text:'ota-SMK-37_983'}};
  }}
  const found=await startDeviceUpdater(bus,Stock,()=>{},{confirmed:true});
  assert.equal(found.link.output.name,'TLBX-1 Void-Seed SMK37 Update');
  assert.equal(stock.sent.length,1);
 }
 for(const scenario of ['still connected','peer left','wrong family','transient loader','wrong link','loader dropped','peer dropped','selected returned']){
  const first=mk('2- TLBX-1 FMMI SMK37 In'),peer=mk('TLBX-1 FMMI SMK37');
  const bus=acc([first,peer]);
  let link;
  class Race{async waitForAny(){
   if(scenario==='transient loader')transition(bus,mk('Melodee'));
   if(scenario==='peer left')bus.outputs.delete(peer.id);
   link=transition(bus,scenario==='still connected'?peer:first,scenario==='wrong family'?'Melodee Update':undefined);
   // Restore the final snapshot so only the event observer can detect the interruption.
   if(scenario==='loader dropped'||scenario==='peer dropped'){
    const p=scenario==='loader dropped'?link.input:peer;
    notifyPort(bus,p,'disconnected');
    notifyPort(bus,p,'connected');
   }
   if(scenario==='selected returned'){
    notifyPort(bus,first,'connected');
    notifyPort(bus,first,'disconnected');
   }
   if(scenario==='wrong link')link.input={...link.input,id:'different'};
   return {link,id:{model:'ota-SMK-37',version:984,text:'ota-SMK-37_984'}};
  }}
  await assert.rejects(startDeviceUpdater(bus,Race,()=>{},{confirmed:true,outputId:first.id}),/Could not match/);
  assert.equal(link.closed,true);
  assert.equal(peer.sent.length,0);
 }
 const loader=(input,output)=>({id:{model:'ota-SMK-37',version:982,text:'ota-SMK-37_982'},name:ld.name,link:{input:{id:input,state:'connected'},output:{id:output,state:'connected'}}});
 const verified=loader('in','out');
 assert.ok(sameLoader(verified,loader('in','out')));
 assert.ok(!sameLoader(verified,loader('in','other')));
 assert.ok(!sameLoader(verified,loader('other','out')));
 for(const kind of ['input','output']){
  const changed=loader('in','out');
  changed.link[kind].state='disconnected';
  assert.equal(sameLoader(changed,verified),false);
  assert.equal(sameLoader(verified,changed),false);
  delete changed.link[kind].state;
  assert.equal(sameLoader(changed,verified),false);
  assert.equal(sameLoader(verified,changed),false);
 }
 console.log('PASS automatic and manual entry, conflicting loaders and changed MIDI ports');
}

// The updater's own port filter must accept every TLBX-1 firmware, SynDRM included:
// a keyboard already running SynDRM enters its updater as "TLBX-1 SynDRM SMK37 Update".
{const {SMK_PORT_NAMES}=await import('../vendor/melodee/web/installer/fm1ota.js');
 for(const n of ['TLBX-1 SynDRM SMK37','TLBX-1 SynDRM SMK37 Update','2- TLBX-1 SynDRM SMK37 Update','TLBX-1 MonoMI SMK37 Update','Melodee Update'])assert.ok(SMK_PORT_NAMES.test(n),n);
 assert.ok(!SMK_PORT_NAMES.test('SSL V-MIDI Port 1'));
 console.log('PASS updater port filter: every TLBX-1 name, SynDRM included');}
