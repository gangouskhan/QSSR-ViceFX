#pragma once
/* Base console graphics selection, PPSA01547 01.003.001. Read-only apart from the normal rebuild request. */
#define QS_MODEL_KNOWN 0xe003cd8u
#define QS_IS_PRO      0xe003cd0u
#define QS_SELECTED    0xb32ed08u
#define QS_CAPS        0xb32ed0cu
#define QS_EXPOSURE    0xbe60908u /* optional Pro exposure handle, diagnostic only */
#define QS_PROVIDER    0xb32ed18u

#define QS_RENDER_READY 0xb32e0b0u
#define QS_REFRESH      0xe2da3c0u /* followed by busy and forced flags */
#define QS_CURRENT      0xb32ed38u
#define QS_UPSCALER     0xb32f750u
#define QS_TAA          0xb32f990u
#define QS_AGC_COMMANDS 0x12610u  /* graphics thread context member */
#define QS_PM4    0x8ECA600u
#define QS_PM4_END 0x8ECAB60u /* caves:ignore: exclusive upper bound */
#define QS_CODE  0x8ECABC0u
#define QS_LIMIT 0x8ECB700u
#define QS_STATE 0xE6E3BF0u
#define QS_END   0xE6E3E00u  /* caves:ignore: exclusive upper bound */
