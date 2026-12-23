// SPDX-License-Identifier: GPL-3.0-only
// Portable SKF5 projects. The browser owns buffers; firmware streams bounded objects.
import { crc32, pack7, unpack7, formatMatches, validateSampleImage } from './fm1binary.js';
export const PROJECT_COMMAND = 90;
const fail = message => { throw new Error(message); };
const eq = (a,b) => a?.length === b?.length && a.every((v,i) => v === b[i]);
const u14 = n => [n & 127,n >> 7 & 127];
const u32 = n => Array.from({length:5},(_,i) => n >>> (7*i) & (i===4?15:127));
const r32 = (a,p=0) => { if(a.length<p+5 || a[p+4]>15) fail('Invalid project transfer number.'); return (a[p]|a[p+1]<<7|a[p+2]<<14|a[p+3]<<21|a[p+4]<<28)>>>0; };
const fnv = a => { let h=0x811c9dc5; for(const v of a) h=Math.imul(h^v,16777619); return h>>>0; };
const checksum = a => new DataView(a.buffer,a.byteOffset,a.byteLength).setUint32(a.length-4,fnv(a.subarray(0,a.length-4)),true);
const b64 = a => { let s=''; for(const v of a)s+=String.fromCharCode(v); return btoa(s); };
const blob = a => ({size:a.length,crc:crc32(a),data:b64(a)});
function unblob(o,max) {
  if(!o || !Number.isInteger(o.size) || o.size<1 || o.size>max || !Number.isInteger(o.crc) || o.crc<0 || o.crc>0xffffffff || typeof o.data!=='string' || o.data.length!==4*Math.ceil(o.size/3))fail('Invalid project file object.');
  let text;try{text=atob(o.data);}catch{fail('Invalid project file encoding.');}
  const a=Uint8Array.from(text,c=>c.charCodeAt(0));
  if(a.length!==o.size || crc32(a)!==o.crc || b64(a)!==o.data)fail('Project file checksum mismatch.');
  return a;
}
function pattern(a,compat) {
  if(a.length!==888 || a[0]!==3 || a[1]!==compat[1]+(compat[2]<<7) || (a[7]&127)>64)fail('Unsupported pattern record.');
  const v=new DataView(a.buffer,a.byteOffset,a.length),pe0=compat[3]+(compat[4]<<7),sources=[];
  for(let i=0;i<(a[7]&127);i++) {
    const p=632+i*4,id=(a[p+1]&127)|((a[p]&64)<<1),value=v.getInt16(p+2,true);
    if(id>=compat[1]+(compat[2]<<7) || value< -64 || value>127)fail('Invalid pattern automation.');
    if(id===pe0)sources.push({at:p+2,value});
  }
  // Validate the fixed timing and steps before a single write is attempted.
  if(a[2]<65 || a[2]>128 || a[3]<64 || a[3]>73 || a[4]<64 || a[4]>164 || a[5]<64 || a[5]>191 || a[6]<64 || a[6]>67)fail('Invalid pattern timing.');
  for(let i=0;i<64;i++) {
    const p=8+i*9;
    const n=a[p+4]&7,time=(a[p+4]>>3)&3,hit=a[p+6];let ties=a[p+7];
    let condition=[0,1,2,3].reduce((v,j)=>v|((a[p+j]>>7)<<j),0);
    if(time===3 || time!==0&&n<4&&(a[p+3]&127)===1 || time!==0&&n===4&&!hit&&(ties&128))condition|=16;
    if(time!==0&&n===4&&!hit)ties&=127;
    if(n>4 || (a[p+8]&127)>101 || (a[p+4]&128)&&((a[p+5]|a[p+8])&128) || condition>=18 || (ties&~(hit?hit:(1<<n)-1)))fail('Invalid project step.');
  }
  return sources;
}
function sound(a,compat) {
  if(a.length!==320 || a[0]!==165 || a[1]!==6 || a[3]!==compat[5]+(compat[6]<<7) || !a[4] || a.subarray(16,16+a[3]).some(v=>v>191) || a.subarray(192).some(v=>v>127))fail('Invalid project sound.');
  return {engine:a[2],at:16+127,value:a[16+127]-64};
}
export function parseProject(a,compat) {
  if(a.length!==3072 || new DataView(a.buffer,a.byteOffset,a.length).getUint32(0,true)!==0x534b4635 || new DataView(a.buffer,a.byteOffset,a.length).getUint32(4,true)!==3072 || a[8]!==1 || a[9]!==0 || new DataView(a.buffer,a.byteOffset,a.length).getUint32(3068,true)!==fnv(a.subarray(0,3068)))fail('Invalid or unsupported SKF5 project.');
  if(a[482]>=6 || a[483]>2)fail('Invalid project selection or song mode.');
  const entries=Array.from({length:6},(_,k)=>Array.from({length:16},(_,e)=>{
    const p=10+(k*16+e)*4,pat=a[p],s=a[p+2],pi=a[p+3];
    if(pat>65 || a[p+1]>16 || s>=128 && (s&127)>31 || s<128 && s>63 || (!s&&pi))fail('Invalid project list entry.');
    return {at:p,pattern:pat&&pat!==65?pat-1:null,rest:pat===65,sound:s>=128?{user:s&127}:s?{engine:s-1,preset:pi}:null};
  }));
  if(a.subarray(394,400).some(v=>v>15))fail('Invalid project cursor.');
  let pos=1341;
  pos+=1+2*a[pos];
  const tracks=[];
  for(let k=0;k<6;k++) {
    if(pos+4>3056 || a[pos+2]>32 || a[pos+3]!==compat[5]+(compat[6]<<7) || pos+4+a[pos+3]>3056)fail('Invalid project parameters.');
    const start=pos,count=a[pos+3];
    if(a.subarray(pos+4,pos+4+count).some(v=>v>191))fail('Invalid project parameter value.');
    tracks.push({engine:a[start],user:a[start+2]?a[start+2]-1:null,userAt:start+2,at:start+4+127,value:a[start+4+127]-64});
    pos+=4+count;
  }
  if(pos+441>3056 || a[pos]>1)fail('Invalid project drum kits.');
  for(const off of [484,...(a[pos]?Array.from({length:5},(_,i)=>pos+1+88*i):[])]) {
    if(off===484 && !a[off])continue;
    if(off===484 && a[off]!==0x58)fail('Invalid DX kit marker.');
    const base=off+(off===484?1:0);
    for(let ln=0;ln<8;ln++) if(((a[base+ln*11]>>2)&3)>2 || a.subarray(base+ln*11+1,base+ln*11+11).some(v=>v>127))fail('Invalid DX kit.');
  }
  const name=new TextDecoder().decode(a.subarray(3056,3068)).replace(/\0.*$/s,'');
  if(!/^[\x20-\x7e]{0,12}$/.test(name))fail('Invalid project name.');
  return {entries,tracks,name};
}
function typed(items,max,size,compat,validate) {
  if(!Array.isArray(items)||items.length>max)fail('Too many project objects.');
  const map=new Map();
  for(const o of items) {
    if(!Number.isInteger(o.id)||o.id<0||o.id>=max||map.has(o.id))fail('Invalid or duplicate project object ID.');
    const data=unblob(o.blob,size); validate(data,compat);map.set(o.id,data);
  }
  return map;
}
function sampleRef(engine,value,engines,compat) {
  const name=engines[engine];if(!name)fail('Unknown engine in project.');
  if(['SAMPLE','GRAIN'].includes(name) && value>=compat[7]) {
    const id=value-compat[7];if(id>=compat[8])fail('Unavailable user sample bank.');return id;
  }
  if(name==='DRUM' && value===12){if(!compat[8])fail('Unavailable user sample bank.');return 0;}
  if(name==='DRUM' && (value===13||value===14))fail('Unavailable user sample bank.');
  return null;
}
const sampleImage = validateSampleImage;
function graph(bundle,engines) {
  const {project,patterns,users,factories,live,compat}=bundle,p=parseProject(project,compat);
  if(bundle.pool!==undefined&&(!Array.isArray(bundle.pool)||bundle.pool.length>64||new Set(bundle.pool).size!==bundle.pool.length||bundle.pool.some(id=>!Number.isInteger(id)||id<0||id>=64||!patterns.has(id))))fail('Invalid project pattern bank.');
  const patternsUsed=new Set(bundle.pool||[]),usersUsed=new Set(),factoryUsed=new Set(),samples=new Set();
  const enginesByTrack=p.tracks.map(t=>new Set([t.engine]));
  for(const t of p.tracks)if(t.user!==null)usersUsed.add(t.user);
  for(let k=0;k<6;k++)for(let e=0;e<16;e++) {
    const entry=p.entries[k][e],override=live.find(l=>l.track===k&&l.entry===e);
    if(override)entry.pattern=override.pattern;
    if(entry.pattern!==null)patternsUsed.add(entry.pattern);
    if(entry.sound?.user!==undefined)usersUsed.add(entry.sound.user);
    if(entry.sound?.engine!==undefined)factoryUsed.add(`${entry.sound.engine}:${entry.sound.preset}`);
  }
  const add=(engine,value)=>{const id=sampleRef(engine,value,engines,compat);if(id!==null)samples.add(id);};
  for(const t of p.tracks)add(t.engine,t.value);
  for(const id of usersUsed) {const data=users.get(id);if(!data)fail('A referenced user sound is missing.');const s=sound(data,compat);add(s.engine,s.value);}
  for(const id of factoryUsed) {const data=factories.get(id);if(!data)fail('A referenced factory sound is missing.');const s=sound(data,compat);add(s.engine,s.value);}
  for(let k=0;k<6;k++) {
    for(const entry of p.entries[k])if(entry.sound) {
      const s=sound(entry.sound.user!==undefined?users.get(entry.sound.user):factories.get(`${entry.sound.engine}:${entry.sound.preset}`),compat);
      enginesByTrack[k].add(s.engine);
    }
    for(const entry of p.entries[k])if(entry.pattern!==null) {
      const data=patterns.get(entry.pattern);if(!data)fail('A referenced pattern is missing.');
      for(const src of pattern(data,compat))for(const engine of enginesByTrack[k])add(engine,src.value);
    }
  }
  return {...p,patternsUsed,usersUsed,factoryUsed,samples,enginesByTrack};
}
export function readProjectFile(file) {
  if(typeof file==='string') {if(file.length>2*1024*1024)fail('Project file exceeds 2 MiB.');file=JSON.parse(file);}
  if(!file || !formatMatches(file.format,'project') || file.version!==1 || !Array.isArray(file.compat)||file.compat.length!==14 || file.compat.some(v=>!Number.isInteger(v)||v<0||v>127)||(file.compat[0]!==1||file.compat[5]+(file.compat[6]<<7)!==175||file.compat[3]+(file.compat[4]<<7)+8!==file.compat[1]+(file.compat[2]<<7)||file.compat[8]>1) || !Array.isArray(file.engines)||file.engines.length>32||file.engines.some(e=>typeof e!=='string'||e.length>24))fail('Unsupported project file.');
  const {compat}=file,project=unblob(file.project,3072),p=parseProject(project,compat);
  const patterns=typed(file.patterns,70,888,compat,pattern),users=typed(file.users,32,320,compat,sound),factories=new Map();
  if(!Array.isArray(file.factories)||file.factories.length>96)fail('Invalid factory sounds.');
  for(const f of file.factories) {
    const key=`${f.engine}:${f.preset}`;
    if(!Number.isInteger(f.engine)||f.engine<0||f.engine>=file.engines.length||!Number.isInteger(f.preset)||f.preset<0||f.preset>127||factories.has(key))fail('Invalid factory reference.');
    const data=unblob(f.blob,320);if(sound(data,compat).engine!==f.engine)fail('Factory engine mismatch.');factories.set(key,data);
  }
  if(!Array.isArray(file.live)||file.live.length>6)fail('Invalid live patterns.');
  const seen=new Set(),live=file.live.map(l=>{
    if(!l||!Number.isInteger(l.track)||l.track<0||l.track>5||!Number.isInteger(l.entry)||l.entry<0||l.entry>15||!Number.isInteger(l.pattern)||l.pattern<64||l.pattern>69||!patterns.has(l.pattern)||seen.has(l.track))fail('Invalid live pattern reference.');
    seen.add(l.track);return {...l};
  });
  const samples=new Map();
  if(!Array.isArray(file.samples)||file.samples.length>1)fail('Only one user sample bank is supported.');
  for(const x of file.samples){if(x.id!==0||samples.has(x.id))fail('Invalid sample bank identifier.');samples.set(x.id,sampleImage(unblob(x.blob,16128)));}
  const bundle={...file,project,patterns,users,factories,live,samples},g=graph(bundle,file.engines);
  for(const id of g.samples)if(!samples.has(id))fail('A referenced sample is missing.');
  if(g.patternsUsed.size!==patterns.size||g.usersUsed.size!==users.size||g.factoryUsed.size!==factories.size||g.samples.size!==samples.size)fail('Project file contains unreferenced objects.');
  return {...bundle,graph:g};
}
export class ProjectDevice {
  constructor(request) {this.request=request;this.active=false;}
  async call(op,args=[]) {
    if(this.closed&&op!==5)fail('Project transfer was cancelled.');
    const a=await this.request([PROJECT_COMMAND,[op,...args]],{timeout:12000,retries:0});
    if(!a||a[0]!==op||a[1])fail(['','Invalid project request','Invalid or missing project data','Stop playback before project transfer','Project storage write failed or destination is in use','Project transfer expired; start again'][a?.[1]]||'Invalid project transfer reply.');
    return a.slice(2);
  }
  async begin() {
    const a=await this.call(0);this.active=true;
    if((a.length!==122&&a.length!==123&&a.length!==124)||a[0]!==1)fail('Update firmware for portable project files.');
    this.compat=a.slice(0,14);this.timer=setInterval(()=>this.call(8).catch(e=>{this.failure=e;}),4000);this.timer.unref?.();this.live=Array.from({length:6},(_,k)=>({entry:a[14+k*2],present:!!a[15+k*2]}));
    this.sampleUsed=!!a[123];this.localProjects=!!(a[122]&1);this.patterns=a.slice(26,90);this.users=a.slice(90,122);return this;
  }
  async close() {this.closed=true;clearInterval(this.timer);if(this.active){this.active=false;await this.call(5).catch(()=>{});}}
  async read(kind,id) {
    let out,crc;
    for(let off=0;;off+=256) {
      const a=await this.call(1,[kind,id,...u14(off)]),len=a[4]|a[5]<<7;
      if(a[0]!==kind||a[1]!==id||(a[2]|a[3]<<7)!==off||!len||len>(kind===4?16128:3072))fail('Unexpected project read reply.');
      const sum=r32(a,6),part=unpack7(a.slice(11));
      if(!out){out=new Uint8Array(len);crc=sum;}
      if(len!==out.length||sum!==crc||part.length!==Math.min(256,len-off))fail('Project changed during export.');
      out.set(part,off);if(off+part.length===len)break;
    }
    if(crc32(out)!==crc)fail('Project read checksum mismatch.');return out;
  }
  async factory(engine,preset) {
    const a=await this.call(6,[engine,preset]);
    if(a[0]!==engine||a[1]!==preset)fail('Unexpected factory sound reply.');
    const data=unpack7(a.slice(2));sound(data,this.compat);return data;
  }
  async write(kind,id,data,progress=()=>{},validate=false) {
    if(this.failure)throw this.failure;
    await this.call(2,[kind,id,...u14(data.length),...u32(crc32(data))]);
    for(let off=0;off<data.length;off+=256){await this.call(3,[kind,id,...u14(off),...pack7(data.slice(off,off+256))]);progress(Math.min(off+256,data.length)/data.length);}
    await this.call(validate?7:4,[kind,id]);
  }
}
async function collect(device,source,engines,firmware,progress=()=>{}) {
  const project=await device.read(0,source),p=parseProject(project,device.compat),patterns=new Map(),users=new Map(),factories=new Map(),live=[];
  if(!source)for(let k=0;k<6;k++)if(device.live[k].present) {
    const data=await device.read(2,k),entry=device.live[k].entry,old=p.entries[k][entry].pattern;
    if(old!==null && !patterns.has(old))patterns.set(old,await device.read(1,old));
    if(old===null||!eq(data,patterns.get(old))) {patterns.set(64+k,data);live.push({track:k,entry,pattern:64+k});}
  }
  const refs=new Set();
  for(let k=0;k<6;k++) {
    if(p.tracks[k].user!==null)refs.add(p.tracks[k].user);
    for(const e of p.entries[k]) {
      if(e.sound?.user!==undefined)refs.add(e.sound.user);
      if(e.sound?.engine!==undefined) {
        const key=`${e.sound.engine}:${e.sound.preset}`;
        if(!factories.has(key))factories.set(key,await device.factory(e.sound.engine,e.sound.preset));
      }
    }
    for(let e=0;e<16;e++) {
      const id=live.find(l=>l.track===k&&l.entry===e)?.pattern??p.entries[k][e].pattern;
      if(id!==null && !patterns.has(id))patterns.set(id,await device.read(1,id));
    }
  }
  for(const id of refs)users.set(id,await device.read(3,id));
  const bundle={compat:device.compat,project,patterns,users,factories,live},g=graph(bundle,engines);
  const pool=[];
  if(device.localProjects){
    const arranged=new Set(p.entries.flat().map(e=>e.pattern).filter(id=>id!==null));
    for(let id=0;id<64;id++){
      const high=project[2984]===83&&project[2985]===80&&project[2986]===76&&project[2987]===51;
      const owned=source?(project[2988+id]!==0||(high&&!!(project[2976+(id>>3)]&(1<<(id&7))))):device.patterns[id]===1;
      if(!owned||(arranged.has(id)&&!g.patternsUsed.has(id)))continue;
      if(!patterns.has(id))patterns.set(id,await device.read(1,id));
      pool.push(id);g.patternsUsed.add(id);
    }
  }
  for(const id of [...patterns.keys()])if(!g.patternsUsed.has(id))patterns.delete(id);
  const samples=[];for(const id of g.samples){const data=await device.read(4,id);sampleImage(data);samples.push({id,blob:blob(data)});}
  project.fill(0,2976,3052);checksum(project);
  return {format:'undertow-project',version:1,...(device.localProjects?{pool}:{}),firmware,engines,compat:device.compat,created:new Date().toISOString(),project:blob(project),patterns:[...patterns].map(([id,data])=>({id,blob:blob(data)})),users:[...users].map(([id,data])=>({id,blob:blob(data)})),factories:[...factories].map(([key,data])=>{const [engine,preset]=key.split(':').map(Number);return {engine,preset,blob:blob(data)};}),samples,live};
}
export async function exportProject(request,info,source=0,progress=()=>{}) {
  const d=new ProjectDevice(request);
  try {await d.begin();const file=await collect(d,source,info.engines,info.version,progress);readProjectFile(file);return file;}
  finally {await d.close();}
}
function mappedSource(engine,value,engines,compat) {
  sampleRef(engine,value,engines,compat);return value;
}
function remapSound(data,engines,compat) {
  const s=sound(data,compat);sampleRef(s.engine,s.value,engines,compat);return data;
}
function remapPattern(data,contexts,engines,compat) {
  for(const source of pattern(data,compat))for(const engine of contexts)sampleRef(engine,source.value,engines,compat);
  return data;
}
function allocate(items,occupied,existing,remap) {
  const map=new Map(),writes=[],chosen=new Map();
  for(const [id,original] of items) {
    const data=remap(original),key=b64(data);
    let target=chosen.get(key);
    if(target===undefined)target=[...existing].find(([,v])=>eq(v,data))?.[0];
    if(target===undefined) {target=occupied.findIndex((v,i)=>!v&&!writes.some(w=>w.id===i));if(target<0)fail('Not enough unused storage for this project. No project has been replaced.');writes.push({id:target,data});}
    map.set(id,target);chosen.set(key,target);
  }
  return {map,writes};
}
function allocateLocal(items){
  const sourceIds=new Set([...items.keys()].map(key=>Number(key.split(':')[1]))),used=new Set([...sourceIds].filter(id=>id<64));
  const ids=new Map(),map=new Map(),writes=new Map();
  for(const [key,data]of items){const source=Number(key.split(':')[1]);let id=ids.get(source);
    if(id===undefined){id=source<64?source:Array.from({length:64},(_,i)=>i).find(i=>!used.has(i));if(id===undefined)fail('This project needs more than 64 local pattern slots.');ids.set(source,id);used.add(id);}
    if(writes.has(id)&&!eq(writes.get(id),data))fail('Conflicting data for one project pattern.');
    map.set(key,id);writes.set(id,data);
  }
  return {map,writes:[...writes].map(([id,data])=>({id,data}))};
}
// Shipped grooves predate the 1.2 sampler restoration. Their stored sound and
// pattern layouts are identical; only the unused retired SAMPLE engine changed.
const COMPAT_1_2 = [1,54,1,46,1,47,1,5,1,25,29,12,76,9];
const SHIPPED_COMPAT = [1,54,1,46,1,47,1,5,0,28,101,103,47,2];
// v1.5 changed the release signature; the FM-1 release has user samples disabled.
const COMPAT_1_5 = [1,54,1,46,1,47,1,5,1,82,82,44,109,8];
// Display-name changes update the catalog fingerprint. These verified 1.5
// variants keep the shipped projects' engine slots and parameter layout.
const COMPAT_1_5_NAMED = [
  [1,54,1,46,1,47,1,5,1,103,93,51,105,10],
  [1,54,1,46,1,47,1,5,0,71,100,62,94,3],
];
function compatibleProject(bundle, device, engines) {
  if(eq(bundle.compat,device.compat)&&eq(bundle.engines,engines))return true;
  const withoutSamples = c => c.map((v,i)=>i===8?0:v);
  if(bundle.samples.size)return false;
  if(bundle.compat[8]===1 && device.compat[8]===0 &&
     eq(withoutSamples(bundle.compat),device.compat) && eq(bundle.engines,engines))return true;
  const knownTarget =
    eq(device.compat,COMPAT_1_2) ||
    eq(device.compat,withoutSamples(COMPAT_1_2)) ||
    eq(device.compat,COMPAT_1_5) ||
    eq(device.compat,withoutSamples(COMPAT_1_5)) ||
    COMPAT_1_5_NAMED.some(compat=>eq(device.compat,compat));
  if(!(eq(bundle.compat,COMPAT_1_2)||eq(bundle.compat,SHIPPED_COMPAT))||
     !knownTarget)return false;
  if(bundle.engines.length!==engines.length||bundle.engines.some((name,i)=>name!==engines[i]&&!(i===4&&name==='-'&&engines[i]==='SAMPLE')))return false;
  return !bundle.graph.enginesByTrack.some(used=>used.has(4));
}
export async function prepareProjectImport(request,info,input,slot) {
  const bundle=readProjectFile(input);if(!Number.isInteger(slot)||slot<0||slot>=(info.projectSlots||4))fail('Choose an available project slot.');
  const d=new ProjectDevice(request);
  try {
    await d.begin();
    if(!compatibleProject(bundle,d,info.engines))fail('Project requires matching firmware sounds and stored layouts. Update both devices to the same firmware.');
    for(const [key,data] of bundle.factories) {const [e,p]=key.split(':').map(Number);if(!eq(data,await d.factory(e,p)))fail('Factory sounds differ from the exported project.');}
    const sampleWrites=[];
    for(const [id,data] of bundle.samples) {
      if(d.sampleUsed){if(!eq(data,await d.read(4,id)))fail('USR1 already contains a different sample bank. Export it or clear it before importing this project.');}
      else sampleWrites.push({id,data});
    }
    const existingUsers=new Map(),existingPatterns=new Map();
    for(let i=0;i<32;i++)if(d.users[i]===1)existingUsers.set(i,await d.read(3,i));
    if(d.localProjects){await d.call(9,[slot]);d.patterns=new Array(64).fill(0);}
    else for(let i=0;i<64;i++)if(d.patterns[i]===1)existingPatterns.set(i,await d.read(1,i));
    const userItems=new Map(bundle.users);
    for(const [key,data] of bundle.factories)if(!eq(data,remapSound(data,info.engines,d.compat)))userItems.set(`factory:${key}`,data);
    const userPlan=allocate(userItems,d.users,existingUsers,data=>remapSound(data,info.engines,d.compat));
    const project=bundle.project.slice(),g=graph(bundle,info.engines),patternItems=new Map(),refs=[];
    for(let k=0;k<6;k++) {
      const t=g.tracks[k];project[t.at]=mappedSource(t.engine,t.value,info.engines,d.compat)+64;
      if(t.user!==null)project[t.userAt]=userPlan.map.get(t.user)+1;
      for(let e=0;e<16;e++) {
        const entry=g.entries[k][e];
        if(entry.sound?.user!==undefined)project[entry.at+2]=128+userPlan.map.get(entry.sound.user);
        else if(entry.sound) {
          const key=`factory:${entry.sound.engine}:${entry.sound.preset}`;
          if(userPlan.map.has(key)){project[entry.at+2]=128+userPlan.map.get(key);project[entry.at+3]=0;}
        }
        if(entry.pattern!==null) {
          const key=`${k}:${entry.pattern}`,data=remapPattern(bundle.patterns.get(entry.pattern),g.enginesByTrack[k],info.engines,d.compat);
          patternItems.set(key,data);refs.push({at:entry.at,key});
        }
      }
    }
    for(const id of bundle.pool||[])patternItems.set(`pool:${id}`,remapPattern(bundle.patterns.get(id),[],info.engines,d.compat));
    const patternPlan=d.localProjects?allocateLocal(patternItems):allocate(patternItems,d.patterns,existingPatterns,data=>data);
    for(const ref of refs)project[ref.at]=patternPlan.map.get(ref.key)+1;
    project.fill(0,2976,3052);checksum(project);parseProject(project,d.compat);
    // Firmware dry-runs the project, sounds and patterns; sample bytes were checked above.
    for(const s of userPlan.writes)await d.write(3,s.id,s.data,()=>{},true);
    for(const p of patternPlan.writes)await d.write(1,p.id,p.data,()=>{},true);
    await d.write(0,slot,project,()=>{},true);
    // All validation and capacity planning above is read-only. Keep lease through confirmation.
    let used=false;
    return {name:g.name,slot,patterns:patternPlan.writes.length,sounds:userPlan.writes.length,samples:sampleWrites.length,
      cancel:()=>d.close(),
      async commit(progress=()=>{}) {
        if(used)fail('This import plan has already been used.');used=true;
        let done=0;const total=sampleWrites.length+userPlan.writes.length+patternPlan.writes.length+1;
        const tick=f=>progress((done+f)/total);
        try {

          for(const sample of sampleWrites){await d.write(4,sample.id,sample.data,tick);done++;}
          for(const s of userPlan.writes){await d.write(3,s.id,s.data,tick);done++;}
          for(const p of patternPlan.writes){await d.write(1,p.id,p.data,tick);done++;}
          await d.write(0,slot,project,tick);done++;tick(0);
        } catch(error) {throw new Error(`${error.message} The destination project is committed last; completed dependency uploads may remain in unused storage.`);}
        finally {await d.close();}
      }};
  } catch(error) {await d.close();throw error;}
}
