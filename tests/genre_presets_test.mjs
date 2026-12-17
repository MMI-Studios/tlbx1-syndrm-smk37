// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import fs from 'node:fs';
const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(new URL('../web/syndrm.wasm',import.meta.url)))).exports;
const tempos=[[128,132,126,136,130,124,134,128,138,132,126,140,130,136,124,134],[64,68,72,60,76,66,70,62,80,74,68,72,64,78,66,70],[132,136,138,128,140,134,142,130,136,138,132,144,128,140,134,138]];
const LANES=14,STEPS=128,COUNT=196,patterns=new Set(),kits=new Set(),report=[];let lockTotal=0;
for(let i=16;i<64;i++){
 e.af_init();e.vf_preset_load(i);const bank=Math.floor(i/16)-1;
 assert.equal(e.af_control_get(4),0);assert.equal(e.vf_setting(0),tempos[bank][i%16]);
 const seq=Array.from({length:LANES*STEPS},(_,k)=>e.vf_step(k));
 assert.ok(seq.slice(7*STEPS).filter(Boolean).length>16,`patch ${i}: sample lanes play`);assert.ok(Array.from({length:7},(_,l)=>e.vf_get((7+l)*14+4)).every(v=>v>=1),`patch ${i}: sample kit loaded`);
 for(const v of seq)assert.ok(v===0||v===48||v===100||v===127);
 for(let page=0;page<8;page++)assert.ok(Array.from({length:7},(_,l)=>seq.slice(l*STEPS+page*16,l*STEPS+page*16+16)).flat().some(Boolean),`patch ${i} page ${page}`);
 const locks=e.vf_lock_count();assert.ok(locks>0&&locks<=320,`patch ${i}: ${locks} locks`);for(let k=0;k<locks;k++){const v=e.vf_lock(k)>>>0,s=v>>>16,l=v>>>12&15;assert.ok(seq[l*STEPS+s]>0,`patch ${i}: lock on an empty step`);}lockTotal+=locks;
 patterns.add(JSON.stringify(seq));kits.add(JSON.stringify(Array.from({length:COUNT},(_,k)=>e.vf_get(k))));
 e.af_button(1,1,0);e.af_button(1,0,0);assert.equal(e.af_control_get(4),1);
 let energy=0,peak=0,n=0;const blocks=Math.ceil(128*15/e.vf_setting(0)*44100/256);
 for(let b=0;b<blocks;b++){e.af_render(256);const audio=new Float32Array(e.memory.buffer,e.af_output(),512);for(const v of audio){assert.ok(Number.isFinite(v)&&Math.abs(v)<=.751);energy+=v*v;n++;peak=Math.max(peak,Math.abs(v));}}
 const rms=10*Math.log10(energy/n);report.push([i,rms.toFixed(1),(20*Math.log10(peak)).toFixed(1)]);
 assert.ok(rms>-45,`quiet groove ${i}: ${rms}`);assert.ok(peak<.75,`clipping groove ${i}`);
}
assert.equal(patterns.size,48);assert.equal(kits.size,48);
if(process.env.SYNDRM_LEVELS)console.log(report.map(r=>r.join(' ')).join('\n'));
console.log(`SynDRM: 48 unique kits and eight-bar fourteen-lane grooves with sample kits and ${lockTotal} step locks, BPM and bounded audio passed.`);
