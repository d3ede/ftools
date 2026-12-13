// Repack existing pixels into the state order used by the native toggle.
// Original artwork remains untouched; no resampling or recoloring is involved.
export function goldSystemToggle(source) {
    if(source.length<18 || source[1]!==0 || source[2]!==2 || source[16]!==32 ||
       source.readUInt16LE(12)!==80 || source.readUInt16LE(14)!==20 || (source[17]&0xd0))
        throw Error('Unsupported Gold system-button atlas (expected uncompressed 80x20 BGRA TGA)');
    const start=18+source[0];
    if(source.length<start+80*20*4)throw Error('Truncated Gold system-button atlas');
    const result=Buffer.alloc(18+120*20*4);
    source.copy(result,0,0,18);result[0]=0;result.writeUInt16LE(120,12);
    const states=[0,1,2,2,3,3];
    for(let y=0;y<20;y++)for(let state=0;state<6;state++) {
        const from=start+(y*80+states[state]*20)*4;
        source.copy(result,18+(y*120+state*20)*4,from,from+80);
    }
    return result;
}
