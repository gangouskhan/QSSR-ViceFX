# Changelog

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
