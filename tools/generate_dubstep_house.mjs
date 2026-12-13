// SPDX-License-Identifier: GPL-3.0-only
// Five new eight-bar projects; validate only these scores, plus a storage-only 20-slot check.
import fs from 'node:fs';import path from 'node:path';import {execFileSync} from 'node:child_process';
import {crc32} from '../web/fm1binary.js';import {readProjectFile} from '../web/fm1project.js';
import {setLevels} from './refresh_groove_projects.mjs';
process.chdir(path.resolve(import.meta.dirname,'..'));
const out='build/projects/dubstep-house-5',work='build/host/dubstep-house-5';fs.mkdirSync(out+'/previews',{recursive:true});fs.mkdirSync(work,{recursive:true});
const version=fs.readFileSync('firmware/src/undertow.c','utf8').match(/^#define UNDERTOW_VERSION "([^"]+)"/m)[1];
const names=['Sub Circuit','Chrome Teeth','Glass Orbit','After Hours','Jack Lantern'];
const compile=(source,target,extra=[])=>execFileSync(process.env.CC||'cc',['-O1','-w','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,...extra,'-o',target,source,'-lm'],{stdio:'inherit'});
const generator=path.resolve(work,'generate'),fallback=path.resolve(work,'perform-8'),worker=path.resolve(work,'perform-16'),owned=path.resolve(work,'owned');
compile('tools/generate_dubstep_house.c',generator);compile('tests/groove_performance_test.c',fallback);compile('tests/groove_performance_test.c',worker,['-DGROOVE_TWO_CORE=1']);compile('tests/project_owned_test.c',owned);
const blob=a=>{const b=Uint8Array.from(a);return {size:b.length,crc:crc32(b),data:Buffer.from(b).toString('base64')};};
const input=(parsed)=>{const data=[Buffer.from(parsed.project),Buffer.from([parsed.patterns.size])];for(const [id,b]of parsed.patterns)data.push(Buffer.from([id]),Buffer.from(b));return Buffer.concat(data);};
const mp3=(wav,destination)=>execFileSync('ffmpeg',['-v','error','-y','-i',wav,'-af','loudnorm=I=-16:TP=-1.5:LRA=11','-codec:a','libmp3lame','-b:a','160k',destination],{stdio:'inherit'});
const results=[],unique=new Set();
for(const [i,name]of names.entries()){
 const stem=path.resolve(work,String(i));execFileSync(generator,[String(i),stem+'.raw.json',stem+'.wav',stem+'.loop.json'],{stdio:'inherit'});
 const raw=JSON.parse(fs.readFileSync(stem+'.raw.json')),loop=JSON.parse(fs.readFileSync(stem+'.loop.json'));
 if(!loop.threePassesVerified||loop.clippedSamples||loop.peak<100)throw Error('Loop render failed: '+name);
 const bundle={format:'undertow-project',version:1,name,firmware:version,created:new Date().toISOString(),engines:raw.engines,compat:raw.compat,project:blob(raw.project),patterns:raw.patterns.map((p,id)=>({id,blob:blob(p.bytes)})),users:[],factories:[],samples:[],live:[],trackLayout:'performance-v2'};
 setLevels(bundle,[104,104,104,100,100,104],name);const parsed=readProjectFile(bundle);
 if(parsed.patterns.size!==12||parsed.project[483]!==0||parsed.live.length)throw Error('Invalid loop format');
 for(const b of parsed.patterns.values())unique.add(Buffer.from(b).toString('base64'));
 const file=name+'.undertow-project.json';fs.writeFileSync(path.join(out,file),JSON.stringify(bundle,null,2)+'\n');fs.writeFileSync(stem+'.input',input(parsed));
 const loopPreview=`previews/${name} - Loop.mp3`,performancePreview=`previews/${name} - Performance.mp3`;
 mp3(stem+'.wav',path.join(out,loopPreview));fs.unlinkSync(stem+'.wav');
 execFileSync(fallback,[stem+'.input',stem+'.wav',stem+'.8.json'],{stdio:'inherit'});fs.unlinkSync(stem+'.wav');
 execFileSync(worker,[stem+'.input',stem+'.wav',stem+'.16.json'],{stdio:'inherit'});mp3(stem+'.wav',path.join(out,performancePreview));fs.unlinkSync(stem+'.wav');
 const m8=JSON.parse(fs.readFileSync(stem+'.8.json')),m16=JSON.parse(fs.readFileSync(stem+'.16.json'));
 if(!m8.passed||!m16.passed||m8.clippedSamples||m16.clippedSamples)throw Error('Performance audit failed: '+name);
 results.push({name,deviceName:parsed.graph.name,style:raw.style,key:raw.key,bpm:raw.bpm,swing:raw.swing,bars:8,meter:'4/4',patterns:12,file,loopPreview,performancePreview,trackLevels:bundle.trackLevels,trackRoles:['Lead A','Lead B / harmony','Bass','Texture / counterline','Auxiliary percussion','Main drum kit'],loop,fallback:m8,worker:m16});
 console.log(`${i+1}/5 ${name}: ${raw.style}, ${raw.bpm} BPM, loop + Performance PASS`);
}
// Prove all 20 slots with the existing 15, without rerendering their Performance auditions.
const old=JSON.parse(fs.readFileSync('build/projects/manifest.json')).projects;
if(old.length!==15)throw Error('Expected the existing fifteen-project collection');
const all=[...old.map(p=>readProjectFile(fs.readFileSync(path.join('build/projects',p.file),'utf8'))),...results.map(p=>readProjectFile(fs.readFileSync(path.join(out,p.file),'utf8')))];
const library=[Buffer.from([all.length])];const allRecords=new Set();
for(const p of all){library.push(input(p));for(const b of p.patterns.values())allRecords.add(Buffer.from(b).toString('base64'));}
fs.writeFileSync(work+'/all20.input',Buffer.concat(library));execFileSync(owned,[work+'/all20.input'],{stdio:'inherit'});
fs.writeFileSync(out+'/manifest.json',JSON.stringify({firmware:version,projects:results,uniquePatterns:unique.size,all20SlotsVerified:true,combinedPhysicalRecords:allRecords.size,projectCapacity:20},null,2)+'\n');
fs.writeFileSync(out+'/README.md',`# Dubstep & House: five new Performance grooves\n\nFive original eight-bar loops. Built-in sounds only, SONG OFF, all arpeggiators OFF. Each groove uses two chained four-bar patterns per track, with a second-half turn and phrase-end fill. These are loops to perform with, rather than fixed songs.\n\n| Project | Style | BPM | Key |\n| --- | --- | ---: | --- |\n${results.map(p=>`| [${p.name}](${encodeURI(p.file)}) | ${p.style} | ${p.bpm} | ${p.key} |`).join('\n')}\n\nImport an individual undertow-project.json with the current web utility into a free slot, then LOAD it. Hold PLAY for Performance and use INTRO. Default meter and roles work: T1/T2 leads, T3 bass, T4 support, T5 auxiliary percussion, T6 main drums. Main parts use -4 dB track level; T4/T5 use -6 dB. All six parts are active.\n\nThe projects ZIP contains all five import files. The audio ZIP also includes a three-loop audition and a full Performance audition for each project. Previews are separately loudness-normalized; project levels are unchanged. Performance auditions cover eight-bar INTRO, BUILD/DROP, FILL, BREAK, LOCK, variations, latched mute fades, RESTORE and OUTRO with effect tail.\n\nValidation: web parser/checksums, native device import, three normal passes per part, eight-voice and sixteen-voice Performance renders, protected kick/snare, unchanged source/project data, bounded voices, clean stop/restart and zero clipped samples. All five plus the existing fifteen were imported together into 20 simulated slots, rebooted, loaded, briefly played and independently exported (${allRecords.size} distinct physical pattern records). The existing fifteen musical auditions were not rerendered. Device timing and listening still require hardware audition.\n\nReproduce: node tools/generate_dubstep_house.mjs.\n`);
execFileSync('python3',['-c',`from pathlib import Path
import zipfile
folder=Path('${out}')
for audio,suffix in [(False,'projects'),(True,'with-audio')]:
 target=folder.parent/('undertow-dubstep-house-5-'+suffix+'.zip')
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
  for f in sorted(folder.rglob('*')):
   if f.is_file() and (audio or f.suffix!='.mp3'): z.write(f,f.relative_to(folder))
 print(target)
`],{stdio:'inherit'});
const catalogue='build/projects/README.md',link='[Five new Dubstep and House grooves](dubstep-house-5/README.md)';
if(fs.existsSync(catalogue)&&!fs.readFileSync(catalogue,'utf8').includes(link))fs.appendFileSync(catalogue,'\n## Dubstep and House\n\n'+link+' — eight-bar chains, import files and audio previews. All twenty projects can coexist.\n');
console.log('All five new projects and the combined 20-slot library passed.');
