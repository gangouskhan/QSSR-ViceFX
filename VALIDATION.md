# Validation

## Published v0.2.0

The release file `QSSR-ViceFX-v0.2.0.elf` is byte-identical to the final
combined-r5 payload. SHA-256:
`bdae4c0175d52a29e40fba5ddb24b6374c237470edd6767263e3ebbef9e0c760`.

The console tester confirmed that this final payload is working following the
UI Mask and Character Guard correction. The test setup was a base PS5 on
firmware 14.42, PPSA01547 / 01.003.001. The preceding r4 logs verify QSSR active
at 1920×1080 → 2560×1440, framegen startup, native menu registration, and the
Trainer pause/resume and actions listed below. The final r5 change only corrects
the two native switch conversions.

Both game builds pass the complete offline integration suite and compiled
artifact audit. The 01.002.001 hardware baseline remains the previous v0.1.0
release on 14.42 / PPSA38500; this is not a claim of a new r5 hardware test on
that build. Firmware 10.x/11.x and other SDK-supported configurations are open
for community testing. Every firmware, region, output mode and Trainer action
has not been individually tested.

## combined-r5 toggle correction

- Live r4 settings matched the reported inversion: UI masks were active with
  their native toggle Off, and the Character Guard disable flag was present
  while its native toggle showed On.
- The bridge now translates the two backend enums to native Off/On values in
  both directions. Static and live descriptions use that same conversion.
- Regression tests reproduce the inversion with the old bridge on both game
  versions. The corrected bridge passes initial-state display, both switch
  directions, description text, repeated polling and preservation of stored
  backend choices. The generated help lists only `0 OFF; 1 ON`.
- Both game versions pass the full combined suite and compiled-artifact audit.
- No firmware, game-address, Trainer or frame-generation behavior was changed
  beyond these two native switch conversions.

The exact r5 ELF passed offline validation and was then confirmed working by
the console tester. The preceding r4 console observations are recorded below.

## combined-r4 Trainer correction

The r3 console log on firmware 14.42, PPSA01547 / 01.003.001 showed a running
Trainer script with increasing ticks, but `Settings paused 1` and queued commands
with none accepted. The custom bridge requested a pause-flag address missing
from the 01.003.001 mapping, so it treated gameplay as continuously paused.

- Adds the UI time-flags mapping from the retained native-menu version layout,
  then reads its pause byte at +1. The 01.002.001 address is unchanged.
- The regression test now uses the real mapping on both versions. It reproduces
  r3's failure specifically on 01.003.001, then passes with the correction.
- Tests verify queued holds and Heal apply on resume, one-shot commands execute
  once, decreasing values work and Story Mode/availability checks remain intact.
- The complete combined suite and full two-version binary audit pass.
- Trainer startup logging now reports the actual detected game version.

**r4 console verification:** firmware 14.42, PPSA01547 / 01.003.001. Logs show
Settings pause returning to 0, queued commands accepted, Never Wanted active,
Heal increasing health from 84 to 130, and Refill Ammo applying to 17 types.
This confirms those actions and the pause/resume path; other Trainer actions
and firmware combinations have not all been tested. r5 includes this correction.


## combined-r3 community test build

- Firmware-readiness checks cover SDK initialization, missing offsets, unavailable
  process access and a wrong process ID. Simulated firmware 10.x, 11.x, 12.x,
  13.x and 14.x are accepted with valid SDK state. No numeric firmware cutoff.
- All three regional title IDs are tested against both QSSR signature sets,
  relocated load bases, changed code, zero-filled memory and unreadable code.
- The exact generated native Settings menus pass on **01.002.001 and 01.003.001**:
  37 ViceFX controls, the original row/label ABI, all four QSSR rows, rollback,
  retries and preservation of framegen, QSSR, gyro and first-stage storage.
- The real cave allocator keeps the menu loader and QSSR code clear on both
  versions. Both launch images are rebuilt independently and compared byte for
  byte. The first-stage host tests pass, including allocation failure and races.
- Combined controller, Trainer pause/resume, memory accounting, SDK-call
  synchronization and both QSSR renderer machine-code emulation suites pass.
- 01.003.001 data validation matched all six published ViceFX fingerprints and
  all 222 original byte sequences across 32 game patches against the supplied
  executable. Lighting validation checked all 1,407 old-variable mappings,
  41 lighting-variable hashes, blend sizes and nine frame-array references.
- The payload and module are rebuilt together. `dist/combined-r3-build.json`
  records hashes and feature scope. `audit-native.py --combined --revision r3
  --full-0103` verifies that the embedded module is exact, both backends are
  present and the custom scratch mappings are compiled into host and module.

**r3 has a confirmed Trainer regression on 01.003.001; use v0.2.0.**
Its console log verified QSSR activation, menu registration and backend startup
on 14.42 / PPSA01547 / 01.003.001, but Trainer commands stayed queued.
Firmware 10.x/11.x are open
for community testing; neither they nor every 12+ configuration are confirmed.
Regional IDs select candidates; matching executable and renderer signatures
remain required. The game and the user's external QSSR PRX must also run on
that firmware. Unknown game versions are not supported by adding a version
number alone.

The older `build-compat.py` path retains the original 01.002.001-only ViceFX
module; it is separate from the full source build described above.

## Published v0.1.0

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
