// SPDX-License-Identifier: GPL-3.0-only
// The updater's saved-data client against the real firmware storage code
// (build/test/storage-device-sim, built by `python3 tools/build.py test`).
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import fs from 'node:fs';
import {StorageClient,backupOwner,restoreStream,BACKUP_BYTES} from '../web/storage-protocol.mjs';
import {backupName} from '../web/saved-data.js';

const sim=new URL('../build/test/'+(process.platform==='win32'?'storage-device-sim.exe':'storage-device-sim'),import.meta.url);
assert.ok(fs.existsSync(sim),'run python3 tools/build.py test first');
function device(unit,start){
 const child=spawn(sim.pathname.replace(/^\/([A-Za-z]:)/,'$1'),[String(unit),start]),lines=createInterface({input:child.stdout}),queue=[];
 lines.on('line',l=>queue.shift()?.(l));
 const send=text=>new Promise(r=>{queue.push(r);child.stdin.write(text+'\n');});
 const hex=b=>Array.from(b,x=>x.toString(16).padStart(2,'0')).join('');
 return {
  exchange:async payload=>{const l=await send(hex(payload));if(l==='NONE')throw Error('Device did not answer');return new Uint8Array(l.match(/../g).map(h=>parseInt(h,16)));},
  load:async slot=>send('LOAD '+slot),
  close:()=>new Promise(r=>{child.on('exit',code=>r(code));child.stdin.end();}),
 };
}

// Back up a keyboard with patches; the file names its firmware.
const a=device(77,'patches');
const backup=await new StorageClient(a.exchange).readBackup();
assert.equal(backup.data.length,BACKUP_BYTES);assert.equal(backup.owner.name,'SynDRM');
assert.match(backupName(backup,new Date(2026,11,16,0,30)),/^SynDRM-saved-2026-12-16-0030\.bin$/);
const expected=[];for(let slot=0;slot<64;slot+=3)expected.push([slot,await a.load(slot)]);
assert.equal(await a.close(),0);

// Restore it onto a different, empty keyboard: every patch comes back.
const b=device(99,'empty');
assert.equal(await b.load(3),'EMPTY');
const client=new StorageClient(b.exchange);let last=0;
const status=await client.restore(backup.data,f=>{assert.ok(f>=last);last=f;});
assert.equal(last,1);assert.equal(status.mounted,1);assert.equal(status.unit,99);
for(const [slot,bytes] of expected)assert.equal(await b.load(slot),bytes,`slot ${slot}`);
assert.equal(await b.load(1),'EMPTY');

// The restore stream puts the marker sector first.
const stream=restoreStream(backup.data);
assert.deepEqual(stream.subarray(0,4096),backup.data.subarray(BACKUP_BYTES-4096));

// Another firmware's backup is refused by the page before anything is sent...
const mono=backup.data.slice();mono[BACKUP_BYTES-4096+1]=0x4d;mono[BACKUP_BYTES-4096+0]=0x4d; // owner MMO1
assert.equal(backupOwner(mono).name,'MonoMI');
await assert.rejects(client.restore(mono),/MonoMI backup/);
// ...and a damaged SynDRM backup is refused by the keyboard before it writes.
const bad=backup.data.slice();bad[BACKUP_BYTES-4096+20]^=1; // marker header CRC no longer matches
await assert.rejects(client.restore(bad),/not for this firmware, or it is damaged/);
for(const [slot,bytes] of expected)assert.equal(await b.load(slot),bytes,`slot ${slot} after refused restores`);
assert.equal(await b.close(),0);
console.log('PASS saved data: backup names its firmware, marker-first restore onto another keyboard, foreign and damaged backups refused with nothing written');
