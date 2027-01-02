#pragma once
#define BSS_TAIL_LO 0xE7C54E8u
#define BSS_TAIL_HI 0xE7C8000u
#define UI_TIME_FLAGS      0xE3BDD40u   /* +1 is renderer busy flag (0 when idle) */
#define OL_CAVE            0x8F69380u   /* shared menu loader, reserved from FG cave placement */
#define OL_SITE            0x8412402u   /* CPad::Update after scePadReadState */
#define OL_S               0xE7C5500u   /* {u64 mmap, u32 req, u32 prot, u64 result} */
#define OL_BACK            0x8412409u   /* the instruction after it */
static const char OL_HEX[] = "5051b801000000b903000000f00fb10d74c185055958755b50515256574150415141524153554889e54883e4f0488d3d4c6c8905be000004008b154dc18505b9125000004983c8ff4531c9ff152fc1850548890538c18505c70526c18505020000004889ec5d415b415a415941585f5e5a595883bbb005000000e90a904aff";
#define VFX_READY_COUNT    0xD797178u   /* actual timecycle count, separate from renderer-ready CF_MODS_N */
#define CF_MODS_N          0xB3D14D0u   /* renderer ready flag, stable once booted */
