/* Bind the unchanged Leonida tab_base.h to the ViceFX-only row table. */
#pragma once
#include "vfx_tab.h"
#define g_names vfx_tab_lines
#define g_names_ptrs vfx_tab_pointers
/* Same constants in both pinned upstream game versions. Filtering stays off;
 * inactive records already have page zero, keeping QSSR's complete ABI list. */
#define OWNTOG_TITLE_26 0xE80D150u
#define OWNTOG_TITLE_27 0xE80D1A0u
#define OWNTOG_TITLE_52 0xE80D970u
