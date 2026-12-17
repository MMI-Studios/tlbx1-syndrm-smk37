// SPDX-License-Identifier: GPL-3.0-only
// Saved-data backup and restore for the updater page. Talks to the firmware that is
// running (not the device updater) over its storage protocol. Backup reads only;
// restore writes only after the user confirms and only a SynDRM backup to SynDRM.
import {StorageClient,FAMILIES,backupOwner} from './storage-protocol.mjs?v=restore1';

const APP=/^(?:\d+- )?(?:TLBX-1 (?:Animate|Void-Seed|FMMI|MonoMI|SynDRM) SMK37|Melodee|SMK-37(?: Pro| Elite)?(?: Midi)?)(?: In| Out)?$/i;
const base=name=>(name||'').replace(/^\d+- /,'').replace(/ (?:In|Out)$/i,'').toLowerCase();

export function appPorts(access,outputId=''){
 const live=kind=>[...access[kind].values()].filter(p=>p.state!=='disconnected'&&APP.test(p.name||''));
 const outputs=live('outputs').filter(p=>!outputId||p.id===outputId);
 if(!outputs.length)throw Error('No running TLBX-1 firmware is visible (TLBX-1 … SMK37). If the keyboard is in its updater, unplug and replug it first. Nothing was read or written.');
 if(outputs.length>1)throw Error('Several SMK outputs are visible; choose yours under Other options. Nothing was read or written.');
 const output=outputs[0],input=live('inputs').find(p=>base(p.name)===base(output.name));
 if(!input)throw Error(`No input matching ${output.name} is visible. Nothing was read or written.`);
 return {input,output};
}

function exchanger({input,output},timeoutMs){
 return async payload=>{await input.open();await output.open();return new Promise((resolve,reject)=>{let timer;
  const listener=e=>{const p=e.data;if(p.length<10||p[0]!==240||p[1]!==125||p[2]!==payload[1]||p[3]!==70||p[4]!==1||p[5]!==(payload[4]|64)||p[6]!==payload[5]||p[7]!==payload[6])return;
   clearTimeout(timer);input.removeEventListener('midimessage',listener);resolve(new Uint8Array(p));};
  input.addEventListener('midimessage',listener);
  timer=setTimeout(()=>{input.removeEventListener('midimessage',listener);reject(Error('The keyboard did not answer the storage request.'));},timeoutMs);
  output.send([240,...payload,247]);});};
}

/* Find which firmware family answers; every TLBX-1 firmware supports status (1). */
export async function connectStorage(access,outputId,log){
 const ports=appPorts(access,outputId);
 const names={77:'SynDRM/MonoMI',65:'Animate',86:'Void-Seed',70:'FMMI'};
 for(const family of FAMILIES){const client=new StorageClient(exchanger(ports,1500),family);
  try{const s=await client.status();if(s.supported){client.exchange=exchanger(ports,8000);log(`Storage protocol answered on ${ports.output.name}.`);return {client,status:s,ports};}
   log(`${names[family]} storage on ${ports.output.name}: answered, but storage is not available (identity or calibration check failed).`);}
  catch(e){log(`${names[family]} storage on ${ports.output.name}: ${e.message}`);}}
 throw Error('The running firmware did not answer a storage request (identity or calibration checks may have failed). Nothing was read or written.');
}

export function backupName(backup,now=new Date()){
 const p=n=>String(n).padStart(2,'0'),stamp=`${now.getFullYear()}-${p(now.getMonth()+1)}-${p(now.getDate())}-${p(now.getHours())}${p(now.getMinutes())}`;
 return `${backup.owner?.name||'TLBX-1'}-saved-${stamp}.bin`;
}

export async function backupSaved(access,outputId,log){
 const {client}=await connectStorage(access,outputId,log);
 const b=await client.readBackup(f=>log(`Reading saved data: ${Math.round(f*100)}%`));
 if(!b.owner?.name)log('Read the storage area, but it holds no recognised TLBX-1 data (it may be empty or uninitialized).');
 return b;
}

export async function restoreSaved(access,outputId,data,log){
 const owner=backupOwner(data);
 if(!owner||owner.name!=='SynDRM')throw Error(owner?.name?`This is a ${owner.name} backup; restore it with ${owner.name}'s updater once it supports restore. Nothing was written.`:'Not a TLBX-1 saved-data backup. Nothing was written.');
 const {client}=await connectStorage(access,outputId,log);
 const s=await client.restore(data,f=>log(`Restoring: ${Math.round(f*100)}%`));
 return s;
}
