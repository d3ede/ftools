import fs from 'node:fs';
import path from 'node:path';
import {createHash} from 'node:crypto';
const version=fs.readFileSync(new URL('../src/version.hpp',import.meta.url),'utf8').match(/Version\s*=\s*"(t[1-9]\d*)"/)?.[1];
if(!version || BigInt(version.slice(1))>4294967295n) throw Error('Invalid public version');
const directory=process.argv[2]??'dist';
const name=`FTools-${version}-win32.zip`;
const archive=fs.readFileSync(path.join(directory,name));
if(archive.length<512 || archive.length>67108864) throw Error('Invalid archive size');
const notes=JSON.parse(fs.readFileSync(new URL(`../docs/releases/${version}.json`,import.meta.url),'utf8'));
for(const language of ['en','ru']) {
  if(typeof notes[language]!=='string' || !notes[language].trim() || Buffer.byteLength(notes[language])>4096 || /[\x00-\x1f\x7f-\x9f]/u.test(notes[language])) throw Error('Invalid release notes');
}
const sha256=createHash('sha256').update(archive).digest('hex');
fs.writeFileSync(path.join(directory,'FTools-update.ini'),`schema=1\nversion=${version}\narchive=https://github.com/d3ede/ftools/releases/download/${version}/${name}\nbytes=${archive.length}\nsha256=${sha256}\nnotes.en=${notes.en}\nnotes.ru=${notes.ru}\n`);
fs.writeFileSync(path.join(directory,'SHA256SUMS.txt'),`${sha256}  ${name}\n`);
console.log(`Prepared ${version} update metadata and SHA256SUMS.txt`);
