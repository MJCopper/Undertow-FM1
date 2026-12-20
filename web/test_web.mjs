// SPDX-License-Identifier: GPL-3.0-only
// Current editor protocol and library round trips. Hardware transport is covered by C tests.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';
import * as UndertowBinary from './fm1binary.js';
import { logicalImage, productOf } from './fm1pkg.js';
const html = readFileSync(new URL('./editor.html', import.meta.url), 'utf8');
assert.ok(!html.includes('data-tab="samples"'));
assert.ok(!html.includes('id="p-samples"'));
assert.ok(!html.includes('getUserMedia'));
assert.ok(!html.includes('data-tab="practice"'));
assert.ok(!html.includes('PracticeDevice'));
assert.ok(!html.includes('mountPractice'));
const tabInit = html.slice(html.indexOf('const TABS ='), html.indexOf('const hasTracks ='));
const initialTab = (hash, stored) => vm.runInNewContext(tabInit + '\n;tab',
  {UndertowBinary,location:{hash},localStorage:{getItem:()=>stored}});
assert.equal(initialTab('#samples',null),'sound');
assert.equal(initialTab('', 'samples'),'sound');
assert.equal(initialTab('#projects','samples'),'projects');
const proto = html.slice(html.indexOf('/*PROTO-BEGIN*/'), html.indexOf('/*PROTO-END*/'));
const E = vm.runInNewContext(proto + '\n;({makeMockDevice,Link,req,parse,CMD,paramKeys,libraryFile,readLibraryFile,readDeviceMenu,FM6,frame,unframe})',
  {UndertowBinary,setTimeout,clearTimeout,setInterval,clearInterval,console});
const mock = E.makeMockDevice();
const inp = [...mock.access.inputs.values()][0], out = [...mock.access.outputs.values()][0];
const link = new E.Link(d => out.send(d), {timeout:300});
inp.onmidimessage = e => link.receive(e.data);
const request = async r => link.request(r);
const read = async (cmd,r) => E.parse[cmd](await request(r));
const info = await read(E.CMD.INFO,E.req.info());
assert.equal(info.uiCaps & 17,0);
assert.equal(info.ntrk,6); assert.equal(info.practiceVersion,undefined); assert.equal(info.practice,undefined);
assert.equal(info.projectSlots,20);
const menu = await E.readDeviceMenu(request, info);
const usbLevel = menu.find(x => x.id === 10);
assert.deepEqual(Array.from(usbLevel.names), ['MASTER', 'FIXED', 'AUTO']);
assert.equal(usbLevel.value, 2);
for (const mode of [0, 1, 2]) {
  const result = await read(E.CMD.MENU_SET, E.req.menuSet(10, mode));
  assert.equal(result.value, mode);
}
const menuBox = {children: [], contains: () => false, replaceChildren(...items) { this.children = items; }};
const menuPanel = {};
const menuUi = vm.createContext({dev: {menu}, document: {activeElement: null},
  $: id => id === 'device-menu' ? menuPanel : menuBox,
  el: (tag, attrs, ...children) => ({tag, attrs, children, addEventListener() {}})});
vm.runInContext(html.slice(html.indexOf('function renderMenu()'), html.indexOf('/* (Undertow #27, @tradiuz) THEME CUSTOM')), menuUi);
const menuLabels = () => menuBox.children.filter(x => x.tag === 'label').map(x => x.children[0].attrs.text);
menuUi.renderMenu();
assert.ok(!menuLabels().includes('PLAYHEAD'));
menuUi.dev.menu = [{id: 19, tabName: 'DISPLAY', kind: 0, name: 'PLAYHEAD', min: 0, max: 1, value: 0, names: ['THEME', 'LINE']}];
menuUi.renderMenu();
assert.ok(menuLabels().includes('PLAYHEAD'));
await request(E.req.projName(1,19,'TWENTIETH'));
const projectNames=await read(E.CMD.PROJ_NAME,E.req.projName());
assert.equal(projectNames.slots.length,20);assert.equal(projectNames.slots[19].name,'TWENTIETH');
assert.equal((await read(E.CMD.PROJECT,E.req.project(2,19))).used,1);
await request(E.req.projName(2,19,'RENAMED T'));
assert.equal((await read(E.CMD.PROJ_NAME,E.req.projName())).slots[19].name,'RENAMED T');
assert.equal((await read(E.CMD.PROJECT,E.req.project(2,3))).used,0);
assert.equal(info.projectClear,true);
assert.deepEqual(Array.from(E.req.projName(3,19)[1]),[3,19]);
const currentBeforeClear=E.parse[E.CMD.DUMP](await request(E.req.dump()),info);
const cleared=await read(E.CMD.PROJ_NAME,E.req.projName(3,19));
assert.equal(cleared.rc,0);assert.equal(cleared.slots[19].used,false);assert.equal(cleared.cur,-1);
assert.equal(JSON.stringify(E.parse[E.CMD.DUMP](await request(E.req.dump()),info)),JSON.stringify(currentBeforeClear));
assert.equal((await read(E.CMD.PROJ_NAME,E.req.projName(3,19))).rc,1);
const desc = [];
for(let i=0;i<info.pcount;i++) { const d=await read(E.CMD.DESC,E.req.desc(0,i));assert.ok(d.label);desc.push(d); }
const before=await read(E.CMD.GET,E.req.get(0,info.pe0));
await request(E.req.set(0,info.pe0,10));
assert.equal((await read(E.CMD.GET,E.req.get(0,info.pe0))).value,10);
await request(E.req.set(0,info.pe0,before.value));
const dump=E.parse[E.CMD.DUMP](await request(E.req.dump()),info);
const ctx={keys:E.paramKeys(desc,info.pe0,info.pcount),engines:info.engines,pe0:info.pe0};
const patch={name:'Synthetic',engine:dump.engine,engineName:info.engines[dump.engine],p:dump.p,tags:[]};
const file=E.libraryFile('library',[patch],ctx);
assert.equal(file.format,'undertow-library');
const legacyLibrary=E.readLibraryFile({...file,format:'felucca-library'},ctx);
assert.equal(legacyLibrary.patches.length,1);
assert.equal(E.readLibraryFile({...patch,format:'felucca-patch',version:1},ctx).patches.length,1);
const loaded=E.readLibraryFile(JSON.parse(JSON.stringify(file)),ctx);
assert.equal(loaded.patches.length,1);assert.equal(JSON.stringify(loaded.patches[0].p),JSON.stringify(dump.p));
assert.throws(()=>E.readLibraryFile({...file,paramLabels:['OLD']},ctx),/Incompatible/);
const voice=E.FM6.init();assert.equal(JSON.stringify(E.FM6.unpack(E.FM6.pack(voice))),JSON.stringify(voice));
const firmwareVersion=readFileSync(new URL('../firmware/src/undertow.c',import.meta.url),'utf8').match(/^#define UNDERTOW_VERSION "v([^"]+)"/m)[1];
const pkg=readFileSync(new URL(`../build/undertow.${firmwareVersion}.fwsc`,import.meta.url));
assert.match(productOf(pkg),/^FM-1_/);assert.ok(logicalImage(pkg).length>0);
// Exercise the actual Clear button handler: cancel, failure, success and old firmware.
await request(E.req.projName(1,0,'KEEP ME'));
await request(E.req.projName(1,19,'CLEAR ME'));
const uiNames=await read(E.CMD.PROJ_NAME,E.req.projName());
const nodes=new Map(),node=id=>{if(!nodes.has(id))nodes.set(id,{dataset:{},value:'',classList:{toggle(){}},children:[],replaceChildren(){this.children=[];},append(...xs){this.children.push(...xs);}});return nodes.get(id);};
const messages=[],clearRequests=[];
const ui=vm.createContext({dev:{info,proj:uiNames,slotUsed:uiNames.slots.map(s=>s.used)},busy:0,
  $:node,el:(tag,attrs,...children)=>({tag,attrs,children}),renderBackup(){},renderProjectFiles(){},
  t:key=>key,confirm:()=>false,req:E.req,parse:E.parse,CMD:E.CMD,
  sessionRequest:async(d,r)=>{clearRequests.push(r);return request(r);},
  beginBusy:()=>{ui.busy++;return()=>ui.busy--;},sayK:(...a)=>messages.push(a),report:e=>messages.push(e.message)});
const uiCode=html.slice(html.indexOf('function setProj(d, p)'),html.indexOf('$("projname").addEventListener("input"'));
vm.runInContext(uiCode,ui);ui.renderSlots();
assert.equal(node('slots').children[19*6+5].attrs.disabled,false);
assert.equal(node('slots').children[3*6+5].attrs.disabled,true);
await ui.clearProject(19);assert.equal(clearRequests.length,0);
ui.confirm=()=>true;
const actualRequest=ui.sessionRequest;
const refused=await request(E.req.projName());refused[0]=3;refused[1]=2;
ui.sessionRequest=async()=>refused;
await ui.clearProject(19);assert.equal(ui.dev.proj.slots[19].used,true);assert.equal(ui.busy,0);
assert.equal(node('slots').children[19*6+5].attrs.disabled,false);
assert.ok(messages.includes('projectClearFailed'));
ui.sessionRequest=actualRequest;
await ui.clearProject(19);assert.equal(clearRequests.length,1);assert.equal(ui.dev.proj.slots[19].used,false);assert.equal(ui.busy,0);
assert.equal(ui.dev.proj.slots[0].used,true);
ui.dev.info={...info,projectClear:false};ui.renderSlots();
assert.equal(node('slots').children[5].attrs.disabled,true);
await ui.clearProject(0);assert.equal(clearRequests.length,1);
console.log('Web project Clear: confirmation, failure recovery, selected slot refresh and firmware capability gating passed');


console.log('Web: current INFO, parameter descriptors, wide IDs, library and FM6 round trips, incompatible layouts and firmware package passed');




// The FM-1 mock reports no sample storage and refuses old upload commands.
const sampleInfo=await read(E.CMD.SMP_INFO,E.req.smpInfo());
assert.equal(sampleInfo.nslots,0);assert.equal(sampleInfo.slotKiB,0);
assert.equal((await read(E.CMD.SMP_BEGIN,E.req.smpBegin(0))).rc,5);
assert.equal((await read(E.CMD.SMP_WRITE,E.req.smpWrite(0,512,new Uint8Array([0])))).rc,5);
assert.equal((await read(E.CMD.SMP_END,E.req.smpEnd(0,new Uint8Array([0])))).rc,5);
assert.equal((await read(E.CMD.SMP_ERASE,E.req.smpErase(0))).rc,5);
console.log('Web editor: sample tab removed and FM-1 mock rejects sample uploads');

const {storeSectors,restoreSectors}=await import('./emu/worklet.js');
const nor=new Uint8Array(1048576).fill(255);nor[0x93000]=42;nor[0x97000]=43;nor[0xfcf00]=85;nor[0xfdf00]=85;
const sectors=storeSectors(nor),rehydrated=new Uint8Array(nor.length).fill(255);restoreSectors(rehydrated,sectors);
assert.equal(rehydrated[0x93000],255);assert.equal(rehydrated[0x97000],43);assert.equal(rehydrated[0xfcf00],85);assert.equal(rehydrated[0xfdf00],85);
restoreSectors(rehydrated,{'598016':new Uint8Array(4096)});assert.equal(rehydrated[0x92000],255);
console.log('Web persistent flash: projects and mirrored owners survive rehydration; application writes refused');
link.close();process.exit(0);
