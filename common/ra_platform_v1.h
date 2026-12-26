#ifndef RA_PLATFORM_V1_H
#define RA_PLATFORM_V1_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static inline bool ra_platform_v1_token_eq(const char *text, size_t size, const char *key)
{
    if (size != strlen(key)) return false;
    for (size_t i = 0; i < size; ++i) {
        unsigned char c = (unsigned char)text[i];
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        if (c != (unsigned char)key[i]) return false;
    }
    return true;
}

/* The caller independently resolves the exact locator and verifies content. */
static inline bool ra_platform_v1_bind(const char *declared, const char *locator,
                                       unsigned console, bool legacy)
{
    static const struct {
        const char *name, *platform;
        unsigned console;
        bool cube, tree, alias;
    } rows[] = {
#include "ra_platform_v1.inc"
    };

    bool tree = strncmp(locator, "roms/", 5) == 0;
    const char *folder = locator + (tree ? 5 : 0);
    const char *end = strchr(folder, '/');
    if (!end || !end[1]) return false;

    const char *physical = NULL;
    const char *logical = NULL;
    size_t declared_size = strlen(declared);
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        if (console != rows[i].console) continue;
        if ((tree ? rows[i].tree : rows[i].cube) &&
            ra_platform_v1_token_eq(folder, (size_t)(end - folder), rows[i].name))
            physical = rows[i].platform;
        if (legacy ? rows[i].alias && ra_platform_v1_token_eq(declared, declared_size, rows[i].name)
                   : strcmp(declared, rows[i].platform) == 0)
            logical = rows[i].platform;
    }
    return physical && logical && strcmp(physical, logical) == 0;
}

#endif
