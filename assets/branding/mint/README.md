# FTools mint logo kit

The mint FTools artwork in the same twelve export arrangements as the FENB kit.
This is the canonical kit selected by the project owner. It retains the mint
emblem and outlined FTools wordmark and does not declare a public release.

## Files

- `SVG/Dark/`, `PNG/Dark/`: pale mint for dark surfaces.
- `SVG/Light/`, `PNG/Light/`: deeper mint for light surfaces, with the reduced
  light-theme bloom and no wordmark glow inherited from FENB.
- `manifest.json`: all 12 SVG/PNG pairs, dimensions and source checksums.
- `00-FTools-all-variants.png`: permanent overview of all twelve variants.

Each theme contains stacked, symbol-only and horizontal compositions, each with
a themed background and with real transparency. Checkerboards appear only in
the local overview, never in the standalone transparent files.

| Composition | SVG | PNG |
| --- | --- | --- |
| Stacked | 1024 x 1024 | 2048 x 2048 |
| Symbol | 1024 x 1024 | 2048 x 2048 |
| Horizontal | 1600 x 500 | 3200 x 1000 |

SVG contains outlined lettering, paths, gradients and SVG filters, with no
external fonts or raster images. PNG preserves the rendered glow; SVG filter
support can vary between editors. Use the appropriate theme for the destination
surface. Keep the emblem and wordmark proportions intact.

## Rebuild and verify

Generator inputs are the two mint SVGs under `../concepts/mint/`. Their own
generator and preserved FENB references are documented in that directory.
Use Node.js and a local installation of `@resvg/resvg-js` **2.6.2**:

```powershell
node tools/build-mint-logo.mjs
node tools/build-mint-logo-kit.mjs --renderer <path-to-resvg-index.js>
```

The kit generator preserves all emblem and wordmark layers, changes only their
outer composition transforms, checks dimensions and transparency, and verifies
that stacked transparent exports equal their source artwork. It generates the
tracked SVGs, PNGs, manifest and bilingual overview together. Working copies of
the overview PNG and SVG are written under the ignored `artifacts/logo-mint/`.
