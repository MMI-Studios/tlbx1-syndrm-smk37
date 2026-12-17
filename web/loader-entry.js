// SPDX-License-Identifier: GPL-3.0-only
// Explicit user action only. Never broadcast a mode switch or program flash.
export async function enterSelectedLoader(access,outputId,Updater,log,{confirmed=false}={}){
 if(!confirmed)throw Error('Confirm that your sound is saved before starting the device updater.');
 if(!access.sysexEnabled)throw Error('SysEx permission is required.');
 const port=access.outputs.get(outputId);
 if(!port||port.state==='disconnected')throw Error('Selected MIDI output is no longer connected. Refresh MIDI ports.');
 if(!/^(?:\d+- )?(TLBX-1 (?:Animate|Void-Seed|FMMI|MonoMI|SynDRM) SMK37(?: In)?|Melodee(?: In)?|SMK-37(?: Pro| Elite)?(?: Midi)?)$/i.test(port.name||''))
  throw Error('Select the TLBX-1 … SMK37 (or older Melodee) or SMK-37 output belonging to your custom SMK.');
 assertNoLoader(access);
 await port.open();
 try{
  assertNoLoader(access);
  if(access.outputs.get(outputId)!==port||port.state==='disconnected')throw Error('Selected MIDI output changed. Refresh MIDI ports.');
  port.send([0xf0,0x22,0x24,0x35,0x7f,0xf7]);
 }
 finally{try{await port.close();}catch(e){log('Port disconnected during updater entry: '+e.message);}}
 log(`Requested the built-in updater on ${port.name}. Sound stops; no firmware data has been sent.`);
 const up=new Updater(access,log);
 const dev=await up.waitForAny(id=>id.model==='ota-SMK-37'&&Number.isInteger(id.version)&&id.version>=922,30000);
 if(!dev)throw Error('The device updater did not reply. No programming started. Do not repeat installation blindly; save this log.');
 log(`Verified ${dev.id.text}. Ready for Install / resume; no programming started.`);
 return dev;
}

// Default update route (owner decision 2026-12-07): enter the RAM updater first, because the
// running firmware's identity reply is not collected by some Windows hosts after a cold power-on.
const APP_OUTPUT=/^(?:\d+- )?(TLBX-1 (?:Animate|Void-Seed|FMMI|MonoMI|SynDRM) SMK37(?: In)?|Melodee(?: In)?|SMK-37(?: Pro| Elite)?(?: Midi)?)$/i;
const LOADER_PORT=/^(?:\d+- )?(TLBX-1 (?:Animate|Void-Seed|FMMI|MonoMI|SynDRM) SMK37 Update|Melodee Update)$/i;
const isLoader=id=>id.model==='ota-SMK-37'&&Number.isInteger(id.version)&&id.version>=922;
function visibleLoader(access){
 const ports=kind=>[...(access[kind]?.values()||[])].filter(p=>p.state!=='disconnected'&&LOADER_PORT.test(p.name||''));
 const outputs=ports('outputs'),inputs=ports('inputs');
 if(outputs.length>1||inputs.length>1)
  throw Error('Several device updaters are visible: '+[...outputs,...inputs].map(p=>p.name).join(', ')+'. Connect only the intended keyboard.');
 return outputs[0]||inputs[0];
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
