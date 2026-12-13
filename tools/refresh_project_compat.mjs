// SPDX-License-Identifier: GPL-3.0-only
// Refresh generated download metadata against a fixture produced by the current native firmware.
// Musical bytes are deliberately unchanged; this is for a release with unchanged sound definitions.
import fs from 'node:fs';import path from 'node:path';
import {readProjectFile} from '../web/fm1project.js';
const [fixturePath,...manifestPaths]=process.argv.slice(2);
if(!fixturePath||!manifestPaths.length)throw Error('Usage: node tools/refresh_project_compat.mjs NATIVE_FIXTURE MANIFEST...');
const fixture=JSON.parse(fs.readFileSync(fixturePath)),version=fs.readFileSync(new URL('../firmware/src/undertow.c',import.meta.url),'utf8').match(/^#define UNDERTOW_VERSION "([^"]+)"/m)[1];
for(const manifestPath of manifestPaths){
 const manifest=JSON.parse(fs.readFileSync(manifestPath)),folder=path.dirname(manifestPath);
 for(const item of manifest.projects){
  const filePath=path.join(folder,item.file),file=JSON.parse(fs.readFileSync(filePath)),before=readProjectFile(file);
  if(before.samples.size)throw Error('Do not relabel projects that need user samples.');
  for(const [engine,name] of file.engines.entries())if(name!==fixture.engines[engine]){
    if(name!=='-'||before.graph.enginesByTrack.some(used=>used.has(engine)))throw Error('Engine definitions changed; re-export the project.');
  }
  file.compat=fixture.compat;file.engines=fixture.engines;file.firmware=version;
  const after=readProjectFile(file);
  if(Buffer.compare(Buffer.from(before.project),Buffer.from(after.project))||[...before.patterns].some(([id,bytes])=>Buffer.compare(Buffer.from(bytes),Buffer.from(after.patterns.get(id)))))throw Error('Musical bytes changed.');
  fs.writeFileSync(filePath,JSON.stringify(file,null,2)+'\n');
 }
 manifest.firmware=version;fs.writeFileSync(manifestPath,JSON.stringify(manifest,null,2)+'\n');
 console.log(`${manifestPath}: ${manifest.projects.length} import files refreshed for ${version}; musical bytes unchanged`);
}
