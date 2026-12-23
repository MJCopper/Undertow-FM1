// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import {captureBackup,readBackup,restoreBackup,BACKUP_IDS,bkU32,bkR32,bkCrc,bkPack} from './fm1backup.js';
import {pack7,unpack7,crc32} from './fm1binary.js';
const crcReference=input=>{let c=0xffffffff;for(const b of input){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (~c)>>>0;};
const packReference=a=>{const out=[];for(let p=0;p<a.length;p+=7){const part=a.slice(p,p+7);out.push(part.reduce((m,b,i)=>m|(b>>7)<<i,0),...Array.from(part,b=>b&127));}return out;};
assert.equal(crc32(new TextEncoder().encode('123456789')),0xcbf43926);
assert.equal(crc32([]),0);
for(const n of [...Array.from({length:81},(_,i)=>i),255,256,257,1024,16128]){
 const data=Uint8Array.from({length:n+2},(_,i)=>(i*157+(i>>2)*53+129)&255).subarray(1,n+1);
 assert.equal(crc32(data),crcReference(data));
 assert.equal(crc32(data.values()),crcReference(data));
 assert.deepEqual(pack7(data),packReference(data));
 assert.deepEqual(pack7(Array.from(data)),packReference(Array.from(data)));
 assert.deepEqual(unpack7(pack7(data)),data);
}
const bytes=Uint8Array.from({length:1024},(_,i)=>i&255);
assert.deepEqual(unpack7(pack7(bytes)),bytes);
for(let n=1;n<=7;n++){
 const data=Uint8Array.from({length:n},(_,i)=>i%2?i:128+i),packed=pack7(data);
 assert.deepEqual(unpack7(Uint8Array.from([0,...packed,0]).subarray(1,-1)),data);
 assert.throws(()=>unpack7([1<<n,...packed.slice(1)]),/Invalid packed data/);
}
assert.throws(()=>unpack7([0]),/Invalid packed data/);
assert.throws(()=>unpack7([0,1,2,3,4,5,6,7,0]),/Invalid packed data/);
const calls=[];
const rootChecksum=root=>{
 let hash=0x811c9dc5;for(const b of root.subarray(0,3068))hash=Math.imul(hash^b,16777619);
 new DataView(root.buffer,root.byteOffset,root.byteLength).setUint32(3068,hash>>>0,true);
};
const objectBytes=id=>{
 if(id===0||id===44){
  const root=new Uint8Array(3072),v=new DataView(root.buffer);
  v.setUint32(0,0x534b4635,true);v.setUint32(4,3072,true);root[8]=1;
  root.set([0x53,0x50,0x4c,0x33],2984);rootChecksum(root);return root;
 }
 if(id===1){
  const settings=new Uint8Array(656),v=new DataView(settings.buffer);
  v.setUint32(0,0x534b5331,true);v.setUint32(4,128,true);v.setUint32(20,0x50414e35,true);
  settings.set(Array.from({length:14},(_,i)=>i),24);settings.set([0,1,2,3,4,5,6],38);settings.fill(1,45,52);
  return settings;
 }
 return id>=45&&id<=106?Uint8Array.of(2):new Uint8Array();
};
const manifest=ids=>[ids.length===BACKUP_IDS.length?5:ids.length===103?4:1,0,ids.length,...ids.flatMap(id=>[id,...bkU32(objectBytes(id).length),...bkU32(bkCrc(objectBytes(id)))])];
const request=async ([cmd,args])=>{
 calls.push([cmd,args]);
 if(cmd===65)return manifest(BACKUP_IDS);
 if(cmd===66){const data=objectBytes(args[0]),off=bkR32(args,1),n=args[6]|args[7]<<7;return [args[0],0,...bkU32(off),n&127,n>>7,...bkPack(data.subarray(off,off+n))];}
 if(cmd===67)return [args[0],args[1],0];
 throw Error(`Unexpected command ${cmd}`);
};
const archive=await captureBackup(request,'TEST');
assert.equal(archive.format,'undertow-backup');
assert.equal(readBackup({...archive,format:'felucca-backup'}).objects.length,archive.objects.length);
assert.equal(archive.objects.length,BACKUP_IDS.length);assert.equal(archive.objects.find(o=>o.id===44).size,3072);
assert(!('sharedStorage' in archive));readBackup(archive);
await restoreBackup(request,archive);
assert(calls.some(([cmd,a])=>cmd===67&&a[0]===0&&a[1]===44));
assert(calls.every(([cmd])=>[65,66,67].includes(cmd)));
const previousArchive={...archive,layout:'uts6',objects:archive.objects.slice(0,103)};
calls.length=0;await restoreBackup(request,previousArchive);
for(const id of [103,104,105,106]){
 const begin=calls.find(([cmd,a])=>cmd===67&&a[0]===0&&a[1]===id);
 assert(begin);assert.equal(bkR32(begin[1],2),1);
}
const legacyExtension={...archive,sharedStorage:{format:'undertow-shared-storage',files:[{id:0,data:[1,2,3]}]}};
assert(!('sharedStorage' in readBackup(legacyExtension)));
calls.length=0;await restoreBackup(request,legacyExtension);assert(calls.every(([cmd])=>cmd!==89));
const corrupt=structuredClone(archive);corrupt.objects[0].crc=(corrupt.objects[0].crc^1)>>>0;
calls.length=0;await assert.rejects(()=>restoreBackup(request,corrupt),/checksum/);assert.equal(calls.length,0);
const replaceObject=(file,id,data)=>{
 const o=file.objects.find(o=>o.id===id);o.size=data.length;o.crc=bkCrc(data);o.data=btoa(String.fromCharCode(...data));
};
const compact=Uint8Array.of(2,1,0,7,0,0,0,0,0,255,255,255,255,255,255,247);
const dense=Uint8Array.from({length:888},(_,i)=>i&1);
const mixed=Uint8Array.of(...compact,2,2,120,3,0,0,0,0,...dense);
const validPatterns=structuredClone(archive);replaceObject(validPatterns,45,mixed);
assert.doesNotThrow(()=>readBackup(validPatterns));
for(const invalid of [
 Uint8Array.of(), Uint8Array.of(1), Uint8Array.of(2,1), Uint8Array.of(2,0,0,7,0,0,0,0,0,255,255,255,255,255,255,247),
 Uint8Array.of(2,1,0,2,0,0,0,0,0,0,42),
 Uint8Array.of(2,1,0,120,3,0,0,0,0,...new Uint8Array(888)),
 Uint8Array.of(...compact,2,0,7,0,0,0,0,0,255,255,255,255,255,255,247)
]){
 const malformed=structuredClone(archive);replaceObject(malformed,106,invalid);calls.length=0;
 await assert.rejects(()=>restoreBackup(request,malformed),/pattern archive/);assert.equal(calls.length,0);
}
const duplicate=structuredClone(archive);replaceObject(duplicate,45,compact);replaceObject(duplicate,106,compact);
calls.length=0;await assert.rejects(()=>restoreBackup(request,duplicate),/pattern archive/);assert.equal(calls.length,0);
const badMap=structuredClone(archive),badRoot=objectBytes(0);badRoot[2984]=0;rootChecksum(badRoot);replaceObject(badMap,0,badRoot);
calls.length=0;await assert.rejects(()=>restoreBackup(request,badMap),/pattern map/);assert.equal(calls.length,0);
const missing=structuredClone(archive),missingRoot=objectBytes(44);missingRoot[2988]=1;rootChecksum(missingRoot);replaceObject(missing,44,missingRoot);
calls.length=0;await assert.rejects(()=>restoreBackup(request,missing),/Missing pattern/);assert.equal(calls.length,0);
replaceObject(missing,45,compact);assert.doesNotThrow(()=>readBackup(missing));
const highKeys=structuredClone(archive),highRoot=objectBytes(44),highRecord=compact.slice();
highRoot[2976]|=1;highRoot[2988]=1;highRoot[2983]|=128;highRoot[3051]=255;rootChecksum(highRoot);
replaceObject(highKeys,44,highRoot);highRecord[2]=1;replaceObject(highKeys,45,highRecord);
calls.length=0;await assert.rejects(()=>restoreBackup(request,highKeys),/Missing pattern/);assert.equal(calls.length,0);
const lastRecord=compact.slice();lastRecord[1]=255;lastRecord[2]=1;replaceObject(highKeys,106,lastRecord);
assert.doesNotThrow(()=>readBackup(highKeys));
const badProject=structuredClone(archive),badProjectBytes=objectBytes(44);badProjectBytes[10]=1;replaceObject(badProject,44,badProjectBytes);
calls.length=0;await assert.rejects(()=>restoreBackup(request,badProject),/Invalid project/);assert.equal(calls.length,0);
for (const [id,size,magic,field4,field6] of [[6,3080,0x31425055,192,16],[7,3080,0x31425055,192,16],[9,3728,0x36465055,1,32]]) {
 const file=structuredClone(archive),bytes=new Uint8Array(size),view=new DataView(bytes.buffer);
 view.setUint32(0,magic,true);view.setUint16(4,field4,true);view.setUint16(6,field6,true);
 replaceObject(file,id,bytes);assert.doesNotThrow(()=>readBackup(file));
 view.setUint16(6,field6+1,true);replaceObject(file,id,bytes);calls.length=0;
 await assert.rejects(()=>restoreBackup(request,file),/sound archive/);assert.equal(calls.length,0);
}
for (const offset of [0,4,20,24,38,45,536]) {
 const file=structuredClone(archive),bytes=objectBytes(1);bytes[offset]=offset===24?bytes[25]:offset===38?bytes[39]:offset===45?2:255;
 replaceObject(file,1,bytes);calls.length=0;
 await assert.rejects(()=>restoreBackup(request,file),/Invalid settings/);assert.equal(calls.length,0);
}
const sample=structuredClone(archive),o=sample.objects.find(o=>o.id===32);o.size=1;o.data='AA==';o.crc=crc32(Uint8Array.of(0));
assert.throws(()=>readBackup(sample),/storage layout/);
const sampleBytes=new Uint8Array(16128),v=new DataView(sampleBytes.buffer);
v.setUint32(0,0x504d5346,true);v.setUint16(4,1,true);sampleBytes[6]=1;
v.setUint32(16,1,true);v.setUint32(20,crc32(sampleBytes.subarray(512,513)),true);
v.setUint32(36,2,true);v.setUint32(44,1,true);v.setUint32(48,32768,true);sampleBytes[58]=127;
o.size=sampleBytes.length;o.data=btoa(String.fromCharCode(...sampleBytes));o.crc=crc32(sampleBytes);
calls.length=0;
await assert.rejects(()=>restoreBackup(async ([cmd,args])=>{calls.push([cmd,args]);if(cmd===65)return manifest(BACKUP_IDS);if(cmd===15)return [0,0];throw Error('write');},sample),/cannot restore user samples/);
assert(calls.every(([cmd])=>cmd!==67));
const legacy={...archive,objects:archive.objects.slice(0,29)};
calls.length=0;await assert.rejects(()=>restoreBackup(request,legacy),/previous storage layout/);
assert(calls.every(([cmd])=>cmd!==67));
assert.throws(()=>readBackup({...archive,objects:archive.objects.slice(0,93)}),/previous storage layout/);
assert.throws(()=>readBackup({...archive,objects:[...archive.objects,...archive.objects.slice(-4)]}),/complete Undertow backup/);
assert.throws(()=>readBackup({...archive,layout:'uts6'}),/previous storage layout/);
assert.throws(()=>readBackup({...archive,layout:undefined}),/previous storage layout/);
assert.throws(()=>readBackup({...archive,layout:'uts4'}),/previous storage layout/);
assert.throws(()=>readBackup({...archive,layout:'uts5'}),/previous storage layout/);
await assert.rejects(()=>captureBackup(async()=>[1,...manifest(BACKUP_IDS).slice(1)],'test'),/previous storage layout/);
await assert.rejects(()=>captureBackup(async()=>[2,...manifest(BACKUP_IDS).slice(1)],'test'),/previous storage layout/);
await assert.rejects(()=>captureBackup(async()=>manifest([...BACKUP_IDS,107,108,109,110]),'test'),/previous storage layout/);
let writes=0;await assert.rejects(()=>restoreBackup(async ([cmd,args])=>{if(cmd===65)return manifest(BACKUP_IDS.slice(0,29));writes++;throw Error('write');},archive),/20 project slots/);assert.equal(writes,0);
assert(calls.every(([cmd,a])=>cmd!==67||a[1]<45));
console.log('Backup: project-owned pattern records, all 20 slots, obsolete extensions ignored, reserved command unused, checksums and layout compatibility passed');
