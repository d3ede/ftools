"""Requires fontTools 4.68.0. Run from the repository root."""
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

font = TTFont("assets/fonts/source/Manrope.ttf", recalcTimestamp=False)
instantiateVariableFont(font, {"wght": 650}, inplace=True)
assert all(cp in font.getBestCmap() for cp in range(0x410, 0x450))
font.save("assets/fonts/FTools-Manrope.ttf")
