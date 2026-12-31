# Validation for v0.1.0

The release ELF is byte-identical to the tested combined-r2 artifact.

| Check | Result |
| --- | --- |
| Console | Base PS5, firmware 14.42 |
| Game | GTA VI 01.002.001 / PPSA38500 |
| QSSR | Reports active 1920×1080 → 2560×1440 |
| Native Settings | Upscaling, VICEFX and VICEFX TRAINER register together |
| Memory | 5136 MiB game pool; ten budget sites verified; six display buffers |
| Framegen backend | module_start and loader return 0 |
| Trainer | Script tick READY; queued changes accepted after Settings closes |
| Never Wanted | Tester confirms it stays On and works |
| Infinite Stamina | Tester confirms it stays On and works |
| Heal | Tester confirms it heals and returns Off after use |
| Offline tests | Combined controller/menu/budget, pause/resume Trainer adapter, policy, ASLR, rollback, SDK bootstrap/concurrency and renderer emulation pass |

Other firmware versions, output configurations, Trainer actions, sustained
generated-frame quality and long-session stability have not all been verified.
Raw console logs and personal console configuration are not published.
