// SPDX-License-Identifier: GPL-3.0-only
// Saved-data backup and restore for the updater page. Talks to the firmware that is
// running (not the device updater) over its storage protocol. Backup reads only;
// restore writes only after the user confirms and only a matching instrument backup.
import {StorageClient,OWNERS,FAMILIES,backupOwner,get32,crc32} from './storage-protocol.mjs?v=shared2';

const APP=/^(?:\d+- )?(?:TLBX-1 (?:Animate|Void-Seed|FMMI|MonoMI|SynDRM|Tape-Deck|HexR) SMK37|Melodee|SMK-37(?: Pro| Elite)?(?: Midi)?)(?: In| Out)?$/i;
const base=name=>(name||'').replace(/^\d+- /,'').replace(/ (?:In|Out)$/i,'').toLowerCase();

// TLBX37 v1. Ordered lengths preserve empty slots. The trailing CRC covers
// the header, every length, the original bank and the unconverted device bytes.
const signature=[84,76,66,88,51,55,0,1];
const libraries=new Map([
 ['Animate',[4,512]],['SynDRM',[16,4096]],['HexR',[16,4096]],['Tape-Deck',[1,88200]]
]);
function validSize(name,n){
 if(!n)return true;
 if(name==='Animate')return n===512;
 if(name==='Tape-Deck')return n>=256&&n<=88200&&n%2===0;
 return n>=2&&n<=4096;
}
function requireValid(ok){
 if(!ok)throw Error('Damaged or incompatible instrument backup. Choose a verified file.');
}
function pack(bank,slots){
 const size=20+4*slots.length+bank.length+slots.reduce((n,s)=>n+s.length,0);
 const data=new Uint8Array(size),view=new DataView(data.buffer);
 data.set(signature);
 view.setUint32(8,bank.length,true);
 view.setUint32(12,slots.length,true);
 let at=16+4*slots.length;
 data.set(bank,at);at+=bank.length;
 slots.forEach((slot,i)=>{
  view.setUint32(16+4*i,slot.length,true);
  data.set(slot,at);at+=slot.length;
 });
 view.setUint32(at,crc32(data.subarray(0,at)),true);
 return data;
}
function unpack(data){
 if(!signature.slice(0,6).every((b,i)=>data[i]===b))
  return {owner:backupOwner(data),bank:data,slots:null};
 requireValid(data.length>=16&&data.length<=230000&&signature.every((b,i)=>data[i]===b));
 const view=new DataView(data.buffer,data.byteOffset,data.length);
 const word=i=>view.getUint32(i,true),end=data.length-4;
 requireValid(word(end)===crc32(data.subarray(0,end)));
 const length=word(8);
 // Animate and HexR share a bank size. Use an explicit slot count in the header.
 const start=16+4*word(12);
 requireValid([1,4,16].includes(word(12))&&start+length<=end);
 const bank=data.subarray(start,start+length),owner=backupOwner(bank);
 requireValid(libraries.get(owner?.name)?.[0]===word(12));
 const slots=[];
 let at=start+length;
 for(let i=0;i<word(12);i++){
  const n=word(16+4*i);
  requireValid(validSize(owner.name,n)&&at+n<=end);
  slots.push(data.subarray(at,at+n));at+=n;
 }
 requireValid(at===end);
 return {owner:{...owner,audioSlots:slots.length,occupied:slots.filter(s=>s.length).length},bank,slots};
}
export function savedOwner(data){return unpack(data).owner;}

async function directory(client,name,i){
 const p=await client.call(20,[i]),[count,limit]=libraries.get(name);
 if(p.length!==20||get32(p,0)!==count||get32(p,5)!==limit)
  throw Error('Incompatible audio library. Check the running firmware.');
 const length=get32(p,10),sum=get32(p,15);
 if(!validSize(name,length)||(!length&&sum))throw Error('Invalid audio directory.');
 return {length,sum};
}
async function readSlot(client,name,i){
 const {length,sum}=await directory(client,name,i);
 const bytes=new Uint8Array(length);
 for(let off=0;off<length;off+=128){
  const n=Math.min(128,length-off),p=await client.call(21,[i,off,n]);
  if(p.length!==2*n)throw Error('Incomplete audio transfer.');
  for(let j=0;j<n;j++){
   if(p[j*2]>127||p[j*2+1]>1)throw Error('Invalid audio bytes.');
   bytes[off+j]=p[j*2]|p[j*2+1]<<7;
  }
 }
 if(crc32(bytes)!==sum)throw Error('Audio verification failed in slot '+(i+1)+'.');
 return bytes;
}
async function sameDevice(client,name,unit){
 const id=await client.identity();
 if(!id.mounted||id.name!==name||id.unit!==unit)throw Error('Storage or keyboard changed. Reconnect and retry.');
}
export async function includeAudio(client,b,log){
 const name=b.owner?.name,library=libraries.get(name);
 if(!library)return b;
 await sameDevice(client,name,b.unit);
 const slots=[];
 for(let i=0;i<library[0];i++){
  log('Reading user audio '+(i+1)+'/'+library[0]);
  slots.push(await readSlot(client,name,i));
 }
 for(const [i,bytes] of slots.entries()){
  const {length,sum}=await directory(client,name,i);
  if(length!==bytes.length||sum!==crc32(bytes))throw Error('Audio changed during backup. Retry without editing the library.');
 }
 await sameDevice(client,name,b.unit);
 const data=pack(b.data,slots);
 return {...b,data,owner:savedOwner(data),crc:crc32(data)};
}
function equal(a,b){return a.length===b.length&&a.every((v,i)=>v===b[i]);}
async function restoreAudio(client,owner,unit,slots,log){
 for(const [i,bytes] of slots.entries()){
  log('Restoring user audio '+(i+1)+'/'+slots.length);
  await sameDevice(client,owner.name,unit);
  if(equal(await readSlot(client,owner.name,i),bytes))continue;
  const result=await client.call(22,[owner.magic,unit,i,bytes.length,crc32(bytes),0x41554431]);
  if(result.length!==5)throw Error('Invalid audio write acknowledgement.');
  const nonce=get32(result,0);
  for(let off=0;off<bytes.length;off+=128){
   const chunk=bytes.subarray(off,off+128);
   const ack=await client.call(23,[nonce,off,chunk.length,crc32(chunk)],chunk);
   if(ack.length!==5||get32(ack,0)!==off+chunk.length)throw Error('Audio transfer out of sequence.');
  }
  if(!equal(await readSlot(client,owner.name,i),bytes))throw Error('Audio readback failed.');
 }
 await sameDevice(client,owner.name,unit);
}
export async function restoreInstrument(client,data,log){
 const {bank,slots,owner}=unpack(data);
 if(!owner?.name)throw Error('Unknown backup.');
 const id=await client.identity();
 if(id.name!==owner.name)throw Error('Wrong instrument. Nothing was written.');
 if(slots&&id.mounted)await directory(client,id.name,0);
 const status=await client.restore(bank,f=>log(`${f<=.5?'Checking backup':'Restoring'}: ${Math.round(f*100)}%`));
 if(slots){
  try{await restoreAudio(client,owner,id.unit,slots,log);}
  catch(error){throw Error('Patches restored but audio is incomplete. Keep the file and retry the entire restore. '+error.message);}
 }
 return status;
}

export function appPorts(access,outputId=''){
 const live=kind=>[...access[kind].values()].filter(p=>p.state!=='disconnected'&&APP.test(p.name||''));
 const outputs=live('outputs').filter(p=>!outputId||p.id===outputId);
 if(!outputs.length)throw Error('No running TLBX-1 firmware is visible (TLBX-1 … SMK37). If the keyboard is in its updater, unplug and replug it first. Nothing was read or written.');
 if(outputs.length>1)throw Error('Several SMK outputs are visible; choose yours under Other options. Nothing was read or written.');
 const output=outputs[0],matches=live('inputs').filter(p=>base(p.name)===base(output.name));
 if(matches.length>1)throw Error('Multiple matching inputs. Connect one keyboard.');
 const input=matches[0];
 if(!input)throw Error(`No input matching ${output.name} is visible. Nothing was read or written.`);
 return {input,output};
}

function exchanger({input,output},timeoutMs){
 return async payload=>{await input.open();await output.open();return new Promise((resolve,reject)=>{let timer;
  const listener=e=>{const p=e.data;if(p.length<10||p[0]!==240||p[1]!==125||p[2]!==payload[1]||p[3]!==70||p[4]!==1||p[5]!==(payload[4]|64)||p[6]!==payload[5]||p[7]!==payload[6])return;
   clearTimeout(timer);input.removeEventListener('midimessage',listener);resolve(new Uint8Array(p));};
  input.addEventListener('midimessage',listener);
  timer=setTimeout(()=>{input.removeEventListener('midimessage',listener);reject(Error('The keyboard did not answer the storage request.'));},timeoutMs);
  try{output.send([240,...payload,247]);}
  catch(error){clearTimeout(timer);input.removeEventListener('midimessage',listener);reject(error);}});};
}

/* Find which firmware family answers; every TLBX-1 firmware supports status (1). */
export async function connectStorage(access,outputId,log){
 const ports=appPorts(access,outputId);
 const owned=[ports.input,ports.output].filter(p=>p.connection!=='open');
 const close=async()=>{await Promise.allSettled(owned.map(async p=>p.close?.()));};
 const names={77:'SynDRM/MonoMI',65:'Animate',86:'Void-Seed',70:'FMMI',84:'Tape-Deck',72:'HexR'};
 for(const family of FAMILIES){const client=new StorageClient(exchanger(ports,1500),family);
  try{const s=await client.status();if(s.supported){client.exchange=exchanger(ports,8000);log(`Storage protocol answered on ${ports.output.name}.`);return {client,status:s,ports,close};}
   log(`${names[family]} storage on ${ports.output.name}: answered, but storage is not available (identity or calibration check failed).`);}
  catch(e){log(`${names[family]} storage on ${ports.output.name}: ${e.message}`);}}
 await close();
 throw Error('The running firmware did not answer a storage request (identity or calibration checks may have failed). Nothing was read or written.');
}

export function backupName(backup,now=new Date()){
 const p=n=>String(n).padStart(2,'0'),stamp=`${now.getFullYear()}-${p(now.getMonth()+1)}-${p(now.getDate())}-${p(now.getHours())}${p(now.getMinutes())}`;
 return `${backup.owner?.name||'TLBX-1'}-${backup.owner?.audioSlots?'complete':'saved'}-${stamp}.bin`;
}

export async function backupSaved(access,outputId,log){
 const {client,status,close}=await connectStorage(access,outputId,log);
 try{
 if(!status.mounted)throw Error('No active bank for this firmware. Finish storage setup or reconnect the previous firmware.');
 const b=await client.readBackup(f=>log(`Reading saved data: ${Math.round(f*100)}%`));
 if(!b.owner?.name)throw Error('No recognized bank. Backup stopped.');
 return await includeAudio(client,b,log);
 }finally{await close();}
}

export async function restoreSaved(access,outputId,data,log){
 const owner=savedOwner(data);
 if(!owner?.name)throw Error('Unknown backup.');
 const {client,close}=await connectStorage(access,outputId,log);
 try{
  return await restoreInstrument(client,data,log);
 }finally{await close();}
}

export async function finishBank(access,name,log,confirm,keep=false,outputId=''){
 // Wait for both halves of the selected application port after re-enumeration.
 for(let tries=0;tries<40;tries++){
  try{appPorts(access,outputId);break;}
  catch(error){
   if(tries===39)throw Error(error.message+' Refresh MIDI ports, select the keyboard and use Finish storage setup.');
   await new Promise(resolve=>setTimeout(resolve,200));
  }
 }
 const {client,ports,close}=await connectStorage(access,outputId,log);
 try{
 client.exchange=exchanger(ports,30000);
 const id=await client.identity();
 if(id.name!==name)throw Error('Unexpected running instrument. Storage setup stopped.');
 if(id.mounted){log('Compatible saved patches and settings preserved.');return;}
 if(await client.pendingRestore())throw Error('Restore was interrupted. Retry Restore to keyboard with the saved backup before switching instruments.');
 let warning=keep?'Move the previous '+name+' bank and erase every other instrument’s saves?':
  'Erase ALL instrument saves and settings on this keyboard and start an empty '+name+' bank?';
 if(!keep&&['FMMI','MonoMI','Void-Seed','SynDRM'].includes(name)&&
    confirm('Do you have a legacy '+name+' bank to preserve? Choose OK to migrate it, or Cancel to review the erase option.')){
  keep=true;
  warning='Move the previous '+name+' bank and erase every other instrument’s saves?';
 }
 if(!confirm(warning+' Uploaded samples, tape audio and wavetables will also be erased. Keep a complete backup first. Older patch-only files exclude user audio. This cannot be undone.'))throw Error('Storage setup cancelled. No bank was erased.');
 const now=appPorts(access,outputId);
 if(now.input!==ports.input||now.output!==ports.output)throw Error('Keyboard changed. Storage setup stopped.');
 const owner=Number(Object.keys(OWNERS).find(key=>OWNERS[key]===name));
 try{await client.call(8,[owner,id.unit,Number(keep),0x53574150]);}
 catch(error){
  if(keep&&error.status===7)throw Error('No valid legacy bank was found for this keyboard. If you have no legacy saves, choose Finish storage setup and review the erase warning. Otherwise stop and check your backup.');
  throw error;
 }
 const after=await client.identity();
 if(!after.mounted||after.unit!==id.unit||after.name!==name)throw Error('Storage setup did not verify.');
 log(name+' storage ready. Restart the keyboard to reload saved settings.');
 }finally{await close();}
}
