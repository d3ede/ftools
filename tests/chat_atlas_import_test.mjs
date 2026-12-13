import assert from 'node:assert/strict';
import {extractChatAtlas} from '../tools/import-chat-atlas.mjs';
const width=256,height=64,rgba=Buffer.alloc(width*height*4);
for(let i=0;i<rgba.length;i++)rgba[i]=(i*31+Math.floor(i/1024))%256;
const sprite=(x,y,w,h)=>({tex:0,width:w,height:h,s_l:0,s_t:0,s_r:w,s_b:h,t_w:width,t_h:height,t_x:x,t_y:y,rotate:false});
const metadata={textures:['ui/base_v19.png'],sprites:{'ui/buttinput.png':sprite(8,3,184,23),'ui/wndbuttmacrochat.png':sprite(201,35,20,16)}};
const result=extractChatAtlas(rgba,metadata);
for(const file of result) {
    const [x,y,w,h]=file.rect;
    assert.equal(file.data.readUInt16LE(12),w);assert.equal(file.data.readUInt16LE(14),h);
    for(let v=0;v<h;v++)for(let u=0;u<w;u++) {
        const a=((y+v)*width+x+u)*4,b=18+(v*w+u)*4;
        assert.deepEqual([...file.data.subarray(b,b+4)],[rgba[a+2],rgba[a+1],rgba[a],rgba[a+3]]);
    }
}
assert.throws(()=>extractChatAtlas(rgba.subarray(4),metadata));
for(const change of [{t_x:1000},{rotate:true},{width:128},{s_t:1},{tex:10},{t_w:1.5}]) {
    const altered=structuredClone(metadata);Object.assign(altered.sprites['ui/buttinput.png'],change);
    assert.throws(()=>extractChatAtlas(rgba,altered));
}
console.log('Chat atlas: exact RGBA pixels, four original states, bounds and format rejection passed');
