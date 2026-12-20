# Bundled UI font

The firmware embeds generated LVGL C subsets of **Noto Sans CJK SC Regular
2.004** at 14 px and 16 px. The subset contains GB2312 level-1 common Chinese
characters, punctuation, symbols, Latin text, LVGL fallback support, and the
Chinese strings used by the application and input dictionary.

- Upstream typeface: Noto Sans CJK SC Regular, published by Adobe and Google.
- Reproducible source: `notofonts/noto-cjk`,
  `Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf`, commit/tree blob
  `dc15562470b4f842321894787a0d066879ccff8b`, SHA-256
  `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b`.
- Conversion: `lv_font_conv 1.5.3`, LVGL format, 4 bpp, no kerning, with
  `lv_font_source_han_sans_sc_*_cjk` followed by Montserrat as fallback.
- The generated files are `main/font_noto_sc_14.c` and
  `main/font_noto_sc_16.c`.
- License: SIL Open Font License 1.1. The complete license is in
  `licenses/NotoSansCJKsc-OFL.txt`. The font is not relicensed under the
  application's MIT license.
