import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash} from 'node:crypto';

const hash=bytes=>createHash('sha256').update(bytes).digest('hex');
export function prepareUpdate(directory,version,notes) {
  if(!/^t[1-9]\d*$/.test(version) || version!==version.trim() || BigInt(version.slice(1))>4294967295n) throw Error('Invalid public version');
  for(const language of ['en','ru']) {
    if(typeof notes[language]!=='string' || !notes[language].trim() || Buffer.byteLength(notes[language])>4096 || /[\x00-\x1f\x7f-\x9f]/u.test(notes[language])) throw Error('Invalid release notes');
  }
  const archiveName=`FTools-${version}-win32.zip`,dllName=`FTools-${version}.dll`;
  const archive=fs.readFileSync(path.join(directory,archiveName));
  const dll=fs.readFileSync(path.join(directory,dllName));
  for(const bytes of [archive,dll]) if(bytes.length<512 || bytes.length>67108864) throw Error('Invalid payload size');
  const base=`https://github.com/d3ede/ftools/releases/download/${version}/`;
  const panel=`schema=1\nversion=${version}\narchive=${base}${archiveName}\nbytes=${archive.length}\nsha256=${hash(archive)}\nnotes.en=${notes.en}\nnotes.ru=${notes.ru}\n`;
  const loader=`format=1\nbuild=${BigInt(version.slice(1))}\nsize=${dll.length}\nurl=${base}${dllName}\nsha256=${hash(dll)}\n`;
  // Never publish the legacy pair-installer's FTools-update.ini with a mod ZIP.
  if(fs.existsSync(path.join(directory,'FTools-update.ini'))) throw Error('Legacy update metadata must not accompany a mod release');
  fs.writeFileSync(path.join(directory,'FTools-mod-update.ini'),panel);
  fs.writeFileSync(path.join(directory,'FTools-modloader-update.ini'),loader);
  const files=[archiveName,dllName,'FTools-mod-update.ini','FTools-modloader-update.ini'];
  fs.writeFileSync(path.join(directory,'SHA256SUMS.txt'),files.map(name=>`${hash(fs.readFileSync(path.join(directory,name)))}  ${name}\n`).join(''));
}
if(process.argv[1] && path.resolve(process.argv[1])===fileURLToPath(import.meta.url)) {
  const version=fs.readFileSync(new URL('../src/version.hpp',import.meta.url),'utf8').match(/Version\s*=\s*"(t[1-9]\d*)"/)?.[1];
  if(!version) throw Error('Invalid public version');
  const notes=JSON.parse(fs.readFileSync(new URL(`../docs/releases/${version}.json`,import.meta.url),'utf8'));
  prepareUpdate(process.argv[2]??'dist',version,notes);
  console.log(`Prepared ${version} modloader/panel metadata and SHA256SUMS.txt`);
}
