// SPDX-License-Identifier: GPL-3.0-only
// Classify the generated projects without changing their musical content.
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {execFileSync} from 'node:child_process';
import {crc32} from '../web/fm1binary.js';
import {readProjectFile} from '../web/fm1project.js';
export const projectLabels=[
 ['neon-tides','Groove','Neon Tides','Neo'],['dust-window','Groove','Dust Window','Dst'],
 ['acid-works','Groove','Acid Works','Acd'],['pocket-robot','Groove','Pocket Robot','Pkt'],
 ['dub-lantern','Song','Dub Lantern','DubLn'],['rain-circuit','Song','Rain Circuit','RainC'],
 ['night-bus','Song','Night Bus','NtBus'],['glass-alley','Song','Glass Alley','Glass'],
 ['market-sun','Song','Market Sun','MktSn'],['copper-coast','Song','Copper Coast','CopCo'],
 ['iron-weather','Song','Iron Weather','IronW'],['orbit-waltz','Song','Orbit Waltz','Orbit'],
 ['seven-stones','Song','Seven Stones','Seven'],['pixel-harbor','Song','Pixel Harbor','Pixel'],
];
export const projectFilename=slug=>{const [,kind,title]=projectLabels.find(p=>p[0]===slug);return `${kind==='Groove'?title:kind+' - '+title}.undertow-project.json`;};
export function labelProjects(root=path.resolve(import.meta.dirname,'../build/projects'),pack=path.join(root,'groove-pack-2')) {
 const rows=[];
 for(const [slug,kind,title,short] of projectLabels){
  const dir=kind==='Groove'?root:pack;
  const target=path.join(dir,projectFilename(slug)),old=path.join(dir,`${slug}.undertow-project.json`);
  const source=fs.existsSync(old)?old:target;
  const file=JSON.parse(fs.readFileSync(source,'utf8')),before=readProjectFile(file);
  const mode=before.project[483],counts=before.graph.entries.map(t=>t.filter(e=>e.pattern!==null||e.rest).length);
  if(kind==='Groove'?(mode!==0||counts.some(n=>n>1)):(mode!==2||!counts.some(n=>n===8)))throw Error(`Arrangement classification changed: ${slug}`);
  const name=kind==='Groove'?title.slice(0,12):`${kind} - ${short}`;if(name.length>12)throw Error('Device name too long');
  const bytes=Uint8Array.from(before.project);bytes.fill(0,3056,3068);bytes.set(Buffer.from(name,'ascii'),3056);
  let sum=2166136261;for(const b of bytes.subarray(0,3068))sum=Math.imul(sum^b,16777619)>>>0;
  new DataView(bytes.buffer).setUint32(3068,sum,true);
  file.name=kind==='Groove'?title:`${kind} - ${title}`;
  file.project={size:bytes.length,crc:crc32(bytes),data:Buffer.from(bytes).toString('base64')};
  const after=readProjectFile(file);
  if(after.graph.name!==name||!Buffer.from(before.project.subarray(0,3056)).equals(Buffer.from(after.project.subarray(0,3056))))throw Error(`Musical data changed: ${slug}`);
  fs.writeFileSync(target,JSON.stringify(file,null,2)+'\n');if(source!==target)fs.unlinkSync(source);
  rows.push({slug,type:kind,name:file.name,deviceName:name,file:path.relative(root,target)});
 }
 const manifestPath=path.join(pack,'manifest.json');
 const manifest=JSON.parse(fs.readFileSync(manifestPath,'utf8'));
 for(const p of manifest.projects){const row=rows.find(r=>r.slug===p.slug);Object.assign(p,{name:row.name,type:row.type,deviceName:row.deviceName,file:path.basename(row.file)});}
 fs.writeFileSync(manifestPath,JSON.stringify(manifest,null,2)+'\n');
 const readmePath=path.join(pack,'README.md');let text=fs.readFileSync(readmePath,'utf8');
 for(const [,kind,title] of projectLabels)text=text.replaceAll(title.toUpperCase(),`${kind} - ${title}`);
 fs.writeFileSync(readmePath,text);
 fs.writeFileSync(path.join(root,'README.md'),`# Undertow project catalogue\n\nGrooves loop a single current entry per track (SONG OFF). Songs contain eight arranged sections with introductions, breakdowns, returns and endings (SONG ONCE). These songs develop repeating musical cells; they are complete playback arrangements.\n\nFiles use full names. Device names have a 12-character limit, so their titles are abbreviated while retaining the requested prefix. Musical data, playback mode and audio previews are unchanged. Existing copies on a device must be reimported to acquire these names.\n\n| Project | Device name | Import file |\n| --- | --- | --- |\n${rows.map(r=>`| ${r.name} | ${r.deviceName} | [Import](${encodeURI(r.file)}) |`).join('\n')}\n`);
 if(fs.existsSync(path.join(root,'groove-pack-3/README.md')))fs.appendFileSync(path.join(root,'README.md'),'\n## Groove Pack 3\n\n[Eleven additional groove loops in distinct styles](groove-pack-3/README.md), with import files and audio previews.\n');
 console.log(`Reviewed and labelled ${rows.length} projects: 4 Grooves, 10 Songs; names and checksums validated; musical bytes unchanged.`);
}
if(process.argv[1]&&path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
 labelProjects();
 if(!process.argv.includes('--no-archives'))execFileSync('python3',['-c',`import pathlib,zipfile
folder=pathlib.Path('build/projects/groove-pack-2')
for audio,suffix in [(False,'projects'),(True,'with-audio')]:
 with zipfile.ZipFile(folder.parent/('undertow-groove-pack-2-'+suffix+'.zip'),'w',zipfile.ZIP_DEFLATED) as z:
  for f in sorted(folder.rglob('*')):
   if f.is_file() and (audio or f.suffix!='.mp3'): z.write(f,f.relative_to(folder))
`],{stdio:'inherit'});
}
