#ifndef FROGUI_GAME_METADATA_H
#define FROGUI_GAME_METADATA_H

#include <stdbool.h>

#define GAME_METADATA_TEXT_BYTES 2001
#define GAME_METADATA_DESCRIPTION_BYTES 40001

typedef struct {
    char original_title[GAME_METADATA_TEXT_BYTES], release_date[GAME_METADATA_TEXT_BYTES];
    char developer[GAME_METADATA_TEXT_BYTES], publisher[GAME_METADATA_TEXT_BYTES];
    char genre[GAME_METADATA_TEXT_BYTES], players[GAME_METADATA_TEXT_BYTES];
    char rating[GAME_METADATA_TEXT_BYTES], series[GAME_METADATA_TEXT_BYTES];
    char region[GAME_METADATA_TEXT_BYTES], provider[512];
    char description[GAME_METADATA_DESCRIPTION_BYTES];
} GameMetadata;

/* Caller zero-initializes this handle and owns it on one thread. */
typedef struct GameMetadataIndex GameMetadataCache;

bool game_metadata_lookup(GameMetadataCache **cache, const char *sd_root,
                          const char *absolute_rom_path, GameMetadata *out);
void game_metadata_cache_clear(GameMetadataCache **cache);

#endif
