import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { createHash } from 'node:crypto';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const destination = path.join(root, 'assets/branding/mint');
const previewFolder = path.join(root, 'artifacts/logo-mint');
fs.mkdirSync(previewFolder, { recursive: true });
const rendererIndex = process.argv.indexOf('--renderer');
assert(rendererIndex !== -1 && process.argv[rendererIndex + 1], 'Pass --renderer <path-to-@resvg/resvg-js/index.js>');
const rendererFile = path.resolve(process.argv[rendererIndex + 1]);
const rendererPackage = JSON.parse(fs.readFileSync(path.join(path.dirname(rendererFile), 'package.json'), 'utf8'));
assert.equal(rendererPackage.version, '2.6.2', 'Use the verified @resvg/resvg-js 2.6.2 renderer');
const { Resvg } = await import(pathToFileURL(rendererFile).href);

const themes = [
  { key: 'dark', folder: 'Dark', source: 'ftools-mint.svg', background: '#0A0A14', suffix: 'on-dark', symbol: 'translate(93.61179 163.90641) scale(1.351820)' },
  { key: 'light', folder: 'Light', source: 'ftools-mint-light.svg', background: '#FFFFFF', suffix: 'on-white', symbol: 'translate(65.66667 142.22222) scale(1.444444)' },
];
// Composition dimensions and transforms match the corresponding FENB kit.
const layouts = [
  { key: 'stacked', label: 'Знак + надпись снизу / Stacked', width: 1024, height: 1024, mark: 'translate(280 214) scale(.82)', word: 'translate(254.825 628) scale(.81)' },
  { key: 'symbol', label: 'Отдельный знак / Symbol', width: 1024, height: 1024, mark: null, word: null },
  { key: 'horizontal', label: 'Горизонтальный / Horizontal', width: 1600, height: 500, mark: 'translate(28 20) scale(.82)', word: 'translate(575 195) scale(1.38)' },
];
const assets = [];
const sourceHashes = {};
for (const theme of themes) {
  const source = fs.readFileSync(path.join(root, 'assets/branding/concepts/mint', theme.source), 'utf8');
  sourceHashes[theme.key] = createHash('sha256').update(source).digest('hex');
  const parts = source.match(/<defs>([\s\S]*?)<\/defs>(<g id="logo-mark"[\s\S]*?)(<g id="logo-wordmark"[\s\S]*?)<\/svg>$/);
  assert(parts, `Cannot extract ${theme.key} source layers`);
  const [, definitions, sourceMark, sourceWord] = parts;
  for (const layout of layouts) {
    const mark = sourceMark.replace(/transform="[^"]+"/, `transform="${layout.mark ?? theme.symbol}"`);
    const word = layout.word ? sourceWord.replace(/transform="[^"]+"/, `transform="${layout.word}"`) : '';
    assert.equal(mark.replace(/transform="[^"]+"/, ''), sourceMark.replace(/transform="[^"]+"/, ''), 'Emblem artwork must stay unchanged');
    if (word) assert.equal(word.replace(/transform="[^"]+"/, ''), sourceWord.replace(/transform="[^"]+"/, ''), 'Wordmark artwork must stay unchanged');
    for (const transparent of [false, true]) {
      const filename = `ftools-${theme.key}-${layout.key}-${transparent ? 'transparent' : theme.suffix}`;
      const background = transparent ? '' : `<rect id="background" width="${layout.width}" height="${layout.height}" fill="${theme.background}"/>`;
      const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${layout.width}" height="${layout.height}" viewBox="0 0 ${layout.width} ${layout.height}" fill="none"><title>FTools / mint / ${theme.key} / ${layout.key} / ${transparent ? 'transparent' : theme.suffix}</title><defs>${definitions}</defs>${background}${mark}${word}</svg>`;
      assert(!/<(?:image|text)\b/.test(svg), 'All logo artwork must be outlined SVG');
      if (layout.key === 'stacked' && transparent) {
        assert.equal(svg.replace(/<title>[\s\S]*?<\/title>/, ''), source.replace(/<title>[\s\S]*?<\/title>/, ''), 'Stacked export must exactly match its source');
      }
      const svgRelative = `SVG/${theme.folder}/${filename}.svg`;
      const pngRelative = `PNG/${theme.folder}/${filename}.png`;
      fs.mkdirSync(path.dirname(path.join(destination, svgRelative)), { recursive: true });
      fs.mkdirSync(path.dirname(path.join(destination, pngRelative)), { recursive: true });
      fs.writeFileSync(path.join(destination, svgRelative), svg);
      const render = new Resvg(svg, { fitTo: { mode: 'zoom', value: 2 } }).render();
      assert.equal(render.width, layout.width * 2);
      assert.equal(render.height, layout.height * 2);
      const pixels = render.pixels;
      if (transparent) {
        assert.equal(pixels[3], 0, 'Transparent export must have a clear corner');
        assert(pixels.some((value, i) => i % 4 === 3 && value > 0), 'Logo must not be empty');
      } else {
        const expected = theme.key === 'dark' ? [10, 10, 20, 255] : [255, 255, 255, 255];
        assert.deepEqual(Array.from(pixels.subarray(0, 4)), expected, 'Background color must match its theme');
        for (let i = 3; i < pixels.length; i += 4) assert.equal(pixels[i], 255, 'Background export must be opaque');
      }
      fs.writeFileSync(path.join(destination, pngRelative), render.asPng());
      assets.push({ theme: theme.key, composition: layout.key, transparent, svg: svgRelative, png: pngRelative, svgSize: [layout.width, layout.height], pngSize: [render.width, render.height], contents: svg });
    }
  }
}
assert.equal(assets.length, 12);
const manifest = { name: 'FTools mint logo kit', renderer: '@resvg/resvg-js 2.6.2', sourceSha256: sourceHashes, assets: assets.map(({ contents, ...asset }) => asset) };
fs.writeFileSync(path.join(destination, 'manifest.json'), JSON.stringify(manifest, null, 2) + '\n');

function embed(asset, id, x, y, width, height, viewBox) {
  return asset.contents.replace(/<title>[\s\S]*?<\/title>/, '')
    .replace(/id="([^"]+)"/g, (_, value) => `id="${id}-${value}"`)
    .replace(/url\(#([^)]+)\)/g, (_, value) => `url(#${id}-${value})`)
    .replace(/href="#([^"]+)"/g, (_, value) => `href="#${id}-${value}"`)
    .replace(/<svg[^>]*>/, `<svg x="${x}" y="${y}" width="${width}" height="${height}" viewBox="${viewBox}" fill="none">`);
}
const text = (x, y, value, size = 24, color = '#304A3D', weight = 400) => `<text x="${x}" y="${y}" font-family="Arial,sans-serif" font-size="${size}" fill="${color}" font-weight="${weight}">${value}</text>`;
const checker = (id, a, b) => `<pattern id="${id}" width="32" height="32" patternUnits="userSpaceOnUse"><rect width="32" height="32" fill="${a}"/><path d="M0 0H16V16H0ZM16 16H32V32H16Z" fill="${b}"/></pattern>`;
const columns = [
  { theme: 'dark', transparent: false, label: 'Тёмная тема / Dark', fill: '#0A0A14' },
  { theme: 'light', transparent: false, label: 'Светлая тема / Light', fill: '#FFFFFF' },
  { theme: 'dark', transparent: true, label: 'Прозрачный · тёмный / Transparent · dark', fill: 'url(#checker-dark)' },
  { theme: 'light', transparent: true, label: 'Прозрачный · светлый / Transparent · light', fill: 'url(#checker-light)' },
];
const width = 2880, height = 1510, left = 48, gap = 24, cardWidth = 678, cardHeight = 392;
let board = `<rect width="${width}" height="${height}" fill="#EDF2EF"/>`;
board += text(48, 62, 'FTools / Mint logo kit', 36, '#233D30', 700);
board += text(48, 104, '12 вариантов / variants · 3 композиции / layouts · 2 темы / themes · фон или прозрачность / background or transparency', 23, '#526C5E');
columns.forEach((column, i) => { board += text(left + i * (cardWidth + gap), 162, column.label, 22, '#304A3D', 700); });
for (const [row, layout] of layouts.entries()) {
  const y = 193 + row * (cardHeight + gap);
  for (const [columnIndex, column] of columns.entries()) {
    const x = left + columnIndex * (cardWidth + gap);
    board += `<rect x="${x}" y="${y}" width="${cardWidth}" height="${cardHeight}" rx="18" fill="${column.fill}"/>`;
    board += text(x + 22, y + 33, layout.label, 19, column.theme === 'dark' ? '#B8CDC2' : '#536C5F', 700);
    const asset = assets.find(asset => asset.theme === column.theme && asset.composition === layout.key && asset.transparent === column.transparent);
    const viewBox = layout.key === 'stacked' ? '170 190 684 590' : layout.key === 'symbol' ? '0 0 1024 1024' : '0 0 1600 500';
    const [previewWidth, previewHeight] = layout.key === 'horizontal' ? [626, 196] : layout.key === 'symbol' ? [368, 320] : [540, 320];
    board += embed(asset, `preview-${row}-${columnIndex}`, x + (cardWidth - previewWidth) / 2, y + 53 + (cardHeight - 64 - previewHeight) / 2, previewWidth, previewHeight, viewBox);
  }
}
board += text(48, 1480, 'Шахматная подложка только в обзоре / Checkerboard is preview only · SVG + PNG содержат настоящий альфа-канал / preserve real alpha', 22, '#526C5E');
const overview = `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="0 0 ${width} ${height}"><title>FTools / all 12 mint logo variants</title><defs>${checker('checker-dark', '#202D27', '#2A3B32')}${checker('checker-light', '#FAFCFB', '#E3EBE7')}</defs>${board}</svg>`;
fs.writeFileSync(path.join(previewFolder, '00-FTools-all-variants.svg'), overview);
const overviewPng = new Resvg(overview, { font: { loadSystemFonts: true } }).render().asPng();
fs.writeFileSync(path.join(destination, '00-FTools-all-variants.png'), overviewPng);
fs.writeFileSync(path.join(previewFolder, '00-FTools-all-variants.png'), overviewPng);
console.log(JSON.stringify({ svgCount: assets.length, pngCount: assets.length, overview: 'artifacts/logo-mint/00-FTools-all-variants.png', output: 'assets/branding/mint', renderer: manifest.renderer }));
