#pragma once
/* Base console graphics selection, PPSA38500 01.002.001. Read-only apart from the normal rebuild request. */
#define QS_MODEL_KNOWN 0xe0e7658u
#define QS_IS_PRO      0xe0e7650u
#define QS_SELECTED    0xb3d2128u
#define QS_CAPS        0xb3d212cu
#define QS_EXPOSURE    0xbf03a88u /* optional Pro exposure handle, diagnostic only */
#define QS_PROVIDER    0xb3d2138u

#define QS_RENDER_READY 0xb3d14d0u
#define QS_REFRESH      0xe3bdd40u /* followed by busy and forced flags */
#define QS_CURRENT      0xb3d2158u
#define QS_UPSCALER     0xb3d2b70u
#define QS_TAA          0xb3d2db0u
#define QS_AGC_COMMANDS 0x12610u  /* graphics thread context member */
#define QS_PM4    0x8F6A600u
#define QS_PM4_END 0x8F6AB60u /* caves:ignore: exclusive upper bound */
#define QS_CODE  0x8F6ABC0u
#define QS_LIMIT 0x8F6B700u
/* The free gap before Freecam, as in 01.003.001. 0xE7C6000 is where Leonida's
   Custom radio keeps its station, and that can be switched on during a game. */
#define QS_STATE 0xE7C7BF0u
#define QS_END   0xE7C7E00u  /* caves:ignore: exclusive upper bound */
