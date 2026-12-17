// SPDX-License-Identifier: GPL-3.0-only
import fs from 'node:fs/promises';import assert from 'node:assert/strict';
let Processor;globalThis.AudioWorkletProcessor=class{constructor(){this.messages=[];this.port={postMessage:m=>this.messages.push(m)};}};globalThis.registerProcessor=(_n,c)=>Processor=c;
await import('../web/worklet.js');const module=await WebAssembly.compile(await fs.readFile(new URL('../web/syndrm.wasm',import.meta.url)));const p=new Processor({processorOptions:{module}});
p.command(['key',48,100]);let peak=0;for(let i=0;i<1000;i++){const l=new Float32Array(128),r=new Float32Array(128);p.process([],[[l,r]]);for(const v of l){assert(Number.isFinite(v));peak=Math.max(peak,Math.abs(v));}}assert(peak>0&&peak<=.751);
p.command(['preset',20]);const saved=p.project();assert.equal(saved.steps.length,14*128);assert(saved.steps.some(Boolean));
p.command(['preset',0]);p.command(['load',saved]);assert.deepEqual(p.project(),saved);const bad=structuredClone(saved);bad.params[0]=NaN;p.command(['load',bad]);assert.deepEqual(p.project(),saved);assert(p.messages.some(m=>m.type==='error'));
for(let i=0;i<196;i++){const invalid=structuredClone(saved);invalid.params[i]=Infinity;assert.throws(()=>p.validate(invalid));}
assert.equal(saved.version,2);assert(saved.locks.length>0);const factoryLocks=saved.locks;
p.command(['preset',0]);p.command(['load',saved]);p.e.vf_clear_locks();for(const[s,l,k,v]of[[0,0,0,150],[4,1,8,2],[8,3,11,0]])assert.equal(p.e.vf_set_step(l*128+s,100)&&p.e.vf_set_lock(s,l,k,v),1);const locked=p.project();assert.deepEqual(locked.locks,[[0,0,0,150],[4,1,8,2],[8,3,11,0]]);
p.command(['preset',20]);assert.deepEqual(p.project().locks,factoryLocks);p.command(['load',locked]);assert.deepEqual(p.project(),locked);
const v1=structuredClone(locked);v1.version=1;delete v1.locks;p.command(['load',v1]);assert.deepEqual(p.project().locks,[]);p.command(['load',locked]);
for(const bad of [[0,14,0,1],[0,0,6,1],[0,0,8,4],[0,0,0,201],[128,0,0,1],[0,0,0],[0,7,4,52]]){const invalid=structuredClone(locked);invalid.locks.push(bad);assert.throws(()=>p.validate(invalid));}
const dup=structuredClone(locked);dup.locks.push([0,0,0,10]);assert.throws(()=>p.validate(dup));
const badStep=structuredClone(saved);badStep.steps[5]=128;assert.throws(()=>p.validate(badStep));
assert(p.messages.filter(m=>m.type==='state').every(m=>m.state.display.length<=64*56));console.log('SynDRM WASM sound, project roundtrip, invalid-import preservation and display bounds passed; peak',peak);


const {checkPatchStorage}=await import('./patch_worklet_check.mjs');
checkPatchStorage(p,p.messages);
