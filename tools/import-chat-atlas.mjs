// Extract original chat pixels from a local, decoded RGBA atlas and its sprite
// metadata. No network access, drawing, resampling or recoloring is performed.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import {fileURLToPath} from 'node:url';

export function extractChatAtlas(rgba,metadata) {
    const entries=[['ui/buttinput.png','ftools-chatsend.tga',184,23],
        ['ui/wndbuttmacrochat.png','ftools-chatmacro.tga',20,16]];
    return entries.map(([name,output,width,height])=>{
        const s=metadata.sprites?.[name];
        if(!s || metadata.textures?.[s.tex]!=='ui/base_v19.png' || s.width!==width || s.height!==height ||
           s.s_l!==0 || s.s_t!==0 || s.s_r!==width || s.s_b!==height ||
           (typeof s.rotate==='object'?s.rotate.value:s.rotate) ||
           ![s.t_w,s.t_h,s.t_x,s.t_y].every(Number.isSafeInteger) || s.t_w<1 || s.t_h<1 ||
           s.t_w>4096 || s.t_h>4096 || s.t_x<0 || s.t_y<0 || s.t_x+width>s.t_w || s.t_y+height>s.t_h ||
           rgba.length!==s.t_w*s.t_h*4)throw Error('Unsupported or truncated original chat atlas: '+name);
        const data=Buffer.alloc(18+width*height*4);
        data[2]=2;data.writeUInt16LE(width,12);data.writeUInt16LE(height,14);data[16]=32;data[17]=0x28;
        for(let y=0;y<height;y++)for(let x=0;x<width;x++) {
            const from=((s.t_y+y)*s.t_w+s.t_x+x)*4,to=18+(y*width+x)*4;
            data[to]=rgba[from+2];data[to+1]=rgba[from+1];data[to+2]=rgba[from];data[to+3]=rgba[from+3];
        }
        return {name:output,source:name,rect:[s.t_x,s.t_y,width,height],data};
    });
}
if(process.argv[1] && path.resolve(process.argv[1])===fileURLToPath(import.meta.url)) {
    const [input,description,output]=process.argv.slice(2);
    if(!input || !description || !output)throw Error('Usage: node tools/import-chat-atlas.mjs <RGBA atlas> <sprites.json> <build/.../gold>');
    const root=path.dirname(path.dirname(fileURLToPath(import.meta.url))),destination=path.resolve(output),relative=path.relative(root,destination);
    if(relative.startsWith('..') || path.isAbsolute(relative) || !/^build(?:-[^/\\]*)?[\/\\]/.test(relative))throw Error('Output must be in an ignored repository build directory');
    if(fs.statSync(input).size>64*1024*1024 || fs.statSync(description).size>32*1024*1024)throw Error('Atlas input exceeds bounds');
    const bytes=fs.readFileSync(input),json=fs.readFileSync(description),files=extractChatAtlas(bytes,JSON.parse(json));
    const hash=data=>crypto.createHash('sha256').update(data).digest('hex');
    const manifest={format:1,texture:'ui/base_v19.png',rgbaSha256:hash(bytes),metadataSha256:hash(json),
        files:files.map(({data,...entry})=>({...entry,sha256:hash(data)}))};
    const writes=[...files,{name:'chat-atlas-provenance.json',data:Buffer.from(JSON.stringify(manifest,null,2)+'\n')}];
    for(const file of writes)if(fs.existsSync(path.join(destination,file.name)))throw Error('Existing resource must be preserved: '+file.name);
    fs.mkdirSync(destination,{recursive:true});
    for(const file of writes)fs.writeFileSync(path.join(destination,file.name),file.data,{flag:'wx'});
    console.log('Extracted original 46x23 send states and 20x16 macro glyph, without resampling');
}
