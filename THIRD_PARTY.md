# Third-party software

## Vendored board code

`components/waveshare__esp32_s3_touch_amoled_2_06/` and `components/bsp_extra/`:

- Source: https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/tree/3de8684cc3b27a8b6aa920157ecf399287528181/examples/factory/components
- Upstream commit: `3de8684cc3b27a8b6aa920157ecf399287528181`.
- License: Apache-2.0. Original notices and `LICENSE` files are retained in each directory.
- Authors include Waveshare and Espressif Systems; consult file-level notices.
- The application does not call the vendored upstream MP3/WAV player wrapper; it uses `esp_audio_codec` directly for MP3/M4A/WAV support.

## Component Manager dependencies

Downloaded **in GitHub Actions**, not copied into this repository:

- LVGL 9.5.0: MIT; bundled Source Han Sans CJK font data has its upstream font license. See LVGL distribution notices.
- `espressif/esp_codec_dev ~1.5`: see component license.
- `espressif/esp_audio_codec 2.7.0`: Espressif-specific license, **for Espressif products**; review the downloaded component LICENSE before redistribution.
- `espressif/esp_lvgl_port`, USB, LCD and touch drivers: consult each component's manifest/license.
- `chmorgan/esp-audio-player 1.1.0`, `chmorgan/esp-file-iterator 1.0.0`: transitive dependencies of the retained upstream `bsp_extra`; original upstream licenses apply.
- ESP-IDF v5.5.5: Apache-2.0 and bundled third-party licenses.

The original application files (`main/`, tests, tools, docs and workflows) are MIT licensed. Dependency licenses are not replaced by the application license. No copyrighted commercial music, album artwork or commercial app assets are shipped.

## Bundled UI font

The generated Noto Sans CJK SC LVGL font files are distributed under the SIL
Open Font License 1.1, not MIT. See [`THIRD_PARTY_FONTS.md`](THIRD_PARTY_FONTS.md)
and [`licenses/NotoSansCJKsc-OFL.txt`](licenses/NotoSansCJKsc-OFL.txt) for
provenance and the complete license text.

## References, not integrated dependencies

LingASR: https://github.com/LingCoreX-AI/LingASR . No ASR functionality or LingASR SDK binaries are included. If adding ASR later, obtain the SDK from its versioned GitHub Releases and review its license/API/IDF compatibility before integration.
