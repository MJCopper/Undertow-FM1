// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import {captureBackup,readBackup,restoreBackup,BACKUP_IDS,bkU32,bkCrc,bkPack} from './fm1backup.js';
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
const manifest=ids=>[1,0,ids.length,...ids.flatMap(id=>[id,...bkU32(id<2||id===44?1:0),...bkU32(id<2||id===44?bkCrc(Uint8Array.of(id)):0)])];
const request=async ([cmd,args])=>{
 calls.push([cmd,args]);
 if(cmd===65)return manifest(BACKUP_IDS);
 if(cmd===66)return [args[0],0,...bkU32(0),1,0,...bkPack(Uint8Array.of(args[0]))];
 if(cmd===67)return [args[0],args[1],0];
 throw Error(`Unexpected command ${cmd}`);
};
const archive=await captureBackup(request,'TEST');
assert.equal(archive.format,'undertow-backup');
assert.equal(readBackup({...archive,format:'felucca-backup'}).objects.length,archive.objects.length);
assert.equal(archive.objects.length,BACKUP_IDS.length);assert.equal(archive.objects.find(o=>o.id===44).size,1);
assert(!('sharedStorage' in archive));readBackup(archive);
await restoreBackup(request,archive);
assert(calls.some(([cmd,a])=>cmd===67&&a[0]===0&&a[1]===44));
assert(calls.every(([cmd])=>[65,66,67].includes(cmd)));
const legacyExtension={...archive,sharedStorage:{format:'undertow-shared-storage',files:[{id:0,data:[1,2,3]}]}};
assert(!('sharedStorage' in readBackup(legacyExtension)));
calls.length=0;await restoreBackup(request,legacyExtension);assert(calls.every(([cmd])=>cmd!==89));
const corrupt=structuredClone(archive);corrupt.objects[0].crc=(corrupt.objects[0].crc^1)>>>0;
calls.length=0;await assert.rejects(()=>restoreBackup(request,corrupt),/checksum/);assert.equal(calls.length,0);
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
let writes=0;await assert.rejects(()=>restoreBackup(async ([cmd,args])=>{if(cmd===65)return manifest(BACKUP_IDS.slice(0,29));writes++;throw Error('write');},archive),/20 project slots/);assert.equal(writes,0);
assert(calls.every(([cmd,a])=>cmd!==67||a[1]<45));
console.log('Backup: project-owned pattern records, all 20 slots, obsolete extensions ignored, reserved command unused, checksums and layout compatibility passed');
