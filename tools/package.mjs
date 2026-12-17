// SPDX-License-Identifier: GPL-3.0-only
// Offline only: no MIDI enumeration and no device writes.
import fs from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash} from 'node:crypto';
import assert from 'node:assert/strict';
import {buildSynDRMPackage,STOCK_FILE,STOCK_HELP} from './smk-package.mjs';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..'),out=path.join(root,'build/smk');
const args=process.argv.slice(2);if(args.length&&!(args.length===2&&args[0]==='--stock'))throw Error('Usage: node tools/package.mjs [--stock official-V016.fwsc]');
const stockPath=args.length?path.resolve(args[1]):path.join(root,STOCK_FILE);
const hash=b=>createHash('sha256').update(b).digest('hex');
const manifest=JSON.parse(await fs.readFile(path.join(out,'manifest.json'),'utf8'));
const loader=JSON.parse(await fs.readFile(path.join(out,'smk37-loader-manifest.json'),'utf8'));
const app=new Uint8Array(await fs.readFile(path.join(out,'syndrm-candidate.bin')));
assert.equal(hash(app),manifest.sha256);assert.equal(app.length,manifest.bytes);
assert.equal(manifest.product,'SMK-37_986');assert.equal(manifest.hardware_tested,false);
assert.ok(parseInt(manifest.bss_end,16)<=0x1c20000);assert.ok(manifest.resource_bytes>=64*1024);
const loaderBytes=await fs.readFile(path.join(out,'smk37-loader.bin'));
assert.equal(hash(loaderBytes),loader.sha256);assert.notEqual(Buffer.from(app).indexOf(loaderBytes),-1);
let stock;try{stock=new Uint8Array(await fs.readFile(stockPath));}catch{throw Error(STOCK_HELP);}
const built=await buildSynDRMPackage(stock,app,manifest);
const report={product:manifest.product,version:manifest.version,hardware_tested:false,application_sha256:manifest.sha256,loader_sha256:loader.sha256};
for(const [key,file] of [['factory','SynDRM-SMK-37-Pro_986.fwsc'],['custom','SynDRM-SMK-37_986.fwsc'],['packet','syndrm-update.bin']]){
 const bytes=built[key];await fs.writeFile(path.join(out,file),bytes);report[key]={file,bytes:bytes.length,sha256:hash(bytes)};
}
await fs.writeFile(path.join(out,'package-report.json'),JSON.stringify(report,null,2)+'\n');
await fs.writeFile(path.join(root,'web/update-release.json'),JSON.stringify({...report.packet,product:manifest.product,version:manifest.version},null,2)+'\n');
console.log(JSON.stringify(report,null,2));
