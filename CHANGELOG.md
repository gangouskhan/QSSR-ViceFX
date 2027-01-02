# Changelog

## v0.2.0

- Adds full QSSR + ViceFX support for GTA VI 01.003.001 while retaining
  01.002.001, including the custom Settings pages, frame generation,
  WINDY NATURAL 1.0 and Trainer.
- Recognizes PPSA38500, PPSA01547 and PPSA29660 with executable and renderer
  signature checks.
- Updates the payload SDK and removes the numeric firmware cutoff, allowing
  10.x/11.x and SDK-supported 12+ configurations to be tested.
- Fixes Trainer commands remaining queued on 01.003.001 after leaving Settings.
- Corrects UI Mask and Character Guard toggles and descriptions while preserving
  saved settings: On enables the feature and Off disables it.
- Documents compatibility, validation scope and the optional QSSR SDK Converter
  for backported installations.

The release ELF is the unchanged combined-r5 payload confirmed working by the
tester on 14.42 / PPSA01547 / 01.003.001. Both game builds pass the full offline
suite and binary audit. Other firmware/region combinations remain open for
community testing; the 01.002.001 console baseline is the previous release.

## combined-r5 — native toggle correction

- Fixes reversed UI Mask and Character Guard switches: On enables the feature
  and Off disables it, with matching static and live descriptions.
- Preserves saved backend settings and the r4 Trainer correction.
- Checks both switch directions, initial display and persistence on both game
  versions using the actual native bridge.


## combined-r4 — Trainer fix

- Fixes Trainer commands remaining queued on 01.003.001 after closing Settings.
- Adds the missing native-menu pause-flag mapping and preserves the 01.002.001
  address. The test uses real maps and runs the Trainer adapter on both versions.
- Reports the detected game version correctly in Trainer startup logs.
- Retains r3's firmware policy, regional discovery and existing feature set.

Console logs on 14.42 / PPSA01547 / 01.003.001 confirm pause/resume, Never Wanted,
Heal and Refill Ammo. This replaces the r3 Trainer behavior.

## combined-r3 — community test build

- Rebuilds QSSR and the custom ViceFX Settings integration for 01.002.001 and
  01.003.001, retaining frame generation, WINDY NATURAL and Trainer.
- Recognizes all three known regional title IDs with executable checks.
- Uses the updated payload SDK without a numeric firmware cutoff, allowing
  firmware 10.x/11.x and SDK-supported 12+ configurations to be tested.
- Keeps 01.002.001 scratch locations and separates 01.003.001 working data
  from the existing Settings objects; initialization preserves nearby data.
- Adds two-version layout, launch-image and compiled-artifact validation.

The initial offline build later showed a Trainer queue regression on 01.003.001
on the console. The correction is included in r4 and the v0.2.0 release.

## v0.1.0

First public combined release, using the unchanged console-tested r2 payload.

- One launcher and native Settings owner for QSSR and reduced ViceFX.
- QSSR stays external; the payload locates the user's PRX in its data folder.
- Retains frame generation, WINDY NATURAL 1.0 and Trainer controls.
- Commits the QSSR and framegen memory reservation once.
- Uses a native-menu layout derived from Leonida EE, without its extra features.
- Fixes early-runtime SDK wrapper startup.
- Queues Trainer selections while native Settings pauses gameplay and applies
  them after a healthy Story Mode script tick resumes.
- Keeps active holds across repeated menu visits, permits decreasing value
  selections, and preserves original action/availability checks.
- Adds Trainer pause/tick/queue diagnostics.

Console validation: base PS5, firmware 14.42, GTA VI 01.002.001 / PPSA38500.
QSSR reports active at 1920×1080 → 2560×1440; framegen module and loader return 0;
native menus and Trainer script tick register successfully. The user confirmed
Never Wanted, Infinite Stamina and Heal work. Other firmware, output modes,
Trainer actions and generated-frame quality remain incompletely tested.
