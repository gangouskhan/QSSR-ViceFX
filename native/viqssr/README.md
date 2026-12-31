# VI.QSSR

Adds **QSSR (Quick Spectral Super Resolution)** to Grand Theft Auto VI.

VI.QSSR automatically detects GTA VI **01.002.001** and **01.003.001** on both `PPSA01547` and `PPSA38500`.

> [!NOTE]
> VI.QSSR requires a jailbroken base PS5 and a dumped copy of the game. Unmodified PSN and retail copies are unsupported.

## Compatibility

I tested VI.QSSR on my own PS5 running firmware **14.23**. I suspect **12.00** is the minimum firmware for the QSSR module, but I haven’t confirmed it.

- **01.002.001** and **01.003.001** — Run VI.QSSR on its own or alongside [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) **3.3.0** or **3.4.0**. With any other release, VI.QSSR leaves the menu alone and says so in `payload.log`.

The shared menu has been tested on a console with 3.3.0 on **01.003.001** and with 3.4.0 on **01.002.001**. The other two combinations have passed the offline tests only.

## Setup

1. Place `libScePsmlMfsr2b.prx` (not included) in `/data/VI-QSSR/` or `/data/QSSR/`.
2. Load `VI.QSSR.elf` (or a numbered build like `VI.QSSR-b11.elf`) before starting GTA VI.
3. Enable QSSR under **Settings → Display → Upscaling**.

VI.QSSR saves settings and logs in `/data/VI-QSSR/`. You can check the selected PRX path and SHA-256 in `payload.log`.

Each successful build on `main` gets a Git tag matching the build number in the startup popup and log. The number counts first-parent commits. Builds from ZIP files or shallow clones show `local`.

If VI.QSSR can't share Leonida's menu, it leaves the menu alone and uses `/data/VI-QSSR/settings.txt`. A popup shows the renderer status and the settings read at launch. Restart GTA VI after editing the file.

## Image quality

GTA VI renders the scene at the selected input resolution. QSSR then upscales it to the output resolution. Lower input resolutions can make fine details and ray-traced effects look softer.

| Native 1440p (TAA) | QSSR (1080p → 1440p) |
| :---: | :---: |
| [![Scooter and palm trees at native 1440p](images/native-1440p.png)](images/native-1440p.png) | [![Same scene upscaled from 1080p to 1440p with QSSR](images/qssr-1080p-to-1440p.png)](images/qssr-1080p-to-1440p.png) |

## Module compatibility

VI.QSSR was tested with version **1.1** of `libScePsmlMfsr2b.prx`.

**SHA-256** `3e038374368d196c9bc42cc0167e80a63f29d4413d7110e4233b3bfb3ae25a18`

VI.QSSR can load other builds if all eight required exports pass validation. If you use an untested build, you’ll see a warning once per game launch.

![QSSR settings showing 1112p input, 1440p output and sharpness 15](images/upscaling.png)

## Adding a Leonida release

`tools/leonida_menu.py` writes `leonida_menu.h` for both game versions from Leonida's source:

```
python tools/leonida_menu.py <3.3.0 checkout> <3.4.0 checkout> <new checkout>
python test.py --leonida <3.3.0 checkout> --leonida <3.4.0 checkout> --leonida <new checkout>
```

List every supported release each time, and add the new one's row counts to `RELEASES` in `tests/test_pages.py`. The tool stops if Leonida's menu code changed, or if Leonida now uses memory that VI.QSSR writes to. A release with an unchanged menu needs nothing. Building VI.QSSR does not need the tool or a Leonida checkout.

## Credits

- [exploitizm](https://github.com/exploitizm) — GTA VI **01.002.001** support ([#8](https://github.com/Clippy95/VI.QSSR/pull/8)).
- [Leonida Enhanced Edition 3.3.0](https://github.com/lowbit/leonida-enhanced-edition) and VI-Patch 1.9.5 — startup and settings menu code. See the [original contributor credits](https://github.com/lowbit/leonida-enhanced-edition/blob/v1.2.0/README.md#credits).
- Swordpdf — named settings using the option lists documented in [ps5-mvfg](https://github.com/Swordpdf/ps5-mvfg).
- Thomas Pornin — [BearSSL](https://bearssl.org/) SHA-256 implementation ([MIT license](third_party/bearssl/LICENSE)).
- [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk) — build tools at revision `dfcd88c`.

[GPL-3.0](LICENSE)
