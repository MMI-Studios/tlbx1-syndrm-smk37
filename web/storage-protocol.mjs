export const BACKUP_BYTES=36864;
/* Every TLBX-1 firmware answers the same storage protocol under its own ID byte, and
 * its backup ends with a 4 KiB marker sector whose first word names the owner. */
export const FAMILIES=[77,65,86,70,84,72]; /* SynDRM and MonoMI, Animate, Void-Seed, FMMI */
export const OWNERS={0x314f4453:'SynDRM',0x314f4d4d:'MonoMI',0x314f4641:'Animate',0x314f5356:'Void-Seed',0x314f4d46:'FMMI',0x314f4454:'Tape-Deck',0x314f5848:'HexR'};
export const BACKUP_SIZES=[36864,69632,135168];
export const SYNDRM_OWNER=0x314f4453,SYNDRM_LAYOUT=0x20261210;
export function backupOwner(data){if(!BACKUP_SIZES.includes(data.length))return null;const m=data.length-4096,word=k=>(data[m+k]|data[m+k+1]<<8|data[m+k+2]<<16|data[m+k+3]<<24)>>>0;return{magic:word(0),layout:word(4),slots:word(12),name:OWNERS[word(0)]||null};}
/* Restore stream: the marker sector first (so the firmware can refuse another
 * firmware's backup before writing), then the patch sectors in backup order. */
export function restoreStream(data){const m=data.length-4096,out=new Uint8Array(data.length);out.set(data.subarray(m),0);out.set(data.subarray(0,m),4096);return out;}
export function crc32(bytes){let c=0xffffffff;for(const b of bytes){c^=b;for(let k=0;k<8;k++)c=(c>>>1)^((0-(c&1))&0xedb88320);}return(~c)>>>0;}
export function put32(n){n>>>=0;return Array.from({length:5},()=>{const x=n&127;n>>>=7;return x;});}
export function get32(p,off){if(off+5>p.length||p[off+4]>15)throw Error('Invalid numeric response');let n=0;for(let k=0;k<5;k++)n|=p[off+k]<<(7*k);return n>>>0;}
export function request(command,id,values=[],data=[],family=77){return new Uint8Array([125,family,70,1,command,id&127,(id>>7)&127,...values.flatMap(put32),...Array.from(data).flatMap(b=>[b&127,b>>7])]);}
export function response(bytes,command,id,family=77){const p=bytes[0]===240?bytes.subarray(1,bytes.length-1):bytes;if(p.length<8||p[0]!==125||p[1]!==family||p[2]!==70||p[3]!==1||p[4]!== (command|64)||p[5]!== (id&127)||p[6]!==((id>>7)&127))throw Error('Unrelated device response');if(p[7])throw Error(['','Unsupported device','Patch operation busy','Invalid or expired backup request','Flash I/O failed','Storage changed since backup','Unknown command','This backup is not for this firmware, or it is damaged'][p[7]]||'Device rejected command');return p.subarray(8);}
export class StorageClient{
 constructor(exchange,family=77){this.exchange=exchange;this.family=family;this.id=0;this.backup=null;this.verified=false;}
 async call(cmd,values=[],data=[]){const id=++this.id%16384;const req=request(cmd,id,values,data,this.family);return response(await this.exchange(req),cmd,id,this.family);}
 async status(){const p=await this.call(1);if(p.length!==35)throw Error('Invalid status response');const v=Array.from({length:7},(_,i)=>get32(p,i*5));return{supported:v[0],mounted:v[1],unit:v[2],nonce:v[3],bytes:v[4],offset:v[5],crc:v[6]};}
 async readBackup(progress=()=>{}){this.backup=null;this.verified=false;const status=await this.status();if(!status.supported||!BACKUP_SIZES.includes(status.bytes))throw Error('Unsupported storage layout');const size=status.bytes,start=await this.call(2);if(start.length!==15||get32(start,5)!==size||get32(start,10)!==0)throw Error('Invalid backup session');const nonce=get32(start,0),data=new Uint8Array(size);
  for(let offset=0;offset<data.length;offset+=128){const count=Math.min(128,data.length-offset);let p;for(let attempt=0;;attempt++){try{p=await this.call(3,[nonce,offset,count]);break;}catch(e){if(attempt>=2)throw e;}}if(p.length!==15+count*2||get32(p,0)!==nonce||get32(p,5)!==offset||get32(p,10)!==count)throw Error('Backup chunk mismatch');for(let i=0;i<count;i++){if(p[16+i*2]>1)throw Error('Invalid byte encoding');data[offset+i]=p[15+i*2]|p[16+i*2]<<7;}progress((offset+count)/data.length);}
  const final=await this.status(),crc=crc32(data);if(final.unit!==status.unit||final.nonce!==nonce||final.offset!==data.length||final.crc!==crc)throw Error('Complete device backup verification failed');this.backup={data,nonce,crc,unit:status.unit,owner:backupOwner(data)};return this.backup;
 }
 verifySavedFile(bytes){this.verified=false;if(!this.backup||bytes.length!==this.backup.data.length)throw Error('Choose the saved backup from this session');for(let i=0;i<bytes.length;i++)if(bytes[i]!==this.backup.data[i])throw Error('Saved backup does not match device data');this.verified=true;}
 async provision(confirmation){if(!this.backup||!this.verified||confirmation!=='ERASE')throw Error('Verified saved backup and explicit ERASE confirmation required');const b=this.backup;this.verified=false;await this.call(4,[b.nonce,b.crc,b.data.length,0x434f4e46]);const status=await this.status();if(!status.mounted||status.unit!==b.unit)throw Error('Storage initialization did not verify');return status;}
 async identity(){
  const p=await this.call(7);
  if(p.length!==15)throw Error('Unexpected storage identity');
  return {name:OWNERS[get32(p,0)],unit:get32(p,5),mounted:get32(p,10)};
 }
 async restore(data,progress=()=>{}){
  const owner=backupOwner(data),status=await this.status();
  const slots={Animate:16,'Void-Seed':8,FMMI:8,MonoMI:8,SynDRM:4,'Tape-Deck':8,HexR:16}[owner?.name];
  if(!slots||owner.layout!==(owner.name==='Animate'?0x20261105:0x20261210)||
     owner.slots!==slots||data.length!==(slots*2+1)*4096||!status.supported||status.bytes!==data.length)
   throw Error(owner?.name?`Incompatible ${owner.name} backup. Nothing was written.`:'Unrecognised backup. Nothing was written.');
  const identity=await this.identity();
  if(identity.name!==owner.name||identity.unit!==status.unit)throw Error('Wrong instrument or keyboard. Nothing was written.');
  const view=new DataView(data.buffer,data.byteOffset,data.byteLength);
  for(let pos=0;pos<data.length;pos+=4096){
   const sector=data.subarray(pos,pos+4096),word=k=>view.getUint32(pos+k,true);
   if(pos<data.length-4096&&sector.every(b=>b===255))continue;
   if(word(28)!==crc32(sector.subarray(0,28))||
      (pos<data.length-4096&&(word(0)!==0x31504641||word(4)!==Math.floor(pos/8192)||
       !word(12)||word(12)>3840||word(16)!==crc32(sector.subarray(256,256+word(12))))))
    throw Error('Backup is not for this firmware, or it is damaged. Nothing was written.');
  }
  const stream=restoreStream(data),start=await this.call(5,[stream.length,crc32(stream),0x52455354]);if(start.length!==10||get32(start,5)!==stream.length)throw Error('Invalid restore session');const nonce=get32(start,0);let mounted=0;
  for(let offset=0;offset<stream.length;offset+=128){const chunk=stream.subarray(offset,offset+128);let p;for(let attempt=0;;attempt++){try{p=await this.call(6,[nonce,offset,chunk.length,crc32(chunk)],chunk);break;}catch(e){if(attempt>=2||/not for this firmware|I\/O/.test(e.message))throw e;}}
   if(p.length!==15||get32(p,0)!==nonce||get32(p,5)!==offset+chunk.length)throw Error('Restore chunk mismatch');mounted=get32(p,10);progress((offset+chunk.length)/stream.length);}
  if(!mounted)throw Error('Restore finished but the patch storage did not mount');return this.status();}
}
