# QSSR + ViceFX

One PS5 payload combining QSSR upscaling with a reduced set of ViceFX controls
in the game's native Settings menu.

**[Download v0.1.0](https://github.com/gangouskhan/QSSR-ViceFX/releases/tag/v0.1.0)**

## Included

- **QSSR:** On/Off, input resolution, output resolution and sharpness under
  **Settings → Display → Upscaling**.
- **VICEFX:** frame generation, its retained quality/pacing controls and
  **WINDY NATURAL 1.0** lighting.
- **VICEFX TRAINER:** player, weapon, vehicle and travel controls, including
  Never Wanted, Infinite Stamina and Heal.

The ViceFX overlay, film/LUT controls, World/weather/time/season controls and
other ViceFX graphics effects are disabled in this build. MOTION and FSR3 here
are frame-generation choices; QSSR is the upscaler.

## Compatibility

| Item | Scope |
| --- | --- |
| Console | Base PS5 |
| Game | GTA VI **01.002.001 / PPSA38500** |
| Firmware target | **13.60–14.42** |
| Console validation | **14.42**; native menus, QSSR active at 1080p → 1440p, framegen module startup, Trainer script tick |
| User-confirmed cheats | Never Wanted, Infinite Stamina and Heal |

The other firmware versions, 4K output, every Trainer action and generated-frame
quality have not all been verified on hardware. 01.003.001 is recognized and
refused by this combined build. Unknown or unreadable executable checks remain
in place.

## Setup

1. Supply your own **`libScePsmlMfsr2b.prx`** in either:
   - `/data/VI-QSSR/libScePsmlMfsr2b.prx`
   - `/data/QSSR/libScePsmlMfsr2b.prx`
2. Restart PS5 to clear previously loaded graphics/menu payloads.
3. With GTA VI closed, load **only `QSSR-ViceFX-v0.1.0.elf`** through your ELF loader.
4. Wait for **“combined-r2 ready. Launch GTA VI”**, then launch the game.
5. Open the native Settings pages listed above.

Do not load standalone VI.QSSR, ViceFX or Leonida EE alongside this payload.
This build provides the renderer and native-menu integration itself.

**The QSSR PRX is not included in the download or repository.** An existing
compatibility copy under `/data/VI-QSSR/sdk/` is handled by the QSSR loader; keep
your original external PRX present. Missing/incompatible PRX is reported.

## Trainer behavior

Enable Trainer before the next game launch if its script tick is disabled.
Cheats retain ViceFX's original Story Mode and availability checks.

Native Settings pauses gameplay. Changes made there are shown as
**“Queued until gameplay resumes”** and are delivered after you leave Settings
and the script tick resumes. Persistent cheats remain On across menu visits.
**Heal and other one-shot actions return Off after one request.**

## Diagnostics

- Main log: `/data/VI-QSSR/payload.log`
- Framegen loader: `/data/viceFx/ps5-framegen-logs/ps5-fg-loader.txt`
- Trainer: `/data/viceFx/ps5-framegen-logs/ps5-trainer.txt`
- Klog prefix: `[QSSR+ViceFX]`; `Trainer:` lines include pause/tick/queue status.

Include your firmware, title ID, game version, exact release and relevant log
excerpt when reporting an issue. Remove personal information before posting logs.

## Release and source

This first release packages the **exact console-tested combined-r2 ELF**, renamed
for distribution. Its startup build identifier remains `combined-r2`. There are
no post-test changes to the payload bytes. Checksums and validation scope are
included with the release.

[Build instructions](BUILD.md) · [Changelog](CHANGELOG.md) ·
[Credits and licenses](CREDITS.md) · [License](LICENSE)

Based on [ViceFX](https://github.com/windystrife/ps5-vicefx),
[VI.QSSR](https://github.com/Clippy95/VI.QSSR) and the native-menu framework from
[Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition).
This is an independent combined fork, not an official release by those authors.
