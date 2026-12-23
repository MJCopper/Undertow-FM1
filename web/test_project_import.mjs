// SPDX-License-Identifier: GPL-3.0-only
// Regression: bundled grooves must import into 1.2 and failures must not leave 0% on screen.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import * as Project from './fm1project.js';
import {crc32,unpack7} from './fm1binary.js';
const files=fs.readdirSync(new URL('../projects/',import.meta.url)).filter(n=>n.endsWith('.undertow-project.json'));
const current=JSON.parse(fs.readFileSync(new URL('../projects/'+files[0],import.meta.url)));
const targetMeta=process.argv[2]?JSON.parse(fs.readFileSync(process.argv[2],'utf8')):current;
const oldCompat=[1,54,1,46,1,47,1,5,0,28,101,103,47,2];
const legacy=file=>({...structuredClone(file),firmware:'v2.7.2',compat:[...oldCompat],engines:file.engines.map((name,i)=>i===4?'-':name)});
const r14=(a,p)=>a[p]|a[p+1]<<7,r32=(a,p)=>(a[p]|a[p+1]<<7|a[p+2]<<14|a[p+3]<<21|a[p+4]<<28)>>>0;
class Device {
  constructor(compat=current.compat,engines=current.engines){this.compat=compat;this.info={engines,projectSlots:20,projectFiles:true};this.active=false;this.writes=[];this.validated=[];this.frames=[];}
  async request([cmd,a]){
    assert.equal(cmd,Project.PROJECT_COMMAND);this.frames.push(a.slice());const [op,kind,id]=a;
    if(op===0){assert(!this.active);this.active=true;return [0,0,...this.compat,...new Array(12+64+32).fill(0),1,0];}
    if(op===5){this.active=false;this.stage=null;return [5,0];}
    assert(this.active);
    if(op===2){this.stage={kind,id,length:r14(a,3),crc:r32(a,5),data:[]};}
    else if(op===3){assert.equal(r14(a,3),this.stage.data.length);this.stage.data.push(...unpack7(a.slice(5)));}
    else if(op===4||op===7){
      const data=Uint8Array.from(this.stage.data);assert.equal(data.length,this.stage.length);assert.equal(crc32(data),this.stage.crc);
      if(kind===0)Project.parseProject(data,current.compat);
      (op===4?this.writes:this.validated).push({kind,id,data});this.stage=null;
    }else assert([8,9].includes(op),`Unexpected operation ${op}`);
    return [op,0];
  }
}
for(const name of files){
  const file=JSON.parse(fs.readFileSync(new URL('../projects/'+name,import.meta.url)));
  assert.deepEqual(file.compat,current.compat);assert.equal(file.engines[4],'SAMPLE');assert.equal(file.firmware,'v1.2');
  for(const input of [file,legacy(file)]){
    const d=new Device(),parsed=Project.readProjectFile(input),plan=await Project.prepareProjectImport(r=>d.request(r),d.info,input,19);
    assert.equal(d.writes.length,0);await plan.commit();assert(!d.active);
    const expected=Project.readProjectFile(file);assert.deepEqual(parsed.project,expected.project);
    assert.equal(d.writes.at(-1).kind,0);assert.equal(d.writes.at(-1).id,19);
    for(const [id,bytes] of expected.patterns)assert(d.writes.some(w=>w.kind===1&&w.id===id&&Buffer.from(w.data).equals(Buffer.from(bytes))));
  }
}
const noSamples=current.compat.map((v,i)=>i===8?0:v);
for(const input of [current,legacy(current)]){
  const d=new Device(noSamples),plan=await Project.prepareProjectImport(r=>d.request(r),d.info,input,0);
  await plan.commit();assert.equal(d.writes.at(-1).kind,0);assert(!d.active);
}
const incompatibleNoSamples=[...noSamples];incompatibleNoSamples[9]^=1;
const mismatched=new Device(incompatibleNoSamples);
await assert.rejects(()=>Project.prepareProjectImport(r=>mismatched.request(r),mismatched.info,current,0),/matching firmware/);
assert.equal(mismatched.writes.length,0);
const wrong=legacy(current);wrong.compat[9]^=1;
const rejected=new Device();await assert.rejects(()=>Project.prepareProjectImport(r=>rejected.request(r),rejected.info,wrong,0),/matching firmware/);
assert.equal(rejected.writes.length,0);assert(!rejected.active);
const changedTarget=new Device();changedTarget.info.engines=[...current.engines];changedTarget.info.engines[8]='UNKNOWN';
await assert.rejects(()=>Project.prepareProjectImport(r=>changedTarget.request(r),changedTarget.info,legacy(current),0),/matching firmware/);assert.equal(changedTarget.writes.length,0);
console.log(`Project imports: ${files.length} current and ${files.length} original downloads passed; unknown layouts refused without writes`);
if(process.argv[2]){
  for(const name of files){
    const target=new Device(targetMeta.compat,targetMeta.engines);
    const file=JSON.parse(fs.readFileSync(new URL('../projects/'+name,import.meta.url)));
    const plan=await Project.prepareProjectImport(r=>target.request(r),target.info,file,19);
    await plan.commit();
    assert.equal(target.writes.at(-1).kind,0);
    assert.equal(target.writes.at(-1).id,19);
    assert(!target.active);
  }
  console.log(`Project imports: all ${files.length} shipped files import on the current target layout`);
}

// Execute the actual file-input and confirmation handlers with a tiny DOM adapter.
const html=fs.readFileSync(new URL('./editor.html',import.meta.url),'utf8');
const section=html.slice(html.indexOf('/* Portable project files use a firmware lease;'),html.indexOf('/* Complete archives remain'));
const nodes=new Map(),node=id=>{if(!nodes.has(id))nodes.set(id,{value:'0',files:[],textContent:'',listeners:{},addEventListener(type,fn){this.listeners[type]=fn;}});return nodes.get(id);};
const d=new Device(),errors=[];let busy=0,pending;
const context=vm.createContext({dev:{info:d.info,slotUsed:[]},UndertowProject:Project,$:node,
  t:key=>key,sessionRequest:(device,r)=>d.request(r),assertSession:()=>{},slotL:n=>String(n),
  beginBusy:()=>{busy++;return()=>busy--;},readProj:async()=>{},
  op:fn=>{pending=Promise.resolve().then(fn).catch(e=>errors.push(e));},console});
vm.runInContext(section+'\nrenderProjectFiles=()=>{};',context);
node('project-file-input').files=[{size:100,text:async()=>JSON.stringify(wrong)}];
node('project-file-input').listeners.change();await pending;
assert.match(node('project-file-status').textContent,/matching firmware/);assert(!node('project-file-status').textContent.includes('0%'));
assert.equal(busy,0);assert(!d.active);
node('project-file-input').files=[{size:100,text:async()=>JSON.stringify(legacy(current))}];
node('project-file-input').listeners.change();await pending;assert.equal(busy,1);assert(d.active);
node('project-file-confirm').listeners.click();await pending;assert.equal(busy,0);assert(!d.active);assert.equal(node('project-file-status').textContent,'projectFileImported');
node('project-file-input').files=[{size:3000000,text:async()=>''}];node('project-file-input').listeners.change();await pending;
assert.match(node('project-file-status').textContent,/exceeds/);assert.equal(busy,0);
console.log('Project UI: preflight errors shown beside file controls, cleanup releases transfer, original file imports successfully');
const keepAlive=html.slice(html.indexOf('async function keepAlive()'),html.indexOf('setInterval(keepAlive'));
let watches=0;const keep=vm.createContext({dev:{watch:true,dump:true,link:{lastSent:0}},busy:1,document:{hidden:false},rewatch:true,
  startWatch:async()=>{watches++;return 1;},sessionRequest:()=>{},assertSession:()=>{},maybeReload:()=>{},laneCheck:()=>{},renderLive:()=>{},Date});
vm.runInContext(keepAlive,keep);await keep.keepAlive();assert.equal(watches,0);
keep.busy=0;await keep.keepAlive();assert.equal(watches,1);
console.log('Project transfer: background watch requests pause while the transfer lease is active');
