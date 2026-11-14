// Publication hygiene: inspect tracked paths and scan first-party text without printing secrets.
import fs from 'node:fs';
import {execFileSync} from 'node:child_process';
const files=execFileSync('git',['ls-files','-z'],{encoding:'utf8'}).split('\0').filter(Boolean);
const forbidden=/(^|\/)(?:\.agents|\.codex|\.tools|\.aws|artifacts|build(?:-[^/]*)?|dist|out|node_modules)\/|(^|\/)(?:AGENTS(?:\.override)?\.md|\.env(?:\.[^/]*)?|settings\.ini|history\.tsv|active-[^/]*\.tsv)$|\.(?:exe|dll|obj|o|pdb|zip|bak|dmp|pem|key|p12|pfx)$/i;
const bad=files.filter(file=>forbidden.test(file) && file!=='build.ps1');
if(bad.length) throw Error('Forbidden tracked paths: '+bad.join(', '));
const suspicious=/(?:-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----|gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|AKIA[A-Z0-9]{16})/;
const textFiles=files.filter(file=>!file.startsWith('vendor/') && /\.(?:cpp|hpp|h|mjs|ps1|md|txt|json|ini)$/.test(file));
for(const file of textFiles) {
    const text=fs.readFileSync(file,'utf8');
    if(suspicious.test(text)) throw Error('Possible credential in '+file);
    if(/(?:[A-Z]:[\\/](?:Users|Games|Work)[\\/])/i.test(text)) throw Error('Machine-specific path in '+file);
}
for(const file of ['README.md','README.ru.md','INSTALL.txt']) {
    const text=fs.readFileSync(file,'utf8');
    if(!text.includes('F10')) throw Error('Missing startup hotkey in '+file);
    if(/secret|hidden.feature|activation.sequence/i.test(text)) throw Error('Private implementation disclosed in '+file);
}
for(const file of ['README.md','README.ru.md']) {
    const text=fs.readFileSync(file,'utf8');
    for(const match of text.matchAll(/(?:\]\(|srcset=")([^"\s)]+)(?:\)|")/g)) {
        const target=match[1]; if(/^(?:https?:|#)/.test(target)) continue;
        if(!fs.existsSync(target.split('#')[0])) throw Error('Broken local link in '+file+': '+target);
    }
}
console.log(`Repository hygiene passed: ${files.length} tracked files, no build output, local state, detected credentials or machine paths`);
