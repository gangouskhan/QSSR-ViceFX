#pragma once
/* A recognized QSSR renderer does not imply a matching ViceFX backend. */
#ifndef G6_COMBINED_UI
#define G6_COMBINED_UI 0
#endif
#ifndef NATIVE_BACKEND_SUPPORTED
#define NATIVE_BACKEND_SUPPORTED 0
#endif
#define QS_WITH_VICEFX (G6_COMBINED_UI && NATIVE_BACKEND_SUPPORTED)
