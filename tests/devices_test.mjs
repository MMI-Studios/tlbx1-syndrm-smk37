// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import fs from 'node:fs';
let Processor;
globalThis.AudioWorkletProcessor=class{port={postMessage:m=>{if(m.type==='error')throw Error(m.error)}}};
globalThis.registerProcessor=(_,c)=>Processor=c;
await import('../web/worklet.js');
const module=new WebAssembly.Module(fs.readFileSync(new URL('../web/syndrm.wasm',import.meta.url)));
const p=new Processor({processorOptions:{module}}),e=p.e;
const press=b=>{e.af_button(b,1,0);e.af_button(b,0,0)};
const setting=s=>e.vf_setting(s);
const signal=new Float32Array(e.memory.buffer,e.af_output(),512);
function render(blocks){
 let peak=0,side=0;
 for(let k=0;k<blocks;k++){
  e.af_render(256);
  for(let i=0;i<512;i+=2){
   peak=Math.max(peak,Math.abs(signal[i]),Math.abs(signal[i+1]));
   side=Math.max(side,Math.abs(signal[i]-signal[i+1]));
  }
 }
 assert(peak<=.751);
 return {peak,side};
}
for(let i=0;i<64;i++){
 assert(e.af_patch_load(i));
 assert.equal(setting(8)+setting(76),0);
}
e.af_init();
press(7);e.af_encoder(2,2);assert.equal(setting(7),24);
e.af_encoder(3,1);assert.equal(setting(9),1);
press(10);press(15);assert.equal(e.af_control_get(0),14);
e.af_encoder(5,1);e.af_pad(2,1);e.af_pad(2,0);e.af_encoder(4,9);
assert.equal(setting(30),9);
press(15);assert.equal(e.af_control_get(0),15);
e.af_encoder(0,1);e.af_encoder(1,50);e.af_encoder(2,40);e.af_encoder(3,165);
assert.equal(setting(76),1);assert.equal(setting(77),100);
e.af_key(48,100);
assert(render(72).side>0);
e.af_encoder(7,1);e.af_key(60,0);render(240);
assert(render(32).peak>0);
press(15);assert.equal(e.af_control_get(0),16);
e.af_encoder(3,50);e.af_encoder(5,1);
assert.equal(setting(87),50);assert.equal(setting(89),1);
for(const v of [8,12,16,24]){
 assert(e.vf_set_setting(7,v));assert(render(96).peak>0);
}
for(let lane=0;lane<14;lane++){
 for(const [kind,value] of [[7,lane%2],[8,lane%4],[11,1-lane%2],[12,lane+1],[13,14-lane]])
  assert(e.vf_set(14*lane+kind,value));
}
e.vf_set_setting(3,1);
const saved=p.project();
assert.throws(()=>p.validate({...saved,devices:saved.devices.map((v,i)=>i===70?0:v)}));
assert(e.af_patch_save(0));
const bytes=new Uint8Array(e.memory.buffer,e.af_patch_buffer(),e.af_patch_bytes());
assert.equal(bytes.length,232);
assert(e.af_patch_complete(e.af_patch_request_id(),1,bytes.length));
e.af_patch_load(1);
assert(e.af_patch_load(64)&&e.af_patch_complete(e.af_patch_request_id(),1,bytes.length));
for(const field of ['devices','params','fx','settings'])assert.deepEqual(p.project()[field],saved[field]);
// Recreate the legacy 224-byte record with one byte per lane parameter.
saved.params.forEach((v,i)=>{
 const k=i%14;
 bytes[12+i]=[7,8,11,12,13].includes(k)||(i>=98&&k===4)?v:Math.round(v*200);
});
saved.fx.forEach((v,i)=>bytes[208+i]=v+(i===5?64:0));
bytes[215]=saved.settings[3];
new DataView(bytes.buffer,bytes.byteOffset).setUint32(216,saved.settings[2],true);
let hash=2166136261;
for(const x of bytes.subarray(0,220))hash=Math.imul(hash^x,16777619);
new DataView(bytes.buffer,bytes.byteOffset).setUint32(220,hash,true);
assert(e.af_patch_load(64)&&e.af_patch_complete(e.af_patch_request_id(),1,224));
assert.equal(setting(8)+setting(76),0);
assert.deepEqual(p.project().params,saved.params);
p.command(['load',saved]);assert.deepEqual(p.project(),saved);
p.command(['load',{...saved,devices:undefined,grainBudget:undefined}]);
assert.equal(setting(8)+setting(76),0);assert.equal(setting(7),12);
e.af_init();e.af_key(48,110);e.vf_fx_set(2,115);
press(1);render(90);
e.af_button(0,1,0);press(10);e.af_button(0,0,0);
e.af_encoder(0,1);assert.equal(setting(8),1);
e.af_encoder(2,-6);
for(let i=12;i<76;i++)e.vf_set_setting(i,0);
press(7);e.af_encoder(3,1);
assert.equal(render(16).peak,0);
e.af_encoder(3,-1);assert(render(70).peak>0);
assert.equal(e.af_control_get(4),1);
e.af_init();assert(e.vf_kit_load(1));
for(let l=0;l<14;l++){
 for(let step=0;step<16;step++)assert(e.vf_set_step(l*128+step,110));
 assert(e.vf_set_lock(0,l,5,160));
}
assert(e.vf_set_lock(0,7,4,5));
const locks=p.project().locks;
for(const [k,v] of [[76,1],[77,100],[78,64],[79,225],[87,90],[7,24],[8,1],[9,1],[10,4]])
 assert(e.vf_set_setting(k,v));
for(let i=0;i<64;i++)e.vf_set_setting(12+i,i%2?0:15);
press(1);assert(render(300).side>0);
for(const limit of [8,16,12,24,8]){
 assert(e.vf_set_setting(7,limit));
 assert.equal(setting(7),limit);
 assert(render(200).side>0);
}
assert.deepEqual(p.project().locks,locks);assert(e.af_control_get(5)>0);
console.log('SynDRM grain, freeze, G8, live routing, legacy patch and project checks passed');
