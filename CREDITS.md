# Credits and licenses

QSSR + ViceFX is a modified combined fork maintained by
[gangouskhan](https://github.com/gangouskhan). Existing copyright and license
notices remain with their source files. The combined project follows the
upstream GPL-3.0-or-later license; see [LICENSE](LICENSE).

- **windystrife — ViceFX:** frame generation integration, WINDY NATURAL 1.0
  lighting, Trainer and the upstream ViceFX feature work.
  [Source](https://github.com/windystrife/ps5-vicefx).
- **Swordpdf — ps5-mvfg:** original payload, MOTION frame generation, menu and
  Trainer foundations. [Source](https://github.com/Swordpdf/ps5-mvfg).
- **Clippy95 — VI.QSSR:** QSSR adapter/renderer, external-module handling and
  native Display/Upscaling integration.
  [Source](https://github.com/Clippy95/VI.QSSR),
  [license](native/viqssr/LICENSE).
- **lowbit — Leonida Enhanced Edition:** native Settings and own-block
  registration framework. Only the required framework is used here.
  [Source](https://github.com/lowbit/leonida-enhanced-edition).
- **Mihawk-99 and Mesa contributors:** PS5 Vulkan driver and supporting Mesa
  components. See `driver/`, its per-file notices and the upstream build notes.
- **AMD FidelityFX contributors:** FSR 3.1 frame interpolation and supporting
  shader code. See `native/m3b3/fsr3/README.md`.
- **BearSSL contributors:** SHA-256 for external module validation. See
  `native/viqssr/third_party/bearssl/LICENSE`.
- Other retained upstream components keep their own notices under
  `third_party/` and `native/m3b3/vkloader/`.

The proprietary QSSR PRX, PS5 SDK packages, Lossless.dll and raw personal
lighting inputs are not supplied in this repository or the release archive.
WINDY NATURAL data in the tested payload is unchanged from the user's ViceFX
1.1.2 input; the build extracts that local input rather than adding a raw table
to the source tree.

The public download contains no console logs, personal filesystem paths, GitHub
credentials or personal console configuration.
