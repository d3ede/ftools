import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {goldSystemToggle} from '../tools/skin-control-atlas.mjs';
const root=path.resolve('build/game-skin-import-tests',crypto.randomUUID());fs.mkdirSync(root,{recursive:true});
const source=path.join(root,'source');fs.mkdirSync(source);
const image=Buffer.alloc(18+16*16*4,179);image.fill(0,0,18);image[2]=2;image.writeUInt16LE(16,12);image.writeUInt16LE(16,14);image[16]=32;image[17]=0x28;
for(const name of ['WndTile00.tga','WndTile07.tga'])fs.writeFileSync(path.join(source,name),image);
fs.writeFileSync(path.join(source,'Neuz.exe'),'never copy this');
const run=(input,output)=>execFileSync(process.execPath,['tools/import-game-skin.mjs','gold',input,output],{stdio:'pipe'});
const macro=Buffer.from('original macro resource bytes');
fs.writeFileSync(path.join(source,'WndButtMacroChat.bmp'),macro);
const action=Buffer.from('original Gold action button bytes');
fs.writeFileSync(path.join(source,'slot03.tga'),action);
const button=Buffer.from('original four-state Gold button bytes');
fs.writeFileSync(path.join(source,'ButtNormal00.tga'),button);
for(const name of ['ButItemMax.bmp','ButItemPlus.bmp','ButItemNum000.bmp'])fs.writeFileSync(path.join(source,name),button);
fs.writeFileSync(path.join(source,'ButItemUnrelated.bmp'),'exclude unknown family member');
fs.writeFileSync(path.join(source,'WndNewCharacter01.tga'),image);
const direct=path.join(root,'direct');run(source,direct);
assert.deepEqual(fs.readFileSync(path.join(direct,'wndnewcharacter01.tga')),image);
assert.deepEqual(fs.readFileSync(path.join(direct,'wndbuttmacrochat.bmp')),macro);
assert.deepEqual(fs.readFileSync(path.join(direct,'slot03.tga')),action);
assert.deepEqual(fs.readFileSync(path.join(direct,'wndtile00.tga')),image);
assert(!fs.existsSync(path.join(direct,'Neuz.exe')));
assert.deepEqual(fs.readFileSync(path.join(direct,'buttnormal00.tga')),button);
for(const name of ['butitemmax.bmp','butitemplus.bmp','butitemnum000.bmp'])assert.deepEqual(fs.readFileSync(path.join(direct,name)),button);
assert(!fs.existsSync(path.join(direct,'butitemunrelated.bmp')));
const icons=path.join(root,'icons');fs.mkdirSync(icons);
const icon=Buffer.from('unchanged official DDS bytes');
fs.writeFileSync(path.join(icons,'icon_Applet.dds'),icon);
fs.writeFileSync(path.join(icons,'item_Sword.dds'),'exclude item');
fs.writeFileSync(path.join(icons,'skill_Default.dds'),'exclude skill');
fs.writeFileSync(path.join(source,'RegisterMoney.tga'),image);
const withIcons=path.join(root,'with-icons');
execFileSync(process.execPath,['tools/import-game-skin.mjs','gold',source,withIcons,icons],{stdio:'pipe'});
assert.deepEqual(fs.readFileSync(path.join(withIcons,'icon_applet.dds')),icon);
assert.deepEqual(fs.readFileSync(path.join(withIcons,'registermoney.tga')),image);
const originalPack=path.join(root,'classic');
execFileSync(process.execPath,['tools/import-game-skin.mjs','original',source,originalPack],{stdio:'pipe'});
assert(!fs.existsSync(path.join(originalPack,'registermoney.tga')));
assert(!fs.existsSync(path.join(withIcons,'item_sword.dds')) && !fs.existsSync(path.join(withIcons,'skill_default.dds')));
const manifest=JSON.parse(fs.readFileSync(path.join(direct,'provenance.json'),'utf8'));
assert.equal(manifest.files.length,9);assert.equal(manifest.files.find(file=>file.name==='wndtile00.tga').sha256,crypto.createHash('sha256').update(image).digest('hex'));
assert.throws(()=>run(source,direct));assert.deepEqual(fs.readFileSync(path.join(direct,'wndtile00.tga')),image);
assert.throws(()=>run(source,path.resolve('artifacts/refused-game-skin-test')));
function archive(encrypted,span=12) {
 const names=['WndTile00.tga','WndTile07.tga'],key=87;
 const index=Buffer.alloc(9+names.reduce((size,name)=>size+2+name.length+span,0));index.write('"v0.01"');index.writeUInt16LE(names.length,7);let at=9,offset=6+index.length;
 for(const name of names){index.writeUInt16LE(name.length,at);at+=2;index.write(name,at,'latin1');at+=name.length;index.writeUInt32LE(image.length,at);index.writeUInt32LE(offset,at+span-4);at+=span;offset+=image.length;}
 const encode=bytes=>Buffer.from([...bytes].map(b=>(~((((b&15)<<4)|(b>>>4))^key))&255));
 const header=Buffer.alloc(6);header[0]=key;header[1]=encrypted;header.writeUInt32LE(index.length,2);
 return Buffer.concat([header,encode(index),...names.map(()=>encrypted?encode(image):image)]);
}
for(const encrypted of [0,1]){
 const file=path.join(root,`source-${encrypted}.res`);fs.writeFileSync(file,archive(encrypted));
 const out=path.join(root,`packed-${encrypted}`);run(file,out);assert.deepEqual(fs.readFileSync(path.join(out,'wndtile07.tga')),image);
}
const localized=path.join(root,'localized');fs.mkdirSync(localized);
const compactFile=path.join(localized,'Default.res');
fs.writeFileSync(compactFile,archive(1,8));
fs.writeFileSync(path.join(localized,'wndtile00.tga'),button);
fs.writeFileSync(path.join(localized,'WndInventoryGarbage.dds'),icon);
const merged=path.join(root,'merged');run(localized,merged);
assert.deepEqual(fs.readFileSync(path.join(merged,'wndtile07.tga')),image);
assert.deepEqual(fs.readFileSync(path.join(merged,'wndtile00.tga')),button);
assert.deepEqual(fs.readFileSync(path.join(merged,'wndinventorygarbage.dds')),icon);
fs.writeFileSync(compactFile,archive(1,8).subarray(0,-1));
assert.throws(()=>run(localized,path.join(root,'invalid-compact')));
const broken=path.join(root,'broken.res');fs.writeFileSync(broken,archive(0).subarray(0,30));const bad=path.join(root,'bad');
assert.throws(()=>run(broken,bad));assert(!fs.existsSync(bad));
// Every output pixel must be an unmodified source pixel, including alpha.
for(const origin of [8,0x28]) {
 const system=Buffer.alloc(18+80*20*4);system[2]=2;system[16]=32;system[17]=origin;
 system.writeUInt16LE(80,12);system.writeUInt16LE(20,14);
 for(let i=18;i<system.length;i++)system[i]=(i*37)&255;
 const adapted=goldSystemToggle(system);
 assert.equal(adapted.readUInt16LE(12),120);assert.equal(adapted[17],origin);
 for(let y=0;y<20;y++)for(const [state,sourceState] of [0,1,2,2,3,3].entries())
  assert.deepEqual(adapted.subarray(18+(y*120+state*20)*4,18+(y*120+state*20+20)*4),
   system.subarray(18+(y*80+sourceState*20)*4,18+(y*80+sourceState*20+20)*4));
 assert.throws(()=>goldSystemToggle(system.subarray(0,system.length-1)));
 const unsupported=Buffer.from(system);unsupported[2]=10;assert.throws(()=>goldSystemToggle(unsupported));
 fs.writeFileSync(path.join(source,'ButtChatSystem.tga'),system);
 const adaptedOutput=path.join(root,`adapted-${origin}`);run(source,adaptedOutput);
 assert.deepEqual(fs.readFileSync(path.join(adaptedOutput,'buttchatsystem.tga')),system);
 assert.deepEqual(fs.readFileSync(path.join(adaptedOutput,'ftools-chatsystem-toggle.tga')),adapted);
 const adaptations=JSON.parse(fs.readFileSync(path.join(adaptedOutput,'adaptations.json'),'utf8'));
 assert.equal(adaptations.files[0].sourceSha256,crypto.createHash('sha256').update(system).digest('hex'));
}
console.log('Native skin import: unchanged bytes/SHA-256, plain/encrypted resources, binary exclusion, bounds and output preservation passed');
