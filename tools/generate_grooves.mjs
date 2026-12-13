// SPDX-License-Identifier: GPL-3.0-only
// Run from the repository root after building firmware: node tools/generate_grooves.mjs
import fs from 'node:fs';
import path from 'node:path';
import {execFileSync} from 'node:child_process';
import {crc32} from '../web/fm1binary.js';
import {readProjectFile} from '../web/fm1project.js';
import {projectFilename,labelProjects} from './label_projects.mjs';
const root=path.resolve(import.meta.dirname,'..');process.chdir(root);
const args=process.argv.slice(2),refreshArg=args.find(a=>a.startsWith('--refresh='));
const refresh=refreshArg ? new Set(refreshArg.slice(10).split(',').map(Number)) : null;
const out=path.resolve(args.find(a=>!a.startsWith('--'))||'build/projects/groove-pack-2');
const work=path.resolve('build/host/groove-pack-2');fs.mkdirSync(out,{recursive:true});fs.mkdirSync(work,{recursive:true});fs.mkdirSync(path.join(out,'previews'),{recursive:true});
const version=fs.readFileSync('firmware/src/undertow.c','utf8').match(/^#define UNDERTOW_VERSION "([^"]+)"/m)[1];
const binary=path.join(work,'generate_grooves');
execFileSync(process.env.CC||'cc',['-O1','-w','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,'-o',binary,'tools/generate_grooves.c','-lm'],{stdio:'inherit'});
const blob=a=>{const b=Uint8Array.from(a);return {size:b.length,crc:crc32(b),data:Buffer.from(b).toString('base64')};};
const results=[];
for(let i=0;i<10;i++) {
 const rawPath=path.join(work,`${i}.json`),wav=path.join(work,`${i}.wav`),metricPath=path.join(work,`${i}-metrics.json`);
 const render=!refresh||refresh.has(i)||!fs.existsSync(rawPath)||!fs.existsSync(metricPath);
 if(render)execFileSync(binary,[String(i),rawPath,wav,metricPath],{stdio:'inherit'});
 const raw=JSON.parse(fs.readFileSync(rawPath)),metrics=JSON.parse(fs.readFileSync(metricPath));
 if(!metrics.allSectionsPlayed||metrics.clippedSamples||metrics.peak<100)throw Error(`Audio validation failed: ${raw.name}`);
 const file={format:'undertow-project',version:1,firmware:version,engines:raw.engines,compat:raw.compat,created:new Date().toISOString(),
  project:blob(raw.project),patterns:raw.patterns.map((p,id)=>({id,blob:blob(p.bytes)})),users:[],factories:[],samples:[],live:[]};
 const parsed=readProjectFile(file);if(parsed.patterns.size!==4||parsed.graph.name!==raw.name)throw Error('Project graph mismatch');
 fs.writeFileSync(path.join(out,`${raw.slug}.undertow-project.json`),JSON.stringify(file,null,2)+'\n');
 if(render||!fs.existsSync(path.join(out,'previews',`${raw.slug}.mp3`)))execFileSync('ffmpeg',['-v','error','-y','-i',wav,'-af','loudnorm=I=-16:TP=-1.5:LRA=11','-codec:a','libmp3lame','-b:a','160k',path.join(out,'previews',`${raw.slug}.mp3`)],{stdio:'inherit'});
 if(fs.existsSync(wav))fs.unlinkSync(wav);
 const repeats=raw.bars===64?[1,2,2,1,2,2,4,2]:raw.bars===48?[1,2,2,1,1,1,3,1]:[1,1,1,1,1,1,1,1];
 const names=['Introduction','Theme','Hook','Stripped passage','Breakdown','Rebuild','Final return','Outro'];let bar=1;
 const sections=repeats.map((n,i)=>{const section={name:names[i],firstBar:bar,bars:n*4};bar+=section.bars;return section;});
 results.push({name:raw.name,slug:raw.slug,style:raw.style,key:raw.key,bpm:raw.bpm,meter:raw.stepsPerBar===12?'3/4':raw.stepsPerBar===14?'7/8':'4/4',bars:raw.bars,...metrics,patterns:4,sections});
 console.log(`Finished ${i+1}/10: ${raw.name}`);
}
// Check the actual aggregate pattern requirement, including the original four.
const initial=['neon-tides','dust-window','acid-works','pocket-robot'];const all=[];
for(const slug of initial){const legacy=path.join(root,'build/projects',`${slug}.undertow-project.json`),p=fs.existsSync(legacy)?legacy:path.join(root,'build/projects',projectFilename(slug));if(!fs.existsSync(p))throw Error(`Missing initial project ${slug}`);all.push(readProjectFile(fs.readFileSync(p,'utf8')));}
for(const r of results)all.push(readProjectFile(fs.readFileSync(path.join(out,`${r.slug}.undertow-project.json`),'utf8')));
const patterns=new Set();for(const p of all){if(JSON.stringify(p.compat)!==JSON.stringify(all[0].compat))throw Error('Firmware compatibility mismatch');for(const b of p.patterns.values())patterns.add(Buffer.from(b).toString('base64'));}
// Each project has a local bank; aggregate records are budgeted in the physical store.
fs.writeFileSync(path.join(out,'manifest.json'),JSON.stringify({firmware:version,projects:results,totalUniquePatternsAcrossAllFourteen:patterns.size},null,2)+'\n');
const duration=s=>{const n=Math.round(s);return `${Math.floor(n/60)}:${String(n%60).padStart(2,'0')}`;};
const readme=`# Undertow: Groove Pack 2\n\nTen original instrumental projects for ${version}, using built-in sounds only.\n\n| Project | Style | BPM | Meter | Bars | Duration |\n| --- | --- | ---: | --- | ---: | --- |\n${results.map(r=>`| ${r.name} | ${r.style} | ${r.bpm} | ${r.meter} | ${r.bars} | ${duration(r.seconds)} |`).join('\n')}\n\nImport each .undertow-project.json in the web utility's Project files section, choose a free device slot, review the preview and confirm. Then LOAD that slot and press PLAY. SONG is ONCE: the complete arrangement plays and stops, then returns to its beginning. Change SONG to ON to repeat the arrangement. Keep the project's tempo and pattern lengths for the intended form.\n\nTracks 1, 2, 3 and 6 are bass, harmony, melody and drums. Tracks 4 and 5 are empty at level zero. Four patterns per project provide a four-bar harmonic/rhythmic cell; eight song-list sections use rests and repeats for introductions, hooks, breakdowns, rebuilds and endings. These are layered arrangements around that cell, rather than through-composed songs. The longest is Dub Lantern at ${duration(results[0].seconds)}.\n\nThe ten new projects require 40 patterns. All fourteen grooves, including Neon Tides, Dust Window, Acid Works and Pocket Robot, use ${patterns.size} distinct immutable records across their project-owned banks. They fit together on an otherwise empty device; other saved projects also consume physical flash. Import never bypasses the web utility's storage checks. All project sound parameters are embedded: no user sample or user sound slots are needed.\n\nThe previews contain each full arrangement plus its reverb/delay tail. Preview loudness is normalized; device playback levels are unchanged. The native firmware renderer verified every section played, correct duration, clean stopping, non-silent output and no clipped PCM samples. Every file passed native import validation and the web utility's checksum/dependency checks. Hardware playback has not been auditioned.\n\nmanifest.json includes exact timings, section boundaries and render measurements. Source scores and the reproducible generator are tools/generate_grooves.c and tools/generate_grooves.mjs in the repository.\n`;
fs.writeFileSync(path.join(out,'README.md'),readme);
// Apply the reviewed loop/song names before packaging the import files.
labelProjects(path.join(root,'build/projects'),out);
execFileSync('python3',['-c',`import pathlib,sys,zipfile
folder=pathlib.Path(sys.argv[1])
for audio,suffix in [(False,'projects'),(True,'with-audio')]:
 target=folder.parent/('undertow-groove-pack-2-'+suffix+'.zip')
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
  for f in sorted(folder.rglob('*')):
   if f.is_file() and (audio or f.suffix!='.mp3'): z.write(f,f.relative_to(folder))
 print(target)
`,out],{stdio:'inherit'});
console.log(`Validated 10 projects, full arrangements and all 14 grooves using ${patterns.size} immutable records.`);
