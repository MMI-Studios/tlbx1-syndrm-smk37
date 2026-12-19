// SPDX-License-Identifier: GPL-3.0-only
// Saved-data backup and restore for the updater page. Talks to the firmware that is
// running (not the device updater) over its storage protocol. Backup reads only;
// restore writes only after the user confirms and only a matching instrument backup.
import {StorageClient,OWNERS,FAMILIES,backupOwner} from './storage-protocol.mjs?v=shared1';

const APP=/^(?:\d+- )?(?:TLBX-1 (?:Animate|Void-Seed|FMMI|MonoMI|SynDRM|Tape-Deck|HexR) SMK37|Melodee|SMK-37(?: Pro| Elite)?(?: Midi)?)(?: In| Out)?$/i;
const base=name=>(name||'').replace(/^\d+- /,'').replace(/ (?:In|Out)$/i,'').toLowerCase();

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
  output.send([240,...payload,247]);});};
}

/* Find which firmware family answers; every TLBX-1 firmware supports status (1). */
export async function connectStorage(access,outputId,log){
 const ports=appPorts(access,outputId);
 const names={77:'SynDRM/MonoMI',65:'Animate',86:'Void-Seed',70:'FMMI',84:'Tape-Deck',72:'HexR'};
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
 const {client,status}=await connectStorage(access,outputId,log);
 if(!status.mounted)throw Error('No active bank for this firmware. Finish storage setup or reconnect the previous firmware.');
 const b=await client.readBackup(f=>log(`Reading saved data: ${Math.round(f*100)}%`));
 if(!b.owner?.name)log('Read the storage area, but it holds no recognised TLBX-1 data (it may be empty or uninitialized).');
 return b;
}

export async function restoreSaved(access,outputId,data,log){
 const owner=backupOwner(data);
 if(!owner?.name)throw Error('Unknown backup.');
 const {client}=await connectStorage(access,outputId,log);
 const s=await client.restore(data,f=>log(`Restoring: ${Math.round(f*100)}%`));
 return s;
}

export async function finishBank(access,name,log,confirm,keep=false){
 // USB application ports may reappear after the loader reports success.
 for(let tries=0;tries<40;tries++){
  if([...access.outputs.values()].some(p=>p.state==='connected'&&APP.test(p.name||'')))break;
  await new Promise(resolve=>setTimeout(resolve,200));
 }
 const {client,ports}=await connectStorage(access,'',log);
 client.exchange=exchanger(ports,30000);
 const id=await client.identity();
 if(id.name!==name)throw Error('Unexpected running instrument. Storage setup stopped.');
 if(id.mounted){log('Compatible saved patches and settings preserved.');return;}
 let warning=keep?'Move the previous '+name+' bank and erase every other instrument’s saves?':
  'Erase ALL instrument saves and settings on this keyboard and start an empty '+name+' bank?';
 if(!keep&&['FMMI','MonoMI','Void-Seed','SynDRM'].includes(name)&&
    confirm('Do you have a legacy '+name+' bank to preserve? Choose OK to migrate it, or Cancel to review the erase option.')){
  keep=true;
  warning='Move the previous '+name+' bank and erase every other instrument’s saves?';
 }
 if(!confirm(warning+' Uploaded samples, tape audio and wavetables will also be erased. Patch backups exclude audio. Export audio separately first. This cannot be undone.'))throw Error('Storage setup cancelled. No bank was erased.');
 const now=appPorts(access);
 if(now.input!==ports.input||now.output!==ports.output)throw Error('Keyboard changed. Storage setup stopped.');
 const owner=Number(Object.keys(OWNERS).find(key=>OWNERS[key]===name));
 await client.call(8,[owner,id.unit,Number(keep),0x53574150]);
 const after=await client.identity();
 if(!after.mounted||after.unit!==id.unit||after.name!==name)throw Error('Storage setup did not verify.');
 log(name+' storage ready. Restart the keyboard to reload saved settings.');
}
