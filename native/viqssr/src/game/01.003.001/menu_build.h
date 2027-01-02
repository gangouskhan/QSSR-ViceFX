#pragma once
#define BSS_TAIL_LO 0xE6E1DA8u
#define BSS_TAIL_HI 0xE6E4000u
#define VFX_READY_COUNT    0xD6B2BC8u
#define UI_TIME_FLAGS      0xAD0E3DCu   /* byte 0 bit 0x04 slow time (a wheel is open), byte 1 the game is paused */
#define OL_CAVE            0x8ECA500u   /* asm/ownload.asm */
#define OL_SITE            0x8389FC2u   /* CPad::Update after scePadReadState (the Gyro aim site) */
#define OL_S               0xE6E1E00u   /* {u64 mmap, u32 req, u32 prot, u64 result} */
#define OL_BACK            0x8389FC9u   /* the instruction after it */
static const char OL_HEX[] = "5051b801000000b903000000f00fb10df47881055958755b50515256574150415141524153554889e54883e4f0488d3dcc5a9305be000004008b15cd788105b9125000004983c8ff4531c9ff15af788105488905b8788105c705a6788105020000004889ec5d415b415a415941585f5e5a595883bbb005000000e94afa4bff";
#define CF_MODS_N          0xD6B2BC8u   /* u16 count */
