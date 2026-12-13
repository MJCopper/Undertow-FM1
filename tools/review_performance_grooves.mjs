// SPDX-License-Identifier: GPL-3.0-only
// Render all fifteen actual import files through the firmware Performance engine.
import fs from 'node:fs';import path from 'node:path';import {execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {readProjectFile} from '../web/fm1project.js';
const root=path.resolve(import.meta.dirname,'..');process.chdir(root);
const work='build/host/performance-grooves',out='build/projects';fs.mkdirSync(work,{recursive:true});fs.mkdirSync(out+'/previews',{recursive:true});
const version=fs.readFileSync('firmware/src/undertow.c','utf8').match(/^#define UNDERTOW_VERSION "([^"]+)"/m)[1];
const binary=path.resolve(work,'groove_performance_test');
execFileSync(process.env.CC||'cc',['-O1','-w','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,'-o',binary,'tests/groove_performance_test.c','-lm'],{stdio:'inherit'});
const workerBinary=binary+'-16';
execFileSync(process.env.CC||'cc',['-O1','-w','-DGROOVE_TWO_CORE=1','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,'-o',workerBinary,'tests/groove_performance_test.c','-lm'],{stdio:'inherit'});
const firmwareDigest=createHash('sha256');
for(const file of fs.readdirSync('firmware/src',{recursive:true}).filter(f=>/\.[ch]$/.test(f)).sort())firmwareDigest.update(file).update(fs.readFileSync(path.join('firmware/src',file)));
for(const file of ['tests/hostsim.c','tests/backup_test.c','tests/groove_performance_test.c','build/gen/undertow_tables.h'])firmwareDigest.update(fs.readFileSync(file));
const testSource=firmwareDigest.digest();
const sources=JSON.parse(fs.readFileSync(out+'/manifest.json')).projects.map(p=>({...p,sourceDir:out}));
const ownedBinary=path.resolve(work,'project_owned_test'),libraryInput=path.join(work,'all-projects.input');
if(!process.argv.includes('--one')){
 execFileSync(process.env.CC||'cc',['-O1','-w','-Ibuild/gen','-Ifirmware/src','-Ibuild/host',`-DUNDERTOW_VERSION="${version}"`,'-o',ownedBinary,'tests/project_owned_test.c','-lm'],{stdio:'inherit'});
 const parts=[Buffer.from([sources.length])];
 for(const item of sources){const p=readProjectFile(fs.readFileSync(path.join(item.sourceDir,item.file),'utf8'));parts.push(Buffer.from(p.project),Buffer.from([p.patterns.size]));for(const [id,b]of p.patterns)parts.push(Buffer.from([id]),Buffer.from(b));}
 fs.writeFileSync(libraryInput,Buffer.concat(parts));execFileSync(ownedBinary,[libraryInput],{stdio:'inherit'});
}
const reviewed=[],failed=[],unique=new Set();
for(const [index,item] of sources.entries()){
 if(process.argv.includes('--one')&&index)break;
 const source=path.join(item.sourceDir,item.file),bundle=JSON.parse(fs.readFileSync(source)),parsed=readProjectFile(bundle),stem=`${work}/${index}`;
 if(parsed.patterns.size!==6||parsed.project[483]!==0||parsed.live.length)throw Error('Invalid six-part source groove: '+item.name);
 const data=[Buffer.from(parsed.project),Buffer.from([parsed.patterns.size])];for(const [id,b] of parsed.patterns){data.push(Buffer.from([id]),Buffer.from(b));unique.add(Buffer.from(b).toString('base64'));}
 fs.writeFileSync(stem+'.input',Buffer.concat(data));
 try{
  const preview=`previews/${item.name} - Performance.mp3`,stamp=createHash('sha256').update(testSource).update(fs.readFileSync(source)).update(version).digest('hex');
  const cached=process.argv.includes('--reuse')&&fs.existsSync(stem+'.stamp')&&fs.readFileSync(stem+'.stamp','utf8')===stamp&&fs.existsSync(path.join(out,preview));
  let fallback,metrics;
  if(cached){fallback=JSON.parse(fs.readFileSync(stem+'-8-metrics.json'));metrics=JSON.parse(fs.readFileSync(stem+'-16-metrics.json'));}
  else{
   execFileSync(binary,[stem+'.input',stem+'.wav',stem+'-8-metrics.json'],{stdio:'inherit'});
   fallback=JSON.parse(fs.readFileSync(stem+'-8-metrics.json'));fs.unlinkSync(stem+'.wav');
   execFileSync(workerBinary,[stem+'.input',stem+'.wav',stem+'-16-metrics.json'],{stdio:'inherit'});
   metrics=JSON.parse(fs.readFileSync(stem+'-16-metrics.json'));
   execFileSync('ffmpeg',['-v','error','-y','-i',stem+'.wav','-af','loudnorm=I=-16:TP=-1.5:LRA=11','-codec:a','libmp3lame','-b:a','160k',path.join(out,preview)],{stdio:'inherit'});fs.unlinkSync(stem+'.wav');
   fs.writeFileSync(stem+'.stamp',stamp);
  }
  if(!metrics.passed||!fallback.passed||!metrics.drumProtection||!metrics.sourceUnchanged)throw Error('Performance assertions failed');
  fs.writeFileSync(path.join(out,item.file),JSON.stringify({...bundle,trackLayout:'performance-v2'},null,2)+'\n');
  reviewed.push({name:item.name,style:item.style,file:item.file,trackLevels:bundle.trackLevels,deviceName:parsed.graph.name,patterns:6,performancePreview:preview,trackRoles:['Lead A','Lead B / harmony','Bass','Style-specific support','Auxiliary percussion','Main drum kit'],fallback,...metrics});
  console.log(`${index+1}/15 ${item.name}: Performance PASS`);
 }catch(e){failed.push(item.name);console.error(`Performance FAIL: ${item.name}: ${e.message}`);}
}
if(failed.length){fs.writeFileSync(work+'/failed.json',JSON.stringify(failed));throw Error('Grooves need repair: '+failed.join(', '));}
fs.writeFileSync(out+'/manifest.json',JSON.stringify({firmware:version,projects:reviewed,failed,uniquePatterns:unique.size,patternsPerProject:64,physicalPatternRecords:192,projectCapacity:20,simultaneousLibraryVerified:!process.argv.includes('--one')},null,2)+'\n');
if(failed.length)throw Error('Grooves need repair: '+failed.join(', '));
if(process.argv.includes('--one'))process.exit(0);
fs.writeFileSync(out+'/README.md',`# Fifteen grooves for Generative Performance\n\nThe main parts (T1/T2 leads, T3 bass and T6 drums) use the standard -4 dB track level. Supporting parts T4/T5 sit at -6 dB. Filenames and device names omit the Groove prefix; device names use up to twelve characters. Reimport these files to update existing device copies.\n\nAll fifteen projects use six active tracks with T1/T2 leads, T3 bass, T4 style-specific support, T5 auxiliary percussion and T6 the main drum kit. All are 4/4 continuous loops with SONG OFF and ARP off. The original four keep their six musical parts. The newer eleven add restrained support and percussion chosen for their styles.\n\nImport a project, LOAD it, hold PLAY for 600 ms to enter READY, then press F3/INTRO. Default roles and meter work without adjustment. Use C4/D4/E4/F4 to select the four knob families. T4/T5 work as supports for INTRO/OUTRO; FILL and protected kick/snare variations use T6.\n\n## Audition and validation\n\nEach Performance preview demonstrates the actual firmware: eight-bar INTRO, lead-targeted macros, BUILD → DROP, FILL, BREAK, LOCK, RESTORE, stronger all-track macros, latched T1/T4 mute fades, RESTORE and eight-bar OUTRO back to READY. The integration checks source notes and captured project preservation, clean manual STOP/restart/exit, protected drum anchors, active parts, bounded voice use and zero clipped PCM samples. Previews are loudness-normalized separately from project levels. Tests run both the 8-voice fallback and the 16-voice worker mixing path. A separate two-bar maximum-macro stress render checks headroom without being included in the musical preview. Worker execution is synchronous on the host; on-device timing and listening still need a hardware check.\n\n| Groove | Style | Performance preview | Peak | Voices |\n| --- | --- | --- | ---: | ---: |\n${reviewed.map(r=>`| [${r.name}](${encodeURI(r.file)}) | ${r.style} | [Listen](${encodeURI(r.performancePreview)}) | ${r.peak} | ${r.maxVoices}/${r.voiceBudget} |`).join('\n')}\n\n## Storage\n\nThe collection uses ${unique.size} distinct pattern records across 15 project slots. Each project owns its six patterns within a 64-slot local bank. The updated firmware provides 192 immutable physical records with cleanup reserve: all fifteen grooves can be installed together, with no shared 64-pattern bottleneck. The native integration test imports the complete collection into one simulated device, reboots it, loads every groove, runs Performance playback, and checks independent exports. Other projects also consume finite flash capacity. Install the updated firmware and use the current web utility before importing. The full ZIP contains individual project files, not a complete-device backup.\n\nSource arrangements: tools/generate_loop_pack.c and tools/convert_original_grooves.c. Reproduce the audit with node tools/review_performance_grooves.mjs after generating the projects.\n`);
const catalogue='build/project-catalogue.md',notice='[All 15: project-owned Performance collection and previews](performance-grooves/README.md).';
if(fs.existsSync(catalogue)&&!fs.readFileSync(catalogue,'utf8').includes(notice))fs.appendFileSync(catalogue,'\n'+notice+'\n');
execFileSync('python3',['-c',`import pathlib,sys,zipfile,json
folder=pathlib.Path(sys.argv[1]);manifest=json.loads((folder/'manifest.json').read_text())
for audio,suffix in [(False,'projects'),(True,'with-audio')]:
 with zipfile.ZipFile(folder/('undertow-performance-grooves-'+suffix+'.zip'),'w',zipfile.ZIP_DEFLATED) as z:
  for f in sorted(folder.rglob('*')):
   if f.is_file() and f.suffix!='.zip' and (audio or f.suffix!='.mp3'):z.write(f,f.relative_to(folder))
for stale in folder.parent.glob('undertow-performance-grooves-batch-*.zip'):stale.unlink()
`,out],{stdio:'inherit'});
console.log(`15 Performance-ready grooves validated; ${unique.size} distinct pattern records; all fifteen coexist with project-owned banks.`);
