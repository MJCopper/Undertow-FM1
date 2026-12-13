// SPDX-License-Identifier: GPL-3.0-only
// Refresh the installed catalogue; note data and six-part role layout are retained.
import fs from 'node:fs';import path from 'node:path';import {fileURLToPath} from 'node:url';
import {readProjectFile} from '../web/fm1project.js';import {crc32} from '../web/fm1binary.js';
const fnv=a=>{let h=2166136261;for(const b of a)h=Math.imul(h^b,16777619)>>>0;return h;};
export function setLevels(bundle,levels,name){
 const p=readProjectFile(bundle),a=Uint8Array.from(p.project);let pos=1341;pos+=1+2*a[pos];
 for(let k=0;k<6;k++){a[pos+4]=levels[k]+64;pos+=4+a[pos+3];}
 a.fill(0,3056,3068);a.set(Buffer.from(name.toUpperCase().slice(0,12),'ascii'),3056);new DataView(a.buffer).setUint32(3068,fnv(a.subarray(0,3068)),true);
 bundle.name=name;bundle.project={size:a.length,crc:crc32(a),data:Buffer.from(a).toString('base64')};bundle.trackLevels=levels;readProjectFile(bundle);return bundle;
}
export function refresh(){
const root=path.resolve(import.meta.dirname,'../build/projects'),manifest=JSON.parse(fs.readFileSync(path.join(root,'manifest.json')));
for(const item of manifest.projects){
 const source=path.join(root,item.file),bundle=JSON.parse(fs.readFileSync(source)),name=item.name.replace(/^Groove\s*-\s*/i,''),file=name+'.undertow-project.json';
 const levels=[104,104,104,100,100,104];setLevels(bundle,levels,name);
 fs.writeFileSync(path.join(root,file),JSON.stringify(bundle,null,2)+'\n');if(item.file!==file)fs.unlinkSync(source);
 item.name=name;item.file=file;item.deviceName=readProjectFile(bundle).graph.name;item.trackLevels=levels;
 item.performancePreview=`previews/${name} - Performance.mp3`;
}
fs.writeFileSync(path.join(root,'manifest.json'),JSON.stringify(manifest,null,2)+'\n');
console.log('Refreshed '+manifest.projects.length+' names and six-track mixes. Run the Performance audit to validate/re-render.');

}
if(process.argv[1]===fileURLToPath(import.meta.url))refresh();
