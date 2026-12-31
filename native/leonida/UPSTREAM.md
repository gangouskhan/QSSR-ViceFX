# Upstream framework attribution

The native Settings framework is based on lowbit's Leonida Enhanced Edition
3.4.0, commit
[`385476fa1b106335c94c5f231cd32f56bde9db0c`](https://github.com/lowbit/leonida-enhanced-edition/tree/385476fa1b106335c94c5f231cd32f56bde9db0c).

The copied reference files are `proc_list.h`, `game_build.h`, `phys_mem.h`,
`proc_rw.h`, `pline.h`, `identify.h`, and the two game versions' `build.h`,
`shared.h` and `data_tab.h`. `own_block.h` retains only the upstream own-block
allocation/protection/probe loader. `startup.c`, `core.c`, generated tables
and the ViceFX bridge are adapted for this personal build.

Revision r3 copies `tab_base.h` byte for byte. `menu_adapter/data_tab.h` binds
that unchanged code to the generated ViceFX rows. `menu_framework.inc` copies
the upstream `apply_group`, `tab_area` and `tab_here` function bodies, and the
native-menu branch of `group_state` (only the irrelevant radio exception is
removed). `framework-provenance.json` pins their source hashes. The timecycle
modifier-count startup guard uses the original game's `CF_MODS_N`, including
`0xD797178` for 01.002.001. No color-filter feature is compiled for this read.

The ViceFX value bridge, inactive-control status descriptions, failure cleanup
and additional failure logging are adaptations around that menu path. They
are not claimed to be unmodified upstream Leonida code.

The full Leonida feature dispatcher, settings defaults/imports, patches,
gameplay features, updater, radio/player and third-party radio assets are not
compiled or copied into this project. Do not attribute this build's ViceFX
backend behavior or its new coexistence guards to upstream Leonida testing.

VI.QSSR's unchanged pure menu matching functions and menu ABI constants are
used only as host-test fixtures in `tests/`. The public state offsets used for
budget coordination follow the user's local VI.QSSR b12-sdkmatch1 source.
No QSSR module or backend implementation is included.

ViceFX and its existing third-party code retain their original notices and
licences. The linked PS5 Payload SDK CRT comes from
[`dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0`](https://github.com/ps5-payload-dev/sdk/tree/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0).
The embedded lighting table comes from the user's local official ViceFX
release, not from the Leonida project. The ELF is a personal test artifact.
