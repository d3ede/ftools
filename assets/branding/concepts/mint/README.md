# FTools mint logo concept

These are the preserved generator inputs for the mint logo selected by the
project owner: the FENB emblem recolored in mint with the outlined `FTools`
wordmark. The complete canonical export kit is under `../../mint/`.

`source/fenb-reference.svg` is an unchanged snapshot of the owner's approved FENB
dark stacked transparent SVG. `source/fenb-light-reference.svg` snapshots the
corresponding approved light-background SVG. Each mint version preserves its emblem paths,
transforms, placement, gradient offsets, opacity and glow parameters. Only color
values and the wordmark glyphs differ. The original outlined wordmark F is reused;
the new glyphs follow its geometric construction and retain the original overall
wordmark bounds. No font or raster image is embedded.

- `ftools-mint.svg`: pale mint artwork for dark backgrounds.
- `ftools-mint-light.svg`: deeper mint artwork for light backgrounds. This uses
  the FENB light source's bloom opacities (wide 0.07, mid 0.10, near 0.08), upper
  halo 0.13 and disabled wordmark glow, with darker green lettering. Its outlined
  wordmark is identical to the dark-background FTools version.

Both files have transparent backgrounds; choose the artwork for its intended
surface rather than placing the pale dark-background version on white.

The source snapshot is independent of the neighboring FENB checkout. Rebuild with:

```powershell
node tools/build-mint-logo.mjs
```

The generator checks that all non-color emblem geometry is unchanged. It writes
both tracked transparent SVGs and ignored comparison SVGs under
`artifacts/logo-mint/`.

Optional PNG rendering uses an existing local `@resvg/resvg-js` installation:

```powershell
node tools/build-mint-logo.mjs --renderer <path-to-resvg-index.js>
```

This additionally writes both transparent PNGs and bilingual side-by-side
comparison PNGs, and compares each emblem against its source alpha mask (maximum tolerance: one
8-bit alpha level). PNG previews are local review artifacts. SVG glow support may
vary between editors. These source files do not replace the approved FENB
artwork; use the canonical FTools kit for integration.
