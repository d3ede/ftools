import fs from 'node:fs';
import assert from 'node:assert/strict';
const file=process.argv[2] ?? 'dist/FTools.dll';
const bytes=fs.readFileSync(file);
assert.equal(bytes.toString('ascii',0,2),'MZ');
const pe=bytes.readUInt32LE(0x3c);
assert.equal(bytes.readUInt32LE(pe),0x4550);
assert.equal(bytes.readUInt16LE(pe+4),0x14c,'DLL must be x86');
assert.ok(bytes.readUInt16LE(pe+22)&0x2000,'Expected a DLL');
const optional=pe+24;
assert.equal(bytes.readUInt16LE(optional),0x10b);
const sections=optional+bytes.readUInt16LE(pe+20);
const count=bytes.readUInt16LE(pe+6);
function offset(rva) {
    for(let i=0;i<count;i++) {
        const s=sections+i*40, base=bytes.readUInt32LE(s+12);
        const length=Math.max(bytes.readUInt32LE(s+8),bytes.readUInt32LE(s+16));
        if(rva>=base && rva<base+length) return rva-base+bytes.readUInt32LE(s+20);
    }
    throw Error(`Invalid PE RVA ${rva}`);
}
function stringAt(rva) {
    const start=offset(rva),end=bytes.indexOf(0,start);
    assert.ok(end>=start); return bytes.toString('ascii',start,end);
}
const exports=offset(bytes.readUInt32LE(optional+96));
const namesOffset=offset(bytes.readUInt32LE(exports+32));
const names=[];
for(let i=0;i<bytes.readUInt32LE(exports+24);i++) names.push(stringAt(bytes.readUInt32LE(namesOffset+i*4)));
assert.deepEqual(names.sort(),[
    'FlyffMod_GetUpdateInfo',
    'FTools_Initialize','FTools_Render','FTools_BeforeReset','FTools_AfterReset',
    'FTools_SubmitSnapshot','FTools_SubmitTelemetry','FTools_ControlSession','FTools_GetState','FTools_Shutdown',
    'FTools_SubmitGameplay','FTools_ConnectSource','FTools_DisconnectSource','FTools_AttachToGame','FTools_DetachFromGame'
].sort(),'Unexpected ABI exports');
const imports=[];
const importTable=offset(bytes.readUInt32LE(optional+104));
for(let i=0;;i++) {
    const descriptor=importTable+i*20,name=bytes.readUInt32LE(descriptor+12);
    if(!name) break;
    imports.push(stringAt(name));
}
assert.ok(imports.every(name=>!/^lib(c\+\+|stdc\+\+|gcc|winpthread)/i.test(name)),'Unexpected portable toolchain runtime dependency');
console.log(`Verified x86 DLL, ${names.length} exact ABI exports; imports: ${imports.join(', ')}`);
