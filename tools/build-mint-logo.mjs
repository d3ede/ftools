import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { pathToFileURL, fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const folder = path.join(root, 'assets/branding/concepts/mint');
const original = fs.readFileSync(path.join(folder, 'source/fenb-reference.svg'), 'utf8');
const lightOriginal = fs.readFileSync(path.join(folder, 'source/fenb-light-reference.svg'), 'utf8');

// Color substitution only: keep every emblem path, transform, gradient stop,
// opacity and bloom/filter parameter from the owner's FENB source.
const palette = {
  '#F3E9FF': '#F0FFF7', '#E6D5FB': '#DDF7EB', '#CBB2F1': '#B9E6D2',
  '#A183D9': '#74B89C', '#D2AAF0': '#A7DEC7', '#DDB6F7': '#BDEAD6',
  '#A17BEA': '#63BD9A', '#F9EDFF': '#F4FFF9', '#594095': '#277B68',
  '#CCB5F4': '#C2EAD7', '#F2EAFD': '#F0FFF7', '#DED1F2': '#D8F3E5',
  '#B29ED6': '#96CBB4', '#DFD2F4': '#DAF3E7', '#B49DDB': '#96CBB4',
  '#6430E8': '#218862', '#8647FF': '#43B98A', '#D0A1FF': '#A7E6C9',
  '#9A7ADE': '#79BC9F', '#17172D': '#14251E', '#020306': '#020604',
  '#6234B1': '#307953', '#341B75': '#184D36', '#190D39': '#102A1D',
  '#DDBEFF': '#CCF1DE', '#FBF6FF': '#F8FFFB', '#D1ADFF': '#BEEBD3',
  '#7E4BC4': '#438966', '#B58AFF': '#8DDDB7', '#F0E4FF': '#ECFFF3',
  '#AE7BEF': '#85CAA6', '#F3E8FF': '#F0FFF7', '#EDDEFC': '#E1F8EB',
  '#7954B4': '#4E866A', '#D3A3FF': '#ACE8C8',
};
// Match FENB's separate light-background source, including its reduced bloom
// opacities and disabled wordmark glow. Shared accent/filter colors use the
// dark palette; light-only surface and lettering colors are deeper greens.
const lightPalette = {
  ...palette,
  '#AA93DC': '#7BB79C', '#9B80D3': '#69A88C', '#8266BF': '#508F72',
  '#624A9D': '#356A52', '#9472C6': '#62A084', '#7454AE': '#3E7D5F',
  '#7457B6': '#3F8665', '#C6B3E9': '#B2D8C4', '#40316E': '#244B3A',
  '#70559D': '#3C6F55', '#61488C': '#315E48', '#8F75B8': '#57886D',
  '#765A9E': '#44745A', '#5A4186': '#2C5641', '#9B7AC5': '#6EA186',
  '#D8CCEF': '#D0E7D9', '#9C7BC5': '#73A58B', '#9671C7': '#689F80',
  '#B8A4DC': '#9EC9B3', '#7B58B1': '#4A7E60', '#A994DB': '#88BAA1',
  '#9C83D2': '#77AB90', '#9C7AC5': '#73A58B',
};
const wordPattern = /(<g id="premium-wordmark"[^>]*>)[\s\S]*?<\/g>/;
assert(wordPattern.test(original), 'Expected outlined FENB wordmark');
const originalF = original.match(/<path id="premium-letter-F"[^>]*\/>/)[0];

// Retain the original outlined F. Construct the replacement glyphs with the
// same 90-unit cap height and approximately 21-unit main stems. The complete
// FTools wordmark keeps the original 635 x 90 bounds and placement.
const letters = [
  ['T', 128, 'M0 0H104V18H62.5V90H41.5V18H0Z'],
  ['o-1', 256, 'M24 25H70C86 25 94 34 94 50V65C94 82 86 90 70 90H24C8 90 0 82 0 65V50C0 34 8 25 24 25ZM28 43C23 43 21 46 21 51V64C21 70 23 72 28 72H66C71 72 73 70 73 64V51C73 46 71 43 66 43Z'],
  ['o-2', 374, 'M24 25H70C86 25 94 34 94 50V65C94 82 86 90 70 90H24C8 90 0 82 0 65V50C0 34 8 25 24 25ZM28 43C23 43 21 46 21 51V64C21 70 23 72 28 72H66C71 72 73 70 73 64V51C73 46 71 43 66 43Z'],
  ['l', 492, 'M0 0H21V90H0Z'],
  ['s', 539, 'M24 25H96V43H28C23 43 21 44 21 47C21 50 23 51 28 51H71C88 51 96 57 96 70C96 83 88 90 71 90H0V72H68C73 72 75 71 75 68C75 65 73 64 68 64H25C8 64 0 58 0 45C0 32 8 25 24 25Z'],
];
const wordPaths = originalF + letters.map(([name, x, d]) =>
  `<path id="ftools-letter-${name}" transform="translate(${x} 0)" d="${d}"/>`).join('');
const output = original.replace(/#[0-9A-Fa-f]{6}/g, color => {
  assert(palette[color], `Unmapped source color: ${color}`);
  return palette[color];
}).replace(wordPattern, (_, opening) => `${opening}${wordPaths}</g>`)
  .replace(/<title>[\s\S]*?<\/title>/, '<title>FTools / mint concept / FENB geometry / transparent</title>');

const normalize = svg => svg.replace(wordPattern, '$1</g>')
  .replace(/<title>[\s\S]*?<\/title>/, '')
  .replace(/#[0-9A-Fa-f]{6}/g, '#COLOR');
assert.equal(normalize(output), normalize(original), 'Only colors and wordmark may change');
assert(output.includes(originalF), 'Original outlined F must remain unchanged');
assert(!/<(?:image|text)\b/.test(output), 'Logo must contain only native vector artwork');
fs.writeFileSync(path.join(folder, 'ftools-mint.svg'), output);
const lightOutput = lightOriginal.replace(/#[0-9A-Fa-f]{6}/g, color => {
  assert(lightPalette[color], `Unmapped light source color: ${color}`);
  return lightPalette[color];
}).replace(wordPattern, (_, opening) => `${opening}${wordPaths}</g>`)
  .replace(/<title>[\s\S]*?<\/title>/, '<title>FTools / mint light-background concept / FENB geometry / transparent</title>');
assert.equal(normalize(lightOutput), normalize(lightOriginal), 'Preserve FENB light source geometry and effects');
assert(lightOutput.includes(originalF), 'Light wordmark must reuse the original outlined F');
assert(!/<(?:image|text)\b/.test(lightOutput), 'Light logo must remain native vector artwork');
assert.equal(lightOutput.match(wordPattern)[0].replace(/#[0-9A-Fa-f]{6}/g, '#COLOR'),
  output.match(wordPattern)[0].replace(/#[0-9A-Fa-f]{6}/g, '#COLOR'), 'Theme wordmarks must have identical glyphs');
fs.writeFileSync(path.join(folder, 'ftools-mint-light.svg'), lightOutput);

// Prefix IDs when embedding both SVGs so gradients and filters cannot collide.
function embed(svg, prefix, x) {
  return svg.replace(/<title>[\s\S]*?<\/title>/, '')
    .replace(/id="([^"]+)"/g, (_, id) => `id="${prefix}-${id}"`)
    .replace(/url\(#([^)]+)\)/g, (_, id) => `url(#${prefix}-${id})`)
    .replace(/href="#([^"]+)"/g, (_, id) => `href="#${prefix}-${id}"`)
    .replace(/<svg[^>]*>/, `<svg x="${x}" y="100" width="720" height="650" viewBox="130 150 760 650" fill="none">`);
}
const label = (x, y, text, size, color) => `<text x="${x}" y="${y}" text-anchor="middle" font-family="Arial,sans-serif" font-size="${size}" fill="${color}">${text}</text>`;
const comparison = `<svg xmlns="http://www.w3.org/2000/svg" width="1520" height="820" viewBox="0 0 1520 820"><title>FENB original and FTools mint / comparison</title><rect width="1520" height="820" fill="#0A0A14"/>${label(380, 62, 'FENB · Оригинал / Original', 26, '#CEC2E1')}${label(1140, 62, 'FTools · Мятный / Mint', 26, '#C2EAD7')}<path d="M760 108V735" stroke="#29342F"/>${embed(original, 'before', 20)}${embed(output, 'after', 780)}${label(760, 788, 'Те же контуры, орбита, блик и пропорции / Same emblem geometry and proportions', 19, '#9CAFA7')}</svg>`;
const previewFolder = path.join(root, 'artifacts/logo-mint');
fs.mkdirSync(previewFolder, { recursive: true });
fs.writeFileSync(path.join(previewFolder, 'fenb-vs-ftools-mint.svg'), comparison);
const lightComparison = `<svg xmlns="http://www.w3.org/2000/svg" width="1520" height="820" viewBox="0 0 1520 820"><title>FENB light original and FTools mint light / comparison</title><rect width="1520" height="820" fill="#FFFFFF"/>${label(380, 62, 'FENB · Светлый фон / Light background', 25, '#70559D')}${label(1140, 62, 'FTools · Светлый фон / Light background', 25, '#3C6F55')}<path d="M760 108V735" stroke="#DBE7E0"/>${embed(lightOriginal, 'light-before', 20)}${embed(lightOutput, 'light-after', 780)}${label(760, 788, 'Те же контуры и настройки эффектов FENB / Same FENB geometry and effect settings', 19, '#536C5F')}</svg>`;
fs.writeFileSync(path.join(previewFolder, 'fenb-vs-ftools-mint-light.svg'), lightComparison);

const rendererIndex = process.argv.indexOf('--renderer');
if (rendererIndex !== -1) {
  const { Resvg } = await import(pathToFileURL(path.resolve(process.argv[rendererIndex + 1])).href);
  const render = svg => new Resvg(svg, { font: { loadSystemFonts: true } }).render();
  const logo = render(output);
  fs.writeFileSync(path.join(previewFolder, 'ftools-mint.png'), logo.asPng());
  fs.writeFileSync(path.join(previewFolder, 'fenb-vs-ftools-mint.png'), render(comparison).asPng());
  const lightLogo = render(lightOutput);
  fs.writeFileSync(path.join(previewFolder, 'ftools-mint-light.png'), lightLogo.asPng());
  fs.writeFileSync(path.join(previewFolder, 'fenb-vs-ftools-mint-light.png'), render(lightComparison).asPng());
  const onlyMark = svg => svg.replace(/<g id="logo-wordmark"[\s\S]*?<\/g>(?=<\/svg>)/, '');
  const a = render(onlyMark(original));
  const b = render(onlyMark(output));
  assert.equal(a.width, b.width);
  assert.equal(a.height, b.height);
  const originalPixels = a.pixels;
  const mintPixels = b.pixels;
  let maxAlphaDifference = 0;
  for (let i = 3; i < originalPixels.length; i += 4) {
    maxAlphaDifference = Math.max(maxAlphaDifference, Math.abs(originalPixels[i] - mintPixels[i]));
  }
  assert(maxAlphaDifference <= 1, `Emblem alpha changed: ${maxAlphaDifference}`);
  assert(logo.pixels[3] === 0, 'Standalone logo must have real transparency');
  const lightA = render(onlyMark(lightOriginal)).pixels;
  const lightB = render(onlyMark(lightOutput)).pixels;
  assert.equal(lightA.length, lightB.length);
  let maxLightAlphaDifference = 0;
  for (let i = 3; i < lightA.length; i += 4) {
    maxLightAlphaDifference = Math.max(maxLightAlphaDifference, Math.abs(lightA[i] - lightB[i]));
  }
  assert(maxLightAlphaDifference <= 1, `Light emblem alpha changed: ${maxLightAlphaDifference}`);
  assert(lightLogo.pixels[3] === 0, 'Light logo must have real transparency');
  console.log(JSON.stringify({ maxLightEmblemAlphaDifference: maxLightAlphaDifference, png: 'artifacts/logo-mint/ftools-mint-light.png', comparison: 'artifacts/logo-mint/fenb-vs-ftools-mint-light.png' }));
  console.log(JSON.stringify({ maxEmblemAlphaDifference: maxAlphaDifference, png: 'artifacts/logo-mint/ftools-mint.png', comparison: 'artifacts/logo-mint/fenb-vs-ftools-mint.png' }));
}
console.log(JSON.stringify({ sourceSha256: createHash('sha256').update(original).digest('hex'), unchangedEmblemGeometry: true, wordmark: 'FTools', output: 'assets/branding/concepts/mint/ftools-mint.svg' }));
