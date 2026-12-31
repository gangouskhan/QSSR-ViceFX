#pragma once
#define QS_INPUT_COUNT 8
#define QS_OUTPUT_COUNT 2
#define QS_SIZE_LABEL 9
#define QS_OUTPUT_LINES 1440, 2160
#define QS_DEFAULT_INPUT 1080
#define QS_INPUT_LINES 1440, 1112, 1080, 960, 900, 846, 720, 480
#define QS_LABELS 19
static const uint32_t label_keys[] = {0xa77064e7,0x4fcc5b0f,0x2c770122,0x1d33c646,0x3543157f,0x82762a92,0xd59ad67,0x18b6fe24,0x2a839785,0xdd1e8146,0x7d954235,0x9c587fbb,0x2ae61cd8,0x38a4b855,0xb492b02f,0xd351edad,0x610d8926,0x6fa7a65a,0x10066719};
static const char *const label_text[] = {
    "Upscaling",
    "QSSR",
    "Switch between QSSR and TAA.",
    "QSSR Input",
    "Scene resolution before upscaling. Applies on restart.",
    "QSSR Output",
    "Resolution after upscaling. Applies on restart.",
    "QSSR Sharpness",
    "Sharpen the QSSR image. Set to 0 to disable sharpening.",
    "1440p",
    "1112p",
    "1080p",
    "960p",
    "900p",
    "846p",
    "720p",
    "480p",
    "1440p",
    "2160p",
};
static const uint32_t row_keys[] = {0x8065590e,0x656c622f,0xf47965d7,0x50329f29};
