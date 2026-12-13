import fs from 'node:fs';
import path from 'node:path';
import {createHash,randomUUID} from 'node:crypto';
import assert from 'node:assert/strict';
import {prepareUpdate} from '../tools/prepare-update.mjs';
const root=path.resolve('build/release-metadata-tests',randomUUID());
fs.mkdirSync(root,{recursive:true});
const archive=Buffer.alloc(1024,65),dll=Buffer.alloc(768,66);
fs.writeFileSync(path.join(root,'FTools-t3-win32.zip'),archive);
fs.writeFileSync(path.join(root,'FTools-t3.dll'),dll);
const notes={en:'Modloader updates',ru:'Обновления через модлоадер'};
prepareUpdate(root,'t3',notes);
const read=name=>fs.readFileSync(path.join(root,name),'utf8');
const hash=bytes=>createHash('sha256').update(bytes).digest('hex');
assert.equal(read('FTools-modloader-update.ini'),`format=1\nbuild=3\nsize=768\nurl=https://github.com/d3ede/ftools/releases/download/t3/FTools-t3.dll\nsha256=${hash(dll)}\n`);
assert(read('FTools-mod-update.ini').includes(`bytes=1024\nsha256=${hash(archive)}\n`));
assert(read('FTools-mod-update.ini').includes(`notes.ru=${notes.ru}\n`));
assert(!fs.existsSync(path.join(root,'FTools-update.ini')));
for(const line of read('SHA256SUMS.txt').trim().split('\n')) {
  const [checksum,name]=line.split('  ');
  assert.equal(checksum,hash(fs.readFileSync(path.join(root,name))));
}
for(const version of ['t0','t01','t4294967296','t3\n']) assert.throws(()=>prepareUpdate(root,version,notes),/Invalid public version/);
assert.throws(()=>prepareUpdate(root,'t3',{en:'bad\nnotes',ru:'Текст'}));
fs.writeFileSync(path.join(root,'FTools-update.ini'),'legacy');
assert.throws(()=>prepareUpdate(root,'t3',notes));
console.log('Separate DLL/ZIP metadata, release counters, checksums and legacy-channel exclusion passed');
