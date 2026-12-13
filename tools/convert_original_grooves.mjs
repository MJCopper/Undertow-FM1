// SPDX-License-Identifier: GPL-3.0-only
// Refresh the original four, preserving scores and moving complete musical parts.
import fs from 'node:fs';import path from 'node:path';import {execFileSync} from 'node:child_process';
import {readProjectFile} from '../web/fm1project.js';import {crc32} from '../web/fm1binary.js';
const root=path.resolve(import.meta.dirname,'..');process.chdir(root);
const work='build/host/original-grooves',out='build/projects/original-grooves-current';
fs.mkdirSync(work,{recursive:true});fs.mkdirSync(out+'/previews',{recursive:true});
const version=fs.readFileSync('firmware/src/undertow.c','utf8').match(/^#define UNDERTOW_VERSION "([^"]+)"/m)[1];
const binary=path.resolve(work,'convert_original_grooves');
execFileSync(process.env.CC||'cc',['-O1','-w','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,'-o',binary,'tools/convert_original_grooves.c','-lm'],{stdio:'inherit'});
const items=[['neon-tides','Neon Tides','Synthwave'],['dust-window','Dust Window','Lo-fi hip hop'],['acid-works','Acid Works','Acid techno'],['pocket-robot','Pocket Robot','Electro funk']];
const mapping=[2,3,0,1,4,5],results=[];
const blob=a=>{const b=Uint8Array.from(a);return {size:b.length,crc:crc32(b),data:Buffer.from(b).toString('base64')};};
for(const [slug,title,style] of items){
 const name=title,file=name+'.undertow-project.json',current='build/projects/'+file,source=`${work}/${slug}.source.json`;
 // Keep the input generation stable so rerunning never applies the permutation twice.
 if(!fs.existsSync(source))fs.copyFileSync(current,source);
 const bundle=JSON.parse(fs.readFileSync(source,'utf8')),before=readProjectFile(bundle);
 if(before.live.length||before.users.size||before.factories.size||before.patterns.size!==6)throw Error('Unexpected original dependencies');
 const data=[Buffer.from(before.project),Buffer.from([before.patterns.size])];for(const [id,b] of before.patterns)data.push(Buffer.from([id]),Buffer.from(b));
 const stem=`${work}/${slug}`;fs.writeFileSync(stem+'.input',Buffer.concat(data));
 execFileSync(binary,[stem+'.input',stem+'.current.json',stem+'.wav',stem+'-metrics.json',title],{stdio:'inherit'});
 const raw=JSON.parse(fs.readFileSync(stem+'.current.json')),metrics=JSON.parse(fs.readFileSync(stem+'-metrics.json'));
 const next={...bundle,name,firmware:version,created:new Date().toISOString(),trackLayout:'performance-v1',compat:raw.compat,project:blob(raw.project)};
 const after=readProjectFile(next);
 if(after.project[483]!==0||!metrics.threePassesVerified||metrics.clippedSamples)throw Error('Loop validation failed');
 for(let k=0;k<6;k++)if(JSON.stringify(after.graph.entries[k].map(({at,...e})=>e))!==JSON.stringify(before.graph.entries[mapping[k]].map(({at,...e})=>e)))throw Error('Pattern associations changed');
 for(const [id,b] of before.patterns)if(!Buffer.from(b).equals(Buffer.from(after.patterns.get(id))))throw Error('Musical score changed');
 if(JSON.stringify(raw.compat)!==JSON.stringify(before.compat))throw Error('Original compatibility needs explicit migration');
 const json=JSON.stringify(next,null,2)+'\n';fs.writeFileSync(path.join(out,file),json);fs.writeFileSync(current,json);
 const preview=`previews/${name}.mp3`;execFileSync('ffmpeg',['-v','error','-y','-i',stem+'.wav','-af','loudnorm=I=-16:TP=-1.5:LRA=11','-codec:a','libmp3lame','-b:a','160k',path.join(out,preview)],{stdio:'inherit'});
 fs.copyFileSync(stem+'.wav',`build/projects/${slug}-preview.wav`);fs.unlinkSync(stem+'.wav');
 results.push({name,style,file,preview,deviceName:after.graph.name,trackLayout:['Lead','Second lead','Bass','Pad / chords','Extra percussion','Main drums'],oldTracksInNewOrder:mapping.map(k=>k+1),patterns:6,sourceProjectCRC:bundle.project.crc,currentProjectCRC:next.project.crc,...metrics});
 console.log('Converted and validated '+name);
}
fs.writeFileSync(out+'/manifest.json',JSON.stringify({firmware:version,format:'SKF5',projects:results,patterns:24},null,2)+'\n');
fs.writeFileSync(out+'/README.md',`# Original grooves: current format and Performance layout\n\nThe original Neon Tides, Dust Window, Acid Works and Pocket Robot have been re-encoded and validated with the current firmware's SKF5 importer. All six parts, note patterns, velocities, timing, synthesis parameters, arpeggio patterns and per-track kits are preserved. SONG remains OFF for continuous looping. Main tracks use -4 dB and supporting tracks -6 dB.\n\n| New track | Part | Original track |\n| --- | --- | --- |\n| T1 | Lead | T3 |\n| T2 | Second lead | T4 |\n| T3 | Bass | T1 |\n| T4 | Pad / chords | T2 |\n| T5 | Extra percussion | T5 |\n| T6 | Main drums | T6 |\n\nThis matches Performance mode's default lead and drum roles while retaining the original pads and second percussion track. Scene track assignments and any ducking/chord-follow references move with their parts. The full names appear in filenames; device names use up to twelve characters of the title without a prefix.\n\nImport through the web utility into your chosen project slots, then LOAD the new copies. Already-saved device copies will not update automatically. These four projects own six patterns each, using 24 distinct immutable records. Their note records are unchanged; identical physical data can be reused without sharing edits between projects.\n\nEach project passed native import validation and three consecutive playback passes with no clipped PCM samples. The web importer validated checksums and pattern associations; every musical pattern was compared byte-for-byte with the original. Previews were re-rendered after the track moves. Hardware playback has not been auditioned.\n\n${results.map(r=>`- [${r.name}](${encodeURI(r.file)}) — [Preview](${encodeURI(r.preview)})`).join('\n')}\n`);
const catalogue='build/projects/README.md',notice='[Original four: updated Performance layout and downloads](original-grooves-current/README.md).';
if(fs.existsSync(catalogue)&&!fs.readFileSync(catalogue,'utf8').includes(notice))fs.appendFileSync(catalogue,'\n'+notice+'\n');
execFileSync('python3',['-c',`import pathlib,sys,zipfile
folder=pathlib.Path(sys.argv[1])
for audio,suffix in [(False,'projects'),(True,'with-audio')]:
 target=folder.parent/('undertow-original-grooves-current-'+suffix+'.zip')
 with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
  for f in sorted(folder.rglob('*')):
   if f.is_file() and (audio or f.suffix!='.mp3'):z.write(f,f.relative_to(folder))
 print(target)
`,out],{stdio:'inherit'});
console.log('All four original grooves converted, re-rendered and validated.');
