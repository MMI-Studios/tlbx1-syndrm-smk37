// SPDX-License-Identifier: GPL-3.0-only
import {parsePackage,installSmk} from '../vendor/melodee/web/installer/smk37-update.js?v=shared1';
import {Updater} from '../vendor/melodee/web/installer/fm1ota.js?v=shared1';
import {discoverSmk} from './discovery.js?v=names2';
import {startDeviceUpdater,smkOutputs,sameLoader} from './loader-entry.js?v=shared1';
import {finishBank,backupSaved,restoreSaved,backupName} from './saved-data.js?v=shared1';
import {backupOwner} from './storage-protocol.mjs?v=shared1';
let restoreData=null, sameInstrument=false;
const $=id=>document.getElementById(id);let release,pkg,access,checked=false,busy=false;
const log=s=>{$('status').textContent+=`\n${s}`;};
function controls(){ $('finish-bank').disabled=busy||!release;$('migrate-bank').disabled=busy||!release; $('file').disabled=busy||!release;$('check').disabled=busy||!pkg;$('confirm').disabled=busy;$('install').disabled=busy||!pkg||!checked||!$('confirm').checked;$('ports').disabled=busy||!release;$('output').disabled=busy||!access;$('loader').disabled=busy||!pkg||!release||!$('confirm').checked;$('backup-saved').disabled=busy||!release;$('restore-file').disabled=busy||!release;$('restore-confirm').disabled=busy||!restoreData;$('restore-saved').disabled=busy||!restoreData||!$('restore-confirm').checked; }
async function discover(){access ||= await navigator.requestMIDIAccess({sysex:true});return discoverSmk(access,Updater,log);}
async function run(fn){if(busy)return;busy=true;controls();try{await fn();}catch(e){checked=false;log(e.message);}finally{busy=false;controls();}}
$('file').onchange=()=>run(async()=>{pkg=null;checked=false;const file=$('file').files[0];if(!file)return;pkg=await parsePackage(new Uint8Array(await file.arrayBuffer()),release.sha256);if(pkg.product!==release.product||pkg.version!==release.version||pkg.format!==2){pkg=null;throw Error('Wrong release identity');}log('Build package checksum verified; no device writes.');});
$('check').onclick=()=>run(async()=>{
 if(checked)log('Connect and check cleared the previous verification. Install is disabled. Choose Start device updater again to enable it.');
 checked=false;
 let dev;
 try{dev=await discover();log(`Found ${dev.id.text}. No programming started.`);}
 finally{await dev?.link.close();}
});
$('confirm').onchange=controls;
$('backup-saved').onclick=()=>run(async()=>{access ||= await navigator.requestMIDIAccess({sysex:true});
 const b=await backupSaved(access,$('output').value,log),name=backupName(b);
 const url=URL.createObjectURL(new Blob([b.data],{type:'application/octet-stream'})),a=document.createElement('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),60000);
 log(`Saved data read and verified against the keyboard (${b.owner?.name||'unrecognised'}; ${b.data.length.toLocaleString()} bytes). Keep ${name}. Nothing was written.`);});
$('restore-file').onchange=()=>run(async()=>{restoreData=null;$('restore-confirm').checked=false;const f=$('restore-file').files[0];if(!f)return;
 const data=new Uint8Array(await f.arrayBuffer()),owner=backupOwner(data);
 if(!owner)throw Error('That file is not a TLBX-1 saved-data backup.');
 if(owner.name!=='SynDRM')throw Error(`That is a ${owner.name||'unrecognised'} backup; this page restores SynDRM backups only.`);
 restoreData=data;log(`Chosen SynDRM backup ${f.name}. Tick the box to confirm, then Restore to keyboard.`);});
$('restore-confirm').onchange=controls;
$('restore-saved').onclick=()=>run(async()=>{if(!restoreData||!$('restore-confirm').checked)return;access ||= await navigator.requestMIDIAccess({sysex:true});
 await restoreSaved(access,$('output').value,restoreData,log);$('restore-confirm').checked=false;
 log('Restore finished: every sector was written and read back, and SynDRM patch storage is mounted. Open PATCH → Pad 4 → a User bank to load your patches.');});
async function setup(keep){
 access ||= await navigator.requestMIDIAccess({sysex:true});
 await finishBank(access,'SynDRM',log,message=>window.confirm(message),keep);
}
$('finish-bank').onclick=()=>run(()=>setup(false));
$('migrate-bank').onclick=()=>run(()=>setup(true));
$('output').onchange=()=>{checked=false;controls();};
$('ports').onclick=()=>run(async()=>{
 access ||= await navigator.requestMIDIAccess({sysex:true});
 $('output').replaceChildren(new Option('Automatic',''));
 for(const p of smkOutputs(access))$('output').add(new Option(p.name,p.id));
 checked=false;log('Select the output belonging to your SMK, or leave Automatic. Refreshing ports sent no MIDI commands.');
});
$('loader').onclick=()=>run(async()=>{checked=false;let dev;try{
 access ||= await navigator.requestMIDIAccess({sysex:true});
 sameInstrument= [...access.outputs.values()].some(port=>
  port.state==='connected'&&(!$('output').value||port.id===$('output').value)&&
  port.name?.includes('TLBX-1 SynDRM SMK37')&&!port.name.includes('Update'));
 dev=await startDeviceUpdater(access,Updater,log,{confirmed:$('confirm').checked,outputId:$('output').value});checked=dev;
}finally{await dev?.link.close();}});
$('install').onclick=()=>{if($('install').disabled)return;run(async()=>{const dev=await discover();
 if(!sameLoader(checked,dev)){await dev.link.close();throw Error('The connected device changed. Start and verify its updater again.');}
 checked=false;await installSmk(access,pkg,log,{device:dev});log('Installation verified. Finish storage setup after the keyboard restarts.');await setup(sameInstrument);});};
window.addEventListener('beforeunload',e=>{if(busy){e.preventDefault();e.returnValue='';}});
try{const r=await fetch('update-release.json',{cache:'no-store'});if(!r.ok)throw Error('Release metadata missing');release=await r.json();if(release.product!=='SMK-37_986'||!/^SynDRM \d+\.\d+\.\d+$/.test(release.version)||release.version.length>=32||release.bytes!==627712||!/^[a-f0-9]{64}$/.test(release.sha256))throw Error('Unexpected release metadata');if(!navigator.requestMIDIAccess)throw Error('Use Chrome or Edge on localhost.');$('status').textContent=`${release.version} · Expected syndrm-update.bin · SHA256 ${release.sha256}`;}catch(e){release=null;log(e.message);}controls();
