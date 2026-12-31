#define _POSIX_C_SOURCE 200809L
#include "../game_metadata.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char empty_hash[] =
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
static const char *directories[] = {
    "cubegm", "cubegm/enhanced", "cubegm/enhanced/metadata",
    "roms", "roms/nes", "roms/snes", "FC", "GBA"
};
static char root[] = "/tmp/frogui-metadata-XXXXXX";

static void path(char out[256], const char *relative) {
    assert(snprintf(out, 256, "%s/%s", root, relative) < 256);
}

static FILE *write_path(const char *relative) {
    char absolute[256];
    path(absolute, relative);
    FILE *file = fopen(absolute, "wb");
    assert(file);
    return file;
}

static void put(const char *relative, const char *data) {
    FILE *file = write_path(relative);
    assert(fputs(data, file) >= 0 && fclose(file) == 0);
}

static void entry(FILE *file, const char *rom, const char *method,
                  const char *hash, const char *metadata) {
    fprintf(file, "{\"rom\":\"%s\",\"identity\":{\"method\":\"%s\",\"digest\":\"%s\"},"
                  "\"metadata\":%s}", rom, method, hash, metadata);
}

static FILE *platform(const char *id) {
    char file[128];
    snprintf(file, sizeof file, "cubegm/enhanced/metadata/%s.json", id);
    FILE *fp = write_path(file);
    /* Actual Studio sorts root keys, so games comes before both declarations. */
    fputs("{\"games\":[", fp);
    return fp;
}

static void finish(FILE *file, const char *id) {
    fprintf(file, "],\"platform\":\"%s\",\"schema_version\":1}\n", id);
    assert(fclose(file) == 0);
}

static bool lookup(GameMetadataCache **cache, const char *rom, GameMetadata *out) {
    char absolute[256];
    path(absolute, rom);
    return game_metadata_lookup(cache, root, absolute, out);
}

static void remove_path(const char *relative, bool directory) {
    char absolute[256];
    path(absolute, relative);
    assert((directory ? rmdir(absolute) : unlink(absolute)) == 0);
}

int main(void) {
    assert(mkdtemp(root));
    for (size_t i = 0; i < sizeof directories / sizeof *directories; i++) {
        char absolute[256];
        path(absolute, directories[i]);
        assert(mkdir(absolute, 0700) == 0);
    }
    GameMetadataCache *cache = NULL;
    GameMetadata out;
    put("roms/nes/Twin.nes", "");
    put("FC/Twin.nes", "");
    put("roms/snes/Twin.sfc", "");
    put("GBA/Large.gba", "");
    assert(!lookup(&cache, "FC/Twin.nes", &out));
    FILE *file = platform("FC");
    entry(file, "roms/nes/Twin.nes", "sha256-full-v1", empty_hash,
          "{\"original_title\":{\"value\":\"Pok\\u00e9mon \\ud83d\\ude80 \\\"quoted\\\"\","
          "\"source\":\"LaunchBox\"},\"developer\":{\"value\":\"Studio\",\"source\":\"Manual\"},"
          "\"players\":{\"value\":\"1\",\"source\":\"LaunchBox\"},\"rating\":null,"
          "\"series\":{\"value\":null,\"source\":\"Hidden\"}}");
    fputc(',', file);
    entry(file, "FC/Twin.nes", "sha256-full-v1", empty_hash,
          "{\"original_title\":{\"source\":\"Other\",\"value\":\"CubeGM\"}}");
    finish(file, "FC");
    assert(lookup(&cache, "roms/nes/Twin.nes", &out));
    assert(!strcmp(out.original_title, "Pok\xC3\xA9mon \xF0\x9F\x9A\x80 \"quoted\""));
    assert(!strcmp(out.provider, "LaunchBox / Manual") && !*out.rating && !*out.series);
    assert(!strcmp(out.developer, "Studio") && !strcmp(out.players, "1"));
    GameMetadataCache *same = cache;
    assert(lookup(&cache, "FC/Twin.nes", &out) && !strcmp(out.original_title, "CubeGM"));
    assert(cache == same);
    put("FC/twin.nes", "");
    assert(!lookup(&cache, "FC/twin.nes", &out));
    remove_path("FC/twin.nes", false);
    put("FC/Twin.nes", "replaced");
    assert(!lookup(&cache, "FC/Twin.nes", &out) && !*out.original_title);
    put("FC/Twin.nes", "");

    file = platform("SFC");
    entry(file, "roms/snes/Twin.sfc", "sha256-full-v1", empty_hash,
          "{\"original_title\":{\"value\":\"SNES alias\"}}");
    finish(file, "SFC");
    assert(lookup(&cache, "roms/snes/Twin.sfc", &out));
    assert(!strcmp(out.original_title, "SNES alias"));

    const char studio_null[] =
        "{\"schema_version\":1,\"platform\":\"FC\",\"games\":[{"
        "\"rom\":\"Twin.nes\",\"identity\":{\"algorithm\":\"sha256\",\"content_hash\":null},"
        "\"metadata\":{\"original_title\":\"Studio title\",\"players\":2,\"rating\":null},"
        "\"source\":{\"provider\":\"LaunchBox\",\"external_id\":null}}]}";
    put("cubegm/enhanced/metadata/FC.json", studio_null);
    assert(!lookup(&cache, "FC/Twin.nes", &out)); /* Mixed card, ambiguous basename. */
    remove_path("roms/nes/Twin.nes", false);
    game_metadata_cache_clear(&cache);
    assert(lookup(&cache, "FC/Twin.nes", &out));
    assert(!strcmp(out.original_title, "Studio title") && !strcmp(out.players, "2") &&
           !strcmp(out.provider, "LaunchBox") && !*out.rating);
    put("roms/nes/Twin.nes", "");
    file = platform("FC");
    fprintf(file, "{\"rom\":\"Twin.nes\",\"identity\":{\"algorithm\":\"sha256\","
                  "\"content_hash\":\"%s\"},\"metadata\":{\"original_title\":\"Verified\"}}",
            empty_hash);
    finish(file, "FC");
    assert(lookup(&cache, "FC/Twin.nes", &out) && !strcmp(out.original_title, "Verified"));
    put("FC/Twin.nes", "different");
    assert(!lookup(&cache, "FC/Twin.nes", &out) && !*out.original_title);
    put("FC/Twin.nes", "");

    const char *invalid[] = {
        "{\"games\":[],\"platform\":\"FC\",\"schema_version\":2}",
        "{\"games\":[],\"platform\":\"MD\",\"schema_version\":1}",
        "{\"games\":[],\"platform\":\"FC\",\"schema_version\":1,}",
        "{\"games\":[],\"platform\":\"FC\",\"schema_version\":1,\"extra\":--2}",
        "{\"games\":[],\"platform\":\"FC\",\"schema_version\":1} false"
    };
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        put("cubegm/enhanced/metadata/FC.json", invalid[i]);
        assert(!lookup(&cache, "FC/Twin.nes", &out));
    }

    file = platform("FC");
    for (int i = 0; i < 1500; i++) {
        char rom[80];
        snprintf(rom, sizeof rom, "FC/Distinct%04d.nes", i);
        entry(file, rom, "sha256-full-v1", empty_hash, "{}");
        fputc(',', file);
    }
    fprintf(file, "{\"rom\":\"FC/Twin.nes\",\"identity\":{\"method\":\"sha256-full-v1\","
                  "\"digest\":\"%s\"},\"metadata\":{\"description\":{\"value\":\"", empty_hash);
    for (int i = 0; i < 4999; i++) fputs("Z\\n", file);
    fputs("ok\",\"source\":\"Studio\"}}}", file);
    finish(file, "FC");
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    assert(lookup(&cache, "FC/Twin.nes", &out) && strlen(out.description) == 10000);
    clock_gettime(CLOCK_MONOTONIC, &end);
    printf("Indexed 1501 rows and resolved a 10000-byte description in %.2f ms (host)\n",
           (end.tv_sec - start.tv_sec) * 1000.0 + (end.tv_nsec - start.tv_nsec) / 1000000.0);
    assert(out.description[1] == '\n' && !strcmp(out.description + 9998, "ok"));

    /* Expected digest generated by pinned Studio's rom_content_identity.observe
     * for an all-zero file of size 4 MiB + 1021 bytes. */
    file = write_path("GBA/Large.gba");
    assert(ftruncate(fileno(file), 4 * 1024 * 1024 + 1021) == 0 && fclose(file) == 0);
    file = platform("GBA");
    entry(file, "GBA/Large.gba", "sha256-sampled-v1", "6e20be9578f68a32f7d8cd0f615f77b3e61bcb1c558d29adafde1eb33cf5d7d5",
          "{\"genre\":{\"value\":\"Puzzle\",\"source\":\"Studio\"}}");
    finish(file, "GBA");
    assert(lookup(&cache, "GBA/Large.gba", &out) && !strcmp(out.genre, "Puzzle"));
    char large[256];
    path(large, "GBA/Large.gba");
    file = fopen(large, "rb+");
    assert(file && fputc('x', file) == 'x' && fclose(file) == 0);
    assert(!lookup(&cache, "GBA/Large.gba", &out));

    game_metadata_cache_clear(&cache);
    assert(!cache);
    remove_path("GBA/Large.gba", false);
    remove_path("roms/nes/Twin.nes", false);
    remove_path("roms/snes/Twin.sfc", false);
    remove_path("FC/Twin.nes", false);
    remove_path("cubegm/enhanced/metadata/FC.json", false);
    remove_path("cubegm/enhanced/metadata/SFC.json", false);
    remove_path("cubegm/enhanced/metadata/GBA.json", false);
    for (size_t i = sizeof directories / sizeof *directories; i > 0; i--)
        remove_path(directories[i - 1], true);
    assert(rmdir(root) == 0);
    puts("PASS game_metadata");
    return 0;
}
