// SPDX-License-Identifier: GPL-3.0-only
import {APP_OUTPUT,LOADER_PORT} from '../vendor/melodee/web/installer/fm1ota.js?v=names5';

// Explicit user action only. Never broadcast a mode switch or program flash.
export async function enterSelectedLoader(access,outputId,Updater,log,{confirmed=false}={}){
 if(!confirmed)throw Error('Confirm that your sound is saved before starting the device updater.');
 if(!access.sysexEnabled)throw Error('SysEx permission is required.');
 const port=access.outputs.get(outputId);
 if(!port||port.state==='disconnected')throw Error('Selected MIDI output is no longer connected. Refresh MIDI ports.');
 if(!APP_OUTPUT.test(port.name||''))
  throw Error('Select the TLBX-1 … SMK37 (or older Melodee) or SMK-37 output belonging to your custom SMK.');
 assertNoLoader(access);
 const peers=smkOutputs(access).filter(p=>p!==port);
 const family=name=>name.replace(/^\d+- /,'').replace(/ (In|Update)$/i,'').toLowerCase();
 const selected=family(port.name);
 const loaders=new Map();
 let ambiguous=false,selectedGone=false;
 // Web MIDI assigns new IDs in updater mode. Track the entire transition,
 // including competing ports that disappear before discovery finishes.
 function observe({port:p}){
  if(p===port&&p.state==='disconnected')selectedGone=true;
  if(LOADER_PORT.test(p.name||'')){
   if(p.state!=='connected'||(loaders.has(p.type)&&loaders.get(p.type)!==p))ambiguous=true;
   loaders.set(p.type,p);
  }else if(p.type==='output'&&APP_OUTPUT.test(p.name||'')&&
    (p===port?p.state==='connected'&&selectedGone:!peers.includes(p)||p.state!=='connected'))ambiguous=true;
 }
 await port.open();
 access.addEventListener('statechange',observe);
 try{
  try{
   assertNoLoader(access);
   if(access.outputs.get(outputId)!==port||port.state!=='connected')throw Error('Selected MIDI output changed. Refresh MIDI ports.');
   port.send([0xf0,0x22,0x24,0x35,0x7f,0xf7]);
  }finally{try{await port.close();}catch(e){log('Port disconnected during updater entry: '+e.message);}}
  log(`Requested the built-in updater on ${port.name}. Sound stops; no firmware data has been sent.`);
  const dev=await new Updater(access,log).waitForAny(isLoader,30000);
  if(!dev)throw Error('The device updater did not reply. No programming started. Do not repeat installation blindly; save this log.');
  try{
   for(let i=0;i<20&&port.state==='connected'&&!ambiguous;i++)await new Promise(resolve=>setTimeout(resolve,50));
   visibleLoader(access);
   const remaining=smkOutputs(access);
   const matches=['input','output'].every(kind=>{
    const p=dev.link[kind];
    return p?.state==='connected'&&access[kind+'s'].get(p.id)===p&&LOADER_PORT.test(p.name||'')&&
     (!loaders.has(kind)||loaders.get(kind)===p)&&
     (selected.startsWith('smk-37')||family(p.name)===selected);
   });
   if(ambiguous||port.state!=='disconnected'||remaining.length!==peers.length||
      peers.some(p=>p.state!=='connected'||!remaining.includes(p))||!matches||
      family(dev.link.input.name)!==family(dev.link.output.name))
    throw Error('Could not match the updater to '+port.name+'. Connect only the intended keyboard and retry. No programming started.');
  }catch(error){await dev.link.close();throw error;}
  log(`Verified ${dev.id.text} on ${dev.link.output.name}. Ready for Install / resume; no programming started.`);
  return dev;
 }finally{access.removeEventListener('statechange',observe);}
}

// Default update route (owner decision 2026-12-07): enter the RAM updater first, because the
// running firmware's identity reply is not collected by some Windows hosts after a cold power-on.
const isLoader=id=>id.model==='ota-SMK-37'&&Number.isInteger(id.version)&&id.version>=922;
function visibleLoader(access){
 const ports=kind=>[...(access[kind]?.values()||[])].filter(p=>p.state!=='disconnected'&&LOADER_PORT.test(p.name||''));
 const outputs=ports('outputs'),inputs=ports('inputs');
 if(outputs.length>1||inputs.length>1)
  throw Error('Several device updaters are visible: '+[...outputs,...inputs].map(p=>p.name).join(', ')+'. Connect only the intended keyboard.');
 const port=outputs[0]||inputs[0];
 return port&&{name:port.name,input:inputs[0],output:outputs[0]};
}
function assertNoLoader(access){
 const loader=visibleLoader(access);
 if(loader)throw Error('Already in update mode: '+loader.name+'. Disconnect the other keyboard or use Automatic to resume that updater.');
}
// The application re-enumerates on entry. Pin the verified loader ports from then on.
export function sameLoader(previous,current){
 return isLoader(current.id)&&previous.id.text===current.id.text&&previous.name===current.name&&
  ['input','output'].every(k=>{
   const before=previous.link?.[k],now=current.link?.[k];
   return before?.state==='connected'&&now?.state==='connected'&&!!before.id&&before.id===now.id;
  });
}
export function smkOutputs(access){return [...access.outputs.values()].filter(p=>p.state!=='disconnected'&&APP_OUTPUT.test(p.name||''));}
export async function startDeviceUpdater(access,Updater,log,{confirmed=false,outputId=''}={}){
 if(!confirmed)throw Error('Confirm that your sound is saved before starting the device updater.');
 if(!access.sysexEnabled)throw Error('SysEx permission is required.');
 const loader=visibleLoader(access);
 if(loader){
  if(outputId||smkOutputs(access).length)throw Error('Already in update mode: '+loader.name+'. Connect only the intended keyboard and refresh MIDI ports.');
  log('The device updater is already running; checking it. No firmware data has been sent.');
  const dev=await new Updater(access,log).waitForAny(isLoader,10000);
  if(!dev)throw Error('The device updater port is visible but did not reply. No programming started. Save this log.');
  try{
   const current=visibleLoader(access);
   const matches=['input','output'].every(kind=>{
    const port=dev.link[kind];
    return port?.state==='connected'&&current?.[kind]===port&&(!loader[kind]||loader[kind]===port);
   });
   if(!matches||smkOutputs(access).length)
    throw Error('The updater connection changed. Connect only the intended keyboard and retry. No programming started.');
  }catch(error){
   await dev.link.close();
   throw error;
  }
  log(`Verified ${dev.id.text}. Ready for Install / resume; no programming started.`);
  return dev;
 }
 let id=outputId;
 if(!id){
  const found=smkOutputs(access);
  if(!found.length)throw Error('No TLBX-1 … SMK37 (or older Melodee / SMK-37) MIDI output is visible. Check USB and power, close other MIDI apps, then try again. No MIDI commands were sent.');
  if(found.length>1)throw Error(`Several SMK outputs are visible (${found.map(p=>p.name).join(', ')}). Choose yours under "Choose the output manually", then start again. No MIDI commands were sent.`);
  id=found[0].id;
 }
 return enterSelectedLoader(access,id,Updater,log,{confirmed});
}
