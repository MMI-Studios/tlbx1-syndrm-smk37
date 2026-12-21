// SPDX-License-Identifier: GPL-3.0-only
// Browser user patches stay local to this engine; resolve writes only after commit.
export function patchStore(name){
 let opened;
 const db=()=>opened??=(new Promise((resolve,reject)=>{
  const r=indexedDB.open(name,1);
  r.onupgradeneeded=()=>r.result.createObjectStore('patches');
  r.onsuccess=()=>resolve(r.result);r.onerror=()=>reject(r.error);
 })).catch(error=>{opened=undefined;throw error;});
 async function transact(mode,action){
  const database=await db();
  return new Promise((resolve,reject)=>{
   const tx=database.transaction('patches',mode);let result;
   const r=action(tx.objectStore('patches'));
   r.onsuccess=()=>{result=r.result;};
   tx.oncomplete=()=>resolve(result);tx.onerror=()=>reject(tx.error);tx.onabort=()=>reject(tx.error||Error('Storage transaction cancelled'));
  });
 }
 const valid=s=>Number.isInteger(s)&&s>=0&&s<64;
 return {
  async masks(){const keys=await transact('readonly',s=>s.getAllKeys());const m=[0,0,0,0];for(const k of keys)if(valid(k))m[k>>4]|=1<<(k&15);return m;},
  async service(request){
   if(!valid(request.slot))throw Error('Invalid user patch slot');
   if(request.op===2){if(!(request.data instanceof Uint8Array)||request.data.length>440)throw Error('Invalid patch payload');await transact('readwrite',s=>s.put(request.data.slice(),request.slot));return null;}
   const data=await transact('readonly',s=>s.get(request.slot));
   if(!(data instanceof Uint8Array)||data.length>440)throw Error('User patch is empty or invalid');
   return data;
  }
 };
}

