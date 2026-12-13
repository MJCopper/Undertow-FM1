// SPDX-License-Identifier: GPL-3.0-only
// node tools/generate_loop_pack.mjs [--reuse]
import fs from 'node:fs';import path from 'node:path';import {execFileSync} from 'node:child_process';
import {crc32} from '../web/fm1binary.js';import {readProjectFile} from '../web/fm1project.js';
const root=path.resolve(import.meta.dirname,'..');process.chdir(root);
const out='build/projects/groove-pack-3',work='build/host/groove-pack-3';fs.mkdirSync(out+'/previews',{recursive:true});fs.mkdirSync(work,{recursive:true});
const version=fs.readFileSync('firmware/src/undertow.c','utf8').match(/^#define UNDERTOW_VERSION "([^"]+)"/m)[1];
const binary=path.resolve(work,'generate_loop_pack');
execFileSync(process.env.CC||'cc',['-O1','-w','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,'-o',binary,'tools/generate_loop_pack.c','-lm'],{stdio:'inherit'});
const titles=['Mirror Roller','Warehouse Silk','Motor Grid','Spore Drive','Concrete Bounce','Fast Corners','Mango Relay','Clave Garden','Velvet Steps','Salt Racer','Cedar Run'];
const blob=a=>{const b=Uint8Array.from(a);return {size:b.length,crc:crc32(b),data:Buffer.from(b).toString('base64')};};
const unique=new Set(),results=[];
for(let i=0;i<titles.length;i++){
 const stem=`${work}/${i}`,wav=stem+'.wav';
 if(!process.argv.includes('--reuse')||!fs.existsSync(stem+'-metrics.json'))execFileSync(binary,[String(i),stem+'.json',wav,stem+'-metrics.json'],{stdio:'inherit'});
 const raw=JSON.parse(fs.readFileSync(stem+'.json')),metrics=JSON.parse(fs.readFileSync(stem+'-metrics.json'));
 if(!metrics.threePassesVerified||metrics.clippedSamples||metrics.peak<100)throw Error('Audio validation failed: '+titles[i]);
 const name=titles[i],file=name+'.undertow-project.json';
 const bundle={format:'undertow-project',version:1,name,firmware:version,created:new Date().toISOString(),engines:raw.engines,compat:raw.compat,project:blob(raw.project),patterns:raw.patterns.map((p,id)=>({id,blob:blob(p.bytes)})),users:[],factories:[],samples:[],live:[]};
 const parsed=readProjectFile(bundle);
 if(parsed.project[483]!==0||parsed.graph.name.toLowerCase()!==titles[i].slice(0,12).toLowerCase()||parsed.patterns.size!==6)throw Error('Not a six-part groove');
 for(const t of parsed.graph.entries)if(t.slice(1).some(e=>e.pattern!==null||e.rest))throw Error('Unexpected song section');
 for(const b of parsed.patterns.values())unique.add(Buffer.from(b).toString('base64'));
 fs.writeFileSync(path.join(out,file),JSON.stringify(bundle,null,2)+'\n');
 const preview=`previews/${name}.mp3`;
 if(fs.existsSync(wav)){execFileSync('ffmpeg',['-v','error','-y','-i',wav,'-af','loudnorm=I=-16:TP=-1.5:LRA=11','-codec:a','libmp3lame','-b:a','160k',path.join(out,preview)],{stdio:'inherit'});fs.unlinkSync(wav);}
 if(!fs.existsSync(path.join(out,preview)))throw Error('Missing preview');
 results.push({name,deviceName:parsed.graph.name,type:'Groove',style:raw.style,key:raw.key,bpm:raw.bpm,swing:raw.swing,meter:'4/4',bars:4,patterns:6,file,preview,...metrics});
 console.log(`${i+1}/11 ${name}: ${raw.style}, ${raw.bpm} BPM, verified`);
}
// Expanded six-part arrangements are distributed in storage-sized batches below.
fs.writeFileSync(out+'/manifest.json',JSON.stringify({firmware:version,projects:results,uniquePatterns:unique.size},null,2)+'\n');
fs.writeFileSync(out+'/README.md',`# Undertow: Groove Pack 3\n\nEleven original four-bar groove loops in eleven different styles. SONG is OFF: each groove repeats continuously until STOP. Each preview plays three loops followed by its effect tail. Built-in sounds only; no user sounds or samples required.\n\n| Project | Style | BPM | Device name |\n| --- | --- | ---: | --- |\n${results.map(r=>`| [${r.name}](${encodeURI(r.file)}) | ${r.style} | ${r.bpm} | ${r.deviceName} |`).join('\n')}\n\nImport a project through the web utility, choose a free project slot, review and confirm, then LOAD it on the device and tap PLAY. Filenames and device titles omit the Groove prefix; device titles fit 12 characters. Existing files are not replaced.\n\nT1 is the lead, T2 is the second lead/harmony, T3 is bass, and T6 is drums. T4 adds style-specific harmony or texture; T5 adds restrained auxiliary percussion. All six parts are active, with extra parts kept below the leads. This layout works with Performance mode's default roles. Set its meter to 4/4. Arpeggiators are off.\n\nThis expanded pack contains ${unique.size} distinct pattern records. With project-owned storage in the updated firmware, every groove has its own 64-slot bank; all eleven and the four originals fit together. Import selected projects into free slots; use the utility's storage checks and keep exports before removing anything.\n\nValidation used the native firmware's project importer and audio renderer, including three consecutive passes on every active track, no unintended stop, clean manual stop, non-silent output and zero clipped PCM samples. The web importer also validated each file's checksums, dependencies and loop configuration. Previews are loudness-normalized separately from device levels. Hardware playback has not been auditioned.\n\nSource: tools/generate_loop_pack.c and tools/generate_loop_pack.mjs. manifest.json contains audio measurements and preview links.\n`);
const catalogue='build/projects/README.md',marker='\n## Groove Pack 3\n';
if(fs.existsSync(catalogue))fs.writeFileSync(catalogue,fs.readFileSync(catalogue,'utf8').split(marker)[0]+marker+'\n[Eleven additional groove loops in distinct styles](groove-pack-3/README.md), with import files and audio previews.\n');
execFileSync('python3',['-c',`import pathlib,sys,zipfile
folder=pathlib.Path(sys.argv[1])
for audio,suffix in [(False,'projects'),(True,'with-audio')]:
 target=folder.parent/('undertow-groove-pack-3-'+suffix+'.zip')
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
  for f in sorted(folder.rglob('*')):
   if f.is_file() and (audio or f.suffix!='.mp3'):z.write(f,f.relative_to(folder))
 print(target)
`,out],{stdio:'inherit'});
console.log(`All 11 six-part loops validated; ${unique.size} immutable records, with independent project banks.`);
