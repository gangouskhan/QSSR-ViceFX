/* Shared discovery list for QSSR, the native menu and the ViceFX worker.
 * A title ID selects a candidate only: executable signatures and per-site
 * checks must still pass before a game can be modified. */
#ifndef G6_GAME_TITLES_H
#define G6_GAME_TITLES_H
#include <stddef.h>
#include <string.h>

static const char G6_GAME_TITLES[][10] = {
    "PPSA38500", "PPSA01547", "PPSA29660"
};
#define G6_GAME_TITLE_COUNT (sizeof G6_GAME_TITLES / sizeof G6_GAME_TITLES[0])

/* App-info scanners supply exactly nine readable bytes, not a C string. */
static inline int g6_game_title_bytes_index(const char *title) {
    if (!title) return -1;
    for (size_t i = 0; i < G6_GAME_TITLE_COUNT; ++i)
        if (!memcmp(title, G6_GAME_TITLES[i], 9)) return (int)i;
    return -1;
}

static inline int g6_game_title_index(const char *title) {
    return title && strlen(title) == 9 ? g6_game_title_bytes_index(title) : -1;
}

static inline int g6_game_process_matches(const char *name, const char *title) {
    return name && !strcmp(name, "eboot.bin") && g6_game_title_index(title) >= 0;
}
#endif
