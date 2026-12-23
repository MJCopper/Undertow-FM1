// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {PROJECT_COMMAND,exportProject,readProjectFile,prepareProjectImport,parseProject} from './fm1project.js';
import {crc32,pack7,unpack7} from './fm1binary.js';
const fixture=JSON.parse(readFileSync(process.argv[2]||'/tmp/project-file-fixture.json','utf8'));
const bytes=a=>Uint8Array.from(a),u14=n=>[n&127,n>>7&127],u32=n=>Array.from({length:5},(_,i)=>n>>>(7*i)&(i===4?15:127));
const r14=(a,p)=>a[p]|a[p+1]<<7,r32=(a,p)=> (a[p]|a[p+1]<<7|a[p+2]<<14|a[p+3]<<21|a[p+4]<<28)>>>0;
const eq=(a,b)=>a?.length===b?.length&&a.every((v,i)=>v===b[i]);
const fnv=a=>{let h=0x811c9dc5;for(const v of a)h=Math.imul(h^v,16777619);return h>>>0;};
const seal=a=>{new DataView(a.buffer).setUint32(a.length-4,fnv(a.subarray(0,a.length-4)),true);return a;};
function emptyProject() {
  const a=bytes(fixture.project),p=parseProject(a,fixture.compat);a.fill(0,10,394);
  for(const t of p.tracks){a[t.userAt-2]=fixture.engines.indexOf('SYNTH');a[t.userAt]=0;a[t.at]=64;}
  return seal(a);
}
class Device {
  constructor({source=false,identical=false,clean=false,local=false,compat=fixture.compat}={}) {
    this.samples=new Map();this.local=local;this.slotPatterns=new Map();this.importPatterns=null;this.readScope=null;
    this.compat=compat;
    this.info={version:'TEST',engines:fixture.engines,projectSlots:20};this.objects=new Map();this.writes=[];this.frames=[];
    this.current=clean?emptyProject():bytes(fixture.project);this.slots=new Map();this.patterns=new Map();this.users=new Map();this.live=new Map();
    if(!clean) {
      this.slots.set(1,bytes(fixture.saved));this.slots.set(2,bytes(fixture.saved));
      const p=bytes(fixture.pattern);if(!source&&!identical)p[8]=70;this.patterns.set(0,p);
      const user=bytes(fixture.user);if(!source&&!identical)user[4]=88;this.users.set(3,user);
      if(source)this.live.set(0,bytes(fixture.live));
    }
    this.request=this.request.bind(this);
  }
  record(kind,id){return kind===4?this.samples.get(id):kind===0?(id?this.slots.get(id):this.current):kind===1?(this.importPatterns||this.readScope||this.patterns).get(id):kind===2?this.live.get(id):this.users.get(id);}
  async request([cmd,a]) {
    this.frames.push([cmd,a.slice()]);
    if(this.disconnected)throw Error('USB disconnected');
    if(cmd===PROJECT_COMMAND) {
      const [op,kind,id]=a;let payload=[];
      if(!op) {assert(!this.active);this.active=true;payload=[...this.compat,...Array.from({length:6},(_,k)=>[0,this.live.has(k)?1:0]).flat(),...Array.from({length:64},(_,i)=>this.patterns.has(i)?1:0),...Array.from({length:32},(_,i)=>this.users.has(i)?1:0)];payload.push(this.local?1:0,this.samples.has(0)?1:0);this.importPatterns=null;this.readScope=null;}
      else if(op===5){this.importPatterns=null;this.readScope=null;this.active=false;this.stage=null;this.fsStage=null;}
      else if(!this.active)return [op,5];
      else if(op===9){assert(this.local);this.importPatterns=new Map();}
      else if(op===8){}
      else if(op===6)throw Error('No factory references in this fixture');
      else if(op===1) {
        if(kind===0)this.readScope=id?this.slotPatterns.get(id):null;
        const record=this.record(kind,id);if(!record)return [op,2];
        const off=r14(a,3);payload=[kind,id,...u14(off),...u14(record.length),...u32(crc32(record)),...pack7(record.slice(off,off+256))];
      } else if(op===2) {assert(!this.stage);this.stage={kind,id,length:r14(a,3),crc:r32(a,5),data:[]};}
      else if(op===3) {assert.equal(this.stage.kind,kind);assert.equal(this.stage.id,id);assert.equal(this.stage.data.length,r14(a,3));this.stage.data.push(...unpack7(a.slice(5)));}
      else if(op===4||op===7) {
        const st=this.stage,data=bytes(st.data);assert.equal(data.length,st.length);assert.equal(crc32(data),st.crc);
        if(kind===0)parseProject(data,fixture.compat);
        if(op===4) {
          if(this.failCommit&&kind===0)throw Error('Flash write failed');
          if(kind!==0&&this.record(kind,id)&&!eq(this.record(kind,id),data))return [op,4];
          if(kind===0){this.slots.set(id+1,data);if(this.local){this.slotPatterns.set(id+1,new Map(this.importPatterns));data.set([83,80,76,49],2984);for(const key of this.importPatterns.keys())data[2988+key]=key+1;seal(data);}}
          else (kind===4?this.samples:kind===1?(this.importPatterns||this.patterns):this.users).set(id,data);
          this.writes.push({kind,id,data});
        }
        this.stage=null;
      }
      return [op,0,...payload];
    }
    throw Error(`Unexpected command ${cmd}`);
  }
}
const source=new Device({source:true});
const sourceState=JSON.stringify({slots:[...source.slots],patterns:[...source.patterns],users:[...source.users]});
const exported=await exportProject(source.request,source.info,0),parsed=readProjectFile(JSON.stringify(exported));
assert.equal(exported.format,'undertow-project');
assert.equal(readProjectFile({...exported,format:'skiff-project'}).graph.name,parsed.graph.name);

assert.equal(parsed.graph.name,''); // current unsaved music has no name in this fixture
assert.equal(exported.live.length,1);assert.equal(exported.live[0].pattern,64);assert.equal(parsed.patterns.size,2);
assert.equal(parsed.users.size,1);assert.equal(parsed.samples.size,0);assert(!source.active);assert.equal(source.writes.length,0);
assert.equal(sourceState,JSON.stringify({slots:[...source.slots],patterns:[...source.patterns],users:[...source.users]}));
console.log('project: current music exports working edits and only required dependencies without writes');
const saved=await exportProject(source.request,source.info,1);assert.equal(saved.live.length,0);assert.equal(saved.patterns.length,1);assert.equal(readProjectFile(saved).graph.name,'PORTABLE');
console.log('project: saved slots export without loading or changing current music');
const target=new Device(),oldPattern=target.patterns.get(0).slice(),oldUser=target.users.get(3).slice(),oldSlot=target.slots.get(1).slice(),oldLive=target.current.slice();
const plan=await prepareProjectImport(target.request,target.info,exported,1);assert.equal(target.writes.length,0);assert.equal(plan.patterns,2);assert.equal(plan.sounds,1);assert.equal(plan.samples,0);
await plan.commit();assert(!target.active);assert.equal(target.writes.at(-1).kind,0);assert.equal(target.writes.at(-1).id,1);
assert(eq(oldPattern,target.patterns.get(0)));assert(eq(oldUser,target.users.get(3)));assert(eq(oldSlot,target.slots.get(1)));assert(eq(oldLive,target.current));
const imported=target.slots.get(2),g=parseProject(imported,fixture.compat);
assert.equal(g.tracks[0].value,2);assert.equal(g.tracks[0].user,0);assert.equal(g.entries[0][1].sound.user,0);
assert.equal(target.users.get(0)[143]-64,2);assert.equal(target.patterns.get(g.entries[0][0].pattern)[8],62);
assert.equal(new DataView(target.patterns.get(g.entries[0][0].pattern).buffer).getInt16(634,true),2);
assert(eq(imported.slice(484,1341),bytes(fixture.project).slice(484,1341)),'FM6 and first DX kit unchanged');
console.log('project: import remaps patterns and user sounds while preserving source automation; unrelated music unchanged');
const again=await exportProject(target.request,target.info,2),third=new Device({clean:true});
await (await prepareProjectImport(third.request,third.info,again,0)).commit();
const thirdGraph=parseProject(third.slots.get(1),fixture.compat);assert.equal(thirdGraph.tracks[0].value,2);assert.equal(third.patterns.get(thirdGraph.entries[0][0].pattern)[8],62);
console.log('project: exported imported project is portable to a third device');
const identical=new Device({identical:true}),reuse=await prepareProjectImport(identical.request,identical.info,exported,3);
assert.equal(reuse.samples,0);assert.equal(reuse.sounds,0);assert.equal(reuse.patterns,1);await reuse.cancel();assert.equal(identical.writes.length,0);assert(!identical.active);
console.log('project: identical dependencies are reused and cancelling preview performs no writes');
const full=new Device();for(let i=1;i<64;i++)full.patterns.set(i,bytes(fixture.pattern));
await assert.rejects(()=>prepareProjectImport(full.request,full.info,exported,0),/unused storage/);assert.equal(full.writes.length,0);assert(!full.active);
const corrupt=structuredClone(exported);corrupt.patterns[0].blob.data='AAAA'+corrupt.patterns[0].blob.data.slice(4);
assert.throws(()=>readProjectFile(corrupt),/checksum/);
const missing=structuredClone(exported);missing.samples=[{id:0}];assert.throws(()=>readProjectFile(missing),/sample|blob|object/i);
const incompatible=new Device(),wrong=structuredClone(exported);wrong.compat[9]^=1;
await assert.rejects(()=>prepareProjectImport(incompatible.request,incompatible.info,wrong,0),/matching firmware/);assert.equal(incompatible.writes.length,0);assert(!incompatible.active);
console.log('project: full storage, corrupted files, missing dependencies and incompatible firmware fail before writes');
const broken=new Device(),unchanged=broken.slots.get(2).slice(),failed=await prepareProjectImport(broken.request,broken.info,exported,1);broken.failCommit=true;
await assert.rejects(()=>failed.commit(),/committed last/);assert(eq(unchanged,broken.slots.get(2)));assert(!broken.active);
console.log('project: failed final write preserves the previous destination and releases the lease');
const twentieth=new Device({clean:true});
const plan20=await prepareProjectImport(twentieth.request,twentieth.info,exported,19);await plan20.commit();
assert(twentieth.slots.has(20));assert(!twentieth.slots.has(4));
const round20=await exportProject(twentieth.request,twentieth.info,20);readProjectFile(round20);
await assert.rejects(()=>prepareProjectImport(twentieth.request,twentieth.info,exported,20),/available project slot/);
console.log('project: twentieth slot imports and exports without aliasing existing slots');
const owned=new Device({clean:true,local:true});
for(let i=0;i<64;i++)owned.patterns.set(i,bytes(fixture.pattern));
const liveBefore=owned.current.slice();
for(let slot=0;slot<20;slot++){
 const plan=await prepareProjectImport(owned.request,owned.info,exported,slot);await plan.commit();
 assert(owned.slotPatterns.get(slot+1).size===2);
}
assert(eq(liveBefore,owned.current));assert.equal(owned.patterns.size,64);
const ownedExport=await exportProject(owned.request,owned.info,20);const ownedParsed=readProjectFile(ownedExport);
assert.equal(ownedParsed.patterns.size,2);assert(ownedExport.project);
const first=owned.slotPatterns.get(1).get(0).slice();owned.slotPatterns.get(20).get(0)[8]^=1;
assert(eq(first,owned.slotPatterns.get(1).get(0)));
console.log('project: twenty owned imports use local IDs even with a full working bank; exports and edits stay isolated');
const extra=owned.slots.get(20);owned.slotPatterns.get(20).set(9,bytes(fixture.pattern));extra[2988+9]=42;seal(extra);
const withUnused=await exportProject(owned.request,owned.info,20);assert(withUnused.pool.includes(9));assert.equal(readProjectFile(withUnused).patterns.size,3);
const unusedTarget=new Device({clean:true,local:true});await(await prepareProjectImport(unusedTarget.request,unusedTarget.info,withUnused,0)).commit();
assert(unusedTarget.slotPatterns.get(1).has(9));assert.equal(unusedTarget.slotPatterns.get(1).size,3);
console.log('project: unused owned patterns and their local numbers survive export/import');
extra.set([83,80,76,51],2984);extra[2976+7]|=0x80;extra[2988+63]=0;
owned.slotPatterns.get(20).set(63,bytes(fixture.pattern));seal(extra);
const highKey=await exportProject(owned.request,owned.info,20);
assert(highKey.pool.includes(63));assert(readProjectFile(highKey).patterns.has(63));
console.log('project: unused pattern with a nine-bit key exports');
console.log('project web tests passed');

// Samples are real project dependencies: export, preflight capacity, reuse and commit ordering.
fixture.compat[8]=1; // Exercise a sample-capable source and target independently of the FM-1 fixture.
const sampleBytes=new Uint8Array(16128).fill(255),sv=new DataView(sampleBytes.buffer);
sampleBytes.fill(0,0,480);sv.setUint32(0,0x504d5346,true);sv.setUint16(4,1,true);sampleBytes[6]=1;
sv.setUint32(16,256,true);sv.setUint32(36,512,true);sv.setUint32(44,511,true);sv.setUint32(48,32768,true);
sv.setInt16(52,60*16,true);sampleBytes[57]=0;sampleBytes[58]=127;sampleBytes.fill(0x12,512,768);sv.setUint32(20,crc32(sampleBytes.slice(512,768)),true);
const sampleSource=new Device({source:true,clean:true}),sp=parseProject(sampleSource.current,fixture.compat),st=sp.tracks[0];
sampleSource.current[st.userAt-2]=fixture.engines.indexOf('SAMPLE');sampleSource.current[st.at]=fixture.compat[7]+64;seal(sampleSource.current);
sampleSource.samples.set(0,sampleBytes);
const withSample=await exportProject(sampleSource.request,sampleSource.info,0);
assert.equal(readProjectFile(withSample).samples.size,1);
const noSampleCompat=fixture.compat.map((v,i)=>i===8?0:v),retiredTarget=new Device({clean:true,compat:noSampleCompat});
await assert.rejects(()=>prepareProjectImport(retiredTarget.request,retiredTarget.info,withSample,0),/matching firmware/);
assert.equal(retiredTarget.writes.length,0);assert(!retiredTarget.active);
const sampleTarget=new Device({clean:true}),samplePlan=await prepareProjectImport(sampleTarget.request,sampleTarget.info,withSample,0);
assert.equal(samplePlan.samples,1);assert.equal(sampleTarget.writes.length,0);await samplePlan.commit();
assert.equal(sampleTarget.writes[0].kind,4);assert.equal(sampleTarget.writes.at(-1).kind,0);assert(eq(sampleTarget.samples.get(0),sampleBytes));
assert.equal(readProjectFile(await exportProject(sampleTarget.request,sampleTarget.info,1)).samples.size,1);
const reuseTarget=new Device({clean:true});reuseTarget.samples.set(0,sampleBytes);
const samePlan=await prepareProjectImport(reuseTarget.request,reuseTarget.info,withSample,0);assert.equal(samePlan.samples,0);await samePlan.cancel();
const occupiedSample=new Device({clean:true});occupiedSample.samples.set(0,sampleBytes.map((b,i)=>i===512?b^1:b));
await assert.rejects(()=>prepareProjectImport(occupiedSample.request,occupiedSample.info,withSample,0),/different sample bank/);assert.equal(occupiedSample.writes.length,0);
const malformedSample=structuredClone(withSample),badSample=sampleBytes.slice();new DataView(badSample.buffer).setUint32(32,20000,true);
malformedSample.samples[0].blob={size:badSample.length,crc:crc32(badSample),data:Buffer.from(badSample).toString('base64')};
assert.throws(()=>readProjectFile(malformedSample),/zone/);
console.log('project samples: portable audio, empty-bank allocation, identical reuse, occupied-bank refusal, preflight validation and header/project ordering passed');
