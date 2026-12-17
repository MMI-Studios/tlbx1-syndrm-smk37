// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
export function checkPatchStorage(processor,messages){
 const e=processor.e;
 assert.equal(e.vf_preset_count(),64);
 e.af_init();
 e.vf_set_step(0,72);
 const expected=Array.from({length:7},(_,i)=>e.vf_fx_get(i));
 processor.command(['patch-save',63]);
 const request=messages.findLast(m=>m.type==='patch-storage');
 assert.equal(request.op,2);assert.equal(request.slot,63);assert(request.data instanceof Uint8Array);assert(request.data.length<=440);
 assert.equal(e.af_patch_status(),4);
 processor.command(['patch-result',request.id+1,true,null]);assert.equal(e.af_patch_pending(),2);
 processor.command(['patch-result',request.id,true,null]);assert.equal(e.af_patch_status(),1);
 e.vf_fx_set(5,-40);
 processor.command(['preset',127]);
 const load=messages.findLast(m=>m.type==='patch-storage');assert.equal(load.op,1);assert.notEqual(load.id,request.id);
 processor.command(['patch-result',load.id,true,request.data]);
 assert.deepEqual(Array.from({length:7},(_,i)=>e.vf_fx_get(i)),expected);assert.equal(e.vf_step(0),72);
 processor.command(['preset',126]);const fail=messages.findLast(m=>m.type==='patch-storage');
 processor.command(['patch-result',fail.id,false,null]);assert.equal(e.af_patch_status(),3);assert.equal(e.vf_step(0),72);
 processor.command(['preset',127]);const corrupt=messages.findLast(m=>m.type==='patch-storage'),bytes=request.data.slice();bytes[20]^=1;
 processor.command(['patch-result',corrupt.id,true,bytes]);assert.equal(e.af_patch_status(),3);assert.deepEqual(Array.from({length:7},(_,i)=>e.vf_fx_get(i)),expected);
 console.log('User patch worklet: U4 slot16 durable acknowledgement, stale reply, sound-only load and invalid/missing payload preservation passed');
}

