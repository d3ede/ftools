# FTools font

Manrope, weight 650, 18 px at the default interface scale. Latin and Cyrillic
are embedded in the DLL. The font does not depend on a Windows installation.

Source: https://github.com/google/fonts/tree/main/ofl/manrope
License: SIL Open Font License 1.1, preserved in `OFL.txt`.
The unmodified variable source is retained as `source/Manrope.ttf`.
Source SHA-256: `3ae11c49db0455a3cc33e37d380f20fdb8c7f8b41dc07625c177e3d87a9d6ae6`.

To regenerate the static instance with Python and fontTools 4.68.0:

```powershell
python tools/prepare-font.py
```

`tools/embed-assets.mjs` embeds the static font into an ignored build header.
