// Local asset import only. This tool never downloads, executes, installs into a
// game or recolors artwork. Imported files are unchanged; separate adaptations
// may repack their pixels. All output stays under ignored build directories.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import {fileURLToPath} from 'node:url';
import {goldSystemToggle} from './skin-control-atlas.mjs';
const root=path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const [kind,input,output,iconInput]=process.argv.slice(2);
if(!['original','gold'].includes(kind)||!input||!output)throw Error('Usage: node tools/import-game-skin.mjs original|gold <Theme/Default directory or .res> <build/.../FTools-skins/theme> [Icon directory]');
const destination=path.resolve(output),relative=path.relative(root,destination);
if(relative.startsWith('..')||path.isAbsolute(relative)||!/^build(?:-[^/\\]*)?[\/\\]/.test(relative))throw Error('Output must be inside an ignored repository build directory');
if(fs.existsSync(destination)&&fs.readdirSync(destination).length)throw Error('Output must be empty; existing assets are never overwritten');
const hash=bytes=>crypto.createHash('sha256').update(bytes).digest('hex');
const menuIcons=new Set(["icon_applet.dds", "icon_folder.dds", "icon_character.dds", "icon_inventory.dds", "icon_navigator.dds", "icon_logout.dds", "icon_quit.dds", "icon_skill.dds", "icon_bagbag.dds", "icon_troupe.dds", "icon_optvideo.dds", "icon_optsound.dds", "icon_citemmall.dds", "icon_chat.dds", "icon_messenger.dds", "icon_iconmessenger.dds", "icon_housing.dds", "icon_quest.dds", "icon_map.dds", "icon_style.dds", "icon_ability.dds", "icon_helperhelp.dds", "icon_helperfaq.dds", "icon_helpertip.dds", "icon_motion.dds", "icon_company.dds", "icon_couple.dds", "icon_status.dds"]);
const allowed=name=>(kind==='gold' && name.toLowerCase()==='registermoney.tga') ||
 /^WndInventory(?:Garbage\.dds|Align\.tga)$/i.test(name)||/^ButItem(?:Chat|Divid|Equa|Max|Min|Minus|Multi|Num(?:[0-9]|00|000)|Plus)\.bmp$/i.test(name)||menuIcons.has(name.toLowerCase()) || /^(?:WndNewCharacter(?:01|White)\.tga|WndChgElemItem\.bmp|Butt[A-Za-z0-9_]+\.(?:bmp|tga)|slot03\.tga|ButtMainMenu\.tga|WndButtMacroChat\.bmp|WndNewTaskBar\.tga|WndTile\d{2,3}\.tga|WndEditTile\d{2,3}\.tga|WndTabTile\d{2}\.bmp|WndTooltipTile\d{2}\.tga|ButtWnd\w+\.tga|Butt(?:Chat\w*|[HV]Scr\w*|Check|Radio|QuickList\w*|Ok|Cancel|Yes|No|Apply|Accept|Abort|Back|Close|Create|Delete|Finish|Start|Send|TeleporterWnd|NavLeft|NavZoomIn|NavZoomOut|Minimise)\.(?:bmp|tga)|(?:Hori|Vert)TaskBar\.tga|Inv(?:Left|Right|Top|Bottom)\.tga|InvItem(?:Normal|Selected)\.bmp|Wnd(?:ExInventory|Inventory(?:3D)?)\.(?:bmp|tga)|WndStatus\d?\.tga|WndChatEdit\d+(?:_\d)?\.tga|WndTaskBar\d*(?:Wide)?\.bmp|WndTaskMenu\.tga|TexPShopBox\.bmp|Wnd(?:MessageBox|Character2?|Shop|PvP|InstantMsg|Credit|BeautyShop(?:Skin)?(?:_Ex)?|UpgradeBase|FlyffShop_Frame|ChangeFace|SelectChar|QueryEquip|FontEdit|Dialog(?:Ex)?)\.tga|Wnd(?:QuickList|Character)\.bmp|WnChangeSkill(?:Asis|Magi|Merc)\.tga)$/i.test(name);
const files=new Map();let total=0;
function add(name,bytes){
 if(!allowed(name)||path.basename(name)!==name||bytes.length>2*1024*1024)return;
 const key=name.toLowerCase();if(files.has(key))throw Error('Ambiguous resource: '+name);
 total+=bytes.length;if(total>24*1024*1024||files.size>=512)throw Error('Interface resource limit exceeded');
 files.set(key,{name,bytes});
}
const source=path.resolve(input);const stat=fs.statSync(source);let archiveSha256;
const loose=stat.isDirectory()?fs.readdirSync(source,{withFileTypes:true}).filter(entry=>entry.isFile()):[];
const packed=loose.find(entry=>entry.name.toLowerCase()==='default.res');
const archive=stat.isDirectory()?(packed?path.join(source,packed.name):null):source;
if(archive){
 const size=fs.statSync(archive).size;
 if(size<6||size>128*1024*1024)throw Error('Invalid resource archive size');
 const data=fs.readFileSync(archive);archiveSha256=hash(data);
 const key=data[0],encrypted=data[1],length=data.readUInt32LE(2);
 if(encrypted>1||length<9||length>1024*1024||length+6>data.length)throw Error('Unsupported resource archive');
 const decoded=bytes=>{const out=Buffer.from(bytes);for(let i=0;i<out.length;i++){const v=((~out[i])^key)&255;out[i]=(v>>>4)|((v&15)<<4);}return out;};
 const index=decoded(data.subarray(6,6+length));const count=index.readUInt16LE(7);
 // Compact v0.01 indexes omit the per-file timestamp. Some standard
 // archives share the version label, so require a complete index match.
 const parseIndex=span=>{
  const entries=[];
  let pos=9;
  for(let i=0;i<count;i++){
   if(pos+2>index.length)return null;
   const n=index.readUInt16LE(pos);pos+=2;
   if(!n||n>256||pos+n+span>index.length)return null;
   const name=index.toString('latin1',pos,pos+n);pos+=n;
   const size=index.readUInt32LE(pos),offset=index.readUInt32LE(pos+span-4);
   if(offset<6+length||offset+size>data.length)return null;
   entries.push({name,size,offset});pos+=span;
  }
  return pos===index.length?entries:null;
 };
 const compact=index.toString('latin1',0,7).toLowerCase()==='"v0.01"';
 const entries=parseIndex(12)??(compact?parseIndex(8):null);
 if(!entries)throw Error('Invalid resource index or bounds');
 for(const {name,size,offset} of entries){
  if(!allowed(name)||size>2*1024*1024)continue;
  const bytes=data.subarray(offset,offset+size);add(name,encrypted?decoded(bytes):Buffer.from(bytes));
 }
}
// The client gives loose localized files precedence over the packed defaults.
const overrides=new Set();
for(const {name} of loose){
 if(!allowed(name))continue;
 const file=path.join(source,name),key=name.toLowerCase();
 if(fs.statSync(file).size>2*1024*1024)continue;
 if(overrides.has(key))throw Error('Ambiguous resource: '+name);
 overrides.add(key);
 if(files.has(key)){total-=files.get(key).bytes.length;files.delete(key);}
 add(name,fs.readFileSync(file));
}
if(iconInput){
 const icons=path.resolve(iconInput);
 if(!fs.statSync(icons).isDirectory())throw Error('Icon input must be a directory');
 for(const name of fs.readdirSync(icons))if(menuIcons.has(name.toLowerCase()) && fs.statSync(path.join(icons,name)).isFile())add(name,fs.readFileSync(path.join(icons,name)));
}
if(!files.has('wndtile00.tga')||!files.has('wndtile07.tga'))throw Error('Missing native window-frame resources');
const toggle=kind==='gold' && files.get('buttchatsystem.tga');
const generated=toggle ? goldSystemToggle(toggle.bytes):null;
// Complete validation precedes any output. Every image is copied byte for byte.
fs.mkdirSync(destination,{recursive:true});
const manifest={format:1,theme:kind,source:path.basename(source),archiveSha256,files:[]};
for(const {name,bytes} of [...files.values()].sort((a,b)=>a.name.localeCompare(b.name))){
 fs.writeFileSync(path.join(destination,name.toLowerCase()),bytes,{flag:'wx'});
 manifest.files.push({name:name.toLowerCase(),bytes:bytes.length,sha256:hash(bytes)});
}
fs.writeFileSync(path.join(destination,'provenance.json'),JSON.stringify(manifest,null,2)+'\n',{flag:'wx'});
if(generated) {
 fs.writeFileSync(path.join(destination,'ftools-chatsystem-toggle.tga'),generated,{flag:'wx'});
 fs.writeFileSync(path.join(destination,'adaptations.json'),JSON.stringify({format:1,files:[{
  name:'ftools-chatsystem-toggle.tga',source:'buttchatsystem.tga',states:[0,1,2,2,3,3],
  sourceSha256:hash(toggle.bytes),sha256:hash(generated)
 }]},null,2)+'\n',{flag:'wx'});
}
console.log(`Imported ${files.size} ${kind} resources (${total} bytes), with unchanged bytes and per-file SHA-256`);
