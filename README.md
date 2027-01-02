# QSSR + ViceFX

One PS5 payload combining QSSR upscaling with a reduced set of ViceFX controls
in the game's native Settings menu.

**[Download v0.2.0](https://github.com/gangouskhan/QSSR-ViceFX/releases/tag/v0.2.0)**

v0.2.0 adds full combined support for **01.003.001**, retains **01.002.001**,
updates the payload SDK, fixes Trainer commands staying queued, and corrects
the UI Mask and Character Guard On/Off switches.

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
| Game builds | GTA VI **01.002.001 and 01.003.001**; QSSR, custom ViceFX Settings, frame generation, WINDY NATURAL and Trainer on both |
| Regional title IDs | **PPSA38500, PPSA01547, PPSA29660**; matching executable and renderer signatures required |
| Firmware | Updated SDK with **no numeric firmware cutoff**; **10.x/11.x and SDK-supported 12+** configurations are open for testing |
| Console validation | **14.42**; 01.002.001 / PPSA38500 on the previous release, and 01.003.001 / PPSA01547 during this update; the tester confirmed the final r5 payload works |

The bundled SDK has entries for 10.00, 10.01, 10.20, 10.40, 10.60; 11.00,
11.20, 11.40, 11.60; 12.00, 12.02, 12.20, 12.40, 12.60, 12.70; 13.00,
13.20, 13.40, 13.42, 13.60; and 14.00, 14.10, 14.20, 14.22, 14.23, 14.40,
14.42. The loader must initialize successfully and provide process access.
Your jailbreak/ELF loader, game installation and external QSSR module must also
work on the firmware being used. Later firmware may require a newer SDK.

Firmware 10.x/11.x, other firmware/region combinations, PS5 Pro, 4K output,
every Trainer action and sustained generated-frame quality have not all been
verified on hardware. QSSR activation at **1080p → 1440p** is confirmed in the
console logs. Both game builds pass the offline integration suite. Unknown game
versions and mismatched or unreadable executables are refused.
See [validation details](VALIDATION.md) for the scope of each check.

## Setup

1. Supply your own **`libScePsmlMfsr2b.prx`** in either:
   - `/data/VI-QSSR/libScePsmlMfsr2b.prx`
   - `/data/QSSR/libScePsmlMfsr2b.prx`
2. Restart PS5 to clear previously loaded graphics/menu payloads.
3. With GTA VI closed, load **only `QSSR-ViceFX-v0.2.0.elf`** through your ELF loader.
4. Wait for **“combined-r5 ready. Launch GTA VI”**, then launch the game.
5. Open the native Settings pages listed above.

Do not load standalone VI.QSSR, ViceFX or Leonida EE alongside this payload.
This build provides the renderer and native-menu integration itself.

**The QSSR PRX is not included in the download or repository.** An existing
compatibility copy under `/data/VI-QSSR/sdk/` is handled by the QSSR loader; keep
your original external PRX present. Missing/incompatible PRX is reported.

For backported game installations that need a separately SDK-matched QSSR
module, see [QSSR SDK Converter](https://github.com/gangouskhan/qssr-sdk-converter).
It creates a copy matched to the running game's SDK while preserving your
original module. Follow its instructions and place the resulting PRX in one of
the module paths above.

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

v0.2.0 packages the **exact tester-confirmed combined-r5 ELF**, renamed
for distribution. Its startup build identifier remains `combined-r5`. There are
no post-test changes to the payload bytes. Checksums and validation scope are
included with the release.

[Build instructions](BUILD.md) · [Changelog](CHANGELOG.md) ·
[Credits and licenses](CREDITS.md) · [License](LICENSE)

Based on [ViceFX](https://github.com/windystrife/ps5-vicefx),
[VI.QSSR](https://github.com/Clippy95/VI.QSSR) and the native-menu framework from
[Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition).
This is an independent combined fork, not an official release by those authors.
