#ifndef FROGUI_GAME_METADATA_IDENTITY_H
#define FROGUI_GAME_METADATA_IDENTITY_H

#include <stdbool.h>
/* The stock SDK builds OpenSSL 1.1; use its stable streaming SHA-256 API. */
#ifndef OPENSSL_API_COMPAT
#define OPENSSL_API_COMPAT 0x10100000L
#endif
#include <openssl/sha.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

/* Portable catalog IDs derived from Studio be3418f's adapter mappings.
 * Core routing and RetroAchievements platform identity are independent. */
static bool metadata_platform(const char *relative, char out[64]) {
    static const struct { const char *folder, *id; } aliases[] = {
        {"A26", "ATARI"},
        {"A78", "ATARI"},
        {"FDS", "FC"},
        {"GBAC", "GBA"},
        {"GBAV", "GBA"},
        {"GEOLITH", "NEOGEO"},
        {"GPGX", "MD"},
        {"MGBA", "GBA"},
        {"NES", "FC"},
        {"NESQ", "FC"},
        {"NEST", "FC"},
        {"PS1", "PS"},
        {"PS1R", "PS"},
        {"PSX", "PS"},
        {"QPSX", "PS"},
        {"SEGA", "MD"},
        {"SNES", "SFC"},
        {"SNES02", "SFC"},
        {"SNESZ", "SFC"},
        {"WSWAN", "WS"},
    }, tree_aliases[] = {
        {"AMSTRADB", "AMSTRAD"},
        {"ARDUOUS", "ARDUBOY"},
        {"ATARI-ST", "ATARI_ST"},
        {"C64F", "C64"},
        {"C64FC", "C64"},
        {"C64SC", "C64"},
        {"COL", "COLECO"},
        {"CPS1", "MAME"},
        {"CPS2", "MAME"},
        {"CPS3", "MAME"},
        {"DBLCHERRYGB", "GB"},
        {"FAKE08", "PICO8"},
        {"GBAF", "GBA"},
        {"GBB", "GB"},
        {"GBGB", "GB"},
        {"INT", "INTELLIVISION"},
        {"JNB", "J2ME"},
        {"LOWRES-NX", "LOWRES"},
        {"M2K", "MAME"},
        {"NEOGEO", "MAME"},
        {"PCESGX", "PCE"},
        {"PICANTE8", "PICO8"},
        {"PICO286", "DOS"},
        {"POKKET", "POKEM"},
        {"PRBOOM", "DOOM"},
        {"RETRO8", "PICO8"},
        {"SEGACD", "SEGA_CD"},
        {"SPEC", "ZX"},
        {"THOM", "THOMSON"},
        {"VEC", "VECTREX"},
    };
    const bool tree = !strncasecmp(relative, "roms/", 5);
    const char *folder = tree ? relative + 5 : relative;
    const char *end = strchr(folder, '/');
    if (!end || !end[1] || end == folder || end - folder >= 64) return false;
    for (size_t i = 0; folder + i < end; i++) {
        unsigned char c = (unsigned char)folder[i];
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '-' || c == '_')) return false;
        out[i] = (char)c;
    }
    out[end - folder] = 0;
    if (tree) {
        for (size_t i = 0; i < sizeof tree_aliases / sizeof *tree_aliases; i++) {
            if (!strcmp(out, tree_aliases[i].folder)) {
                strcpy(out, tree_aliases[i].id);
                return true;
            }
        }
    }
    for (size_t i = 0; i < sizeof aliases / sizeof *aliases; i++) {
        if (!strcmp(out, aliases[i].folder)) {
            strcpy(out, aliases[i].id);
            break;
        }
    }
    return true;
}

static bool metadata_same_file(const struct stat *before, const struct stat *after) {
    return before->st_dev == after->st_dev && before->st_ino == after->st_ino &&
           before->st_size == after->st_size &&
           before->st_mtim.tv_sec == after->st_mtim.tv_sec &&
           before->st_mtim.tv_nsec == after->st_mtim.tv_nsec &&
           before->st_ctim.tv_sec == after->st_ctim.tv_sec &&
           before->st_ctim.tv_nsec == after->st_ctim.tv_nsec;
}

static bool metadata_hash_block(int fd, SHA256_CTX *sha, off_t offset, size_t width) {
    unsigned char bytes[16 * 1024];
    if (width > sizeof bytes) return false;
    size_t used = 0;
    while (used < width) {
        ssize_t count = pread(fd, bytes + used, width - used, offset + (off_t)used);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        used += (size_t)count;
    }
    return SHA256_Update(sha, bytes, used) == 1;
}

static bool metadata_hash_u64(SHA256_CTX *sha, uint64_t value) {
    unsigned char little[8];
    for (size_t i = 0; i < sizeof little; i++, value >>= 8)
        little[i] = (unsigned char)value;
    return SHA256_Update(sha, little, sizeof little) == 1;
}

static bool metadata_identity(const char *path, const char *method, const char *expected) {
    enum { FULL_LIMIT = 4 * 1024 * 1024, SAMPLE = 16 * 1024, POINTS = 8 };
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat before, after, named;
    unsigned char bytes[SHA256_DIGEST_LENGTH];
    SHA256_CTX sha;
    bool ok = fstat(fd, &before) == 0 && S_ISREG(before.st_mode) &&
              before.st_size >= 0 && SHA256_Init(&sha) == 1;
    if (ok && before.st_size <= FULL_LIMIT) {
        ok = !strcmp(method, "sha256-full-v1");
        for (off_t p = 0; ok && p < before.st_size; p += SAMPLE) {
            off_t remaining = before.st_size - p;
            ok = metadata_hash_block(fd, &sha, p, remaining < SAMPLE ? (size_t)remaining : SAMPLE);
        }
    } else if (ok) {
        /* sizeof includes the NUL separator in the Studio domain. */
        static const char domain[] = "R36SX-sampled-content-v1";
        ok = !strcmp(method, "sha256-sampled-v1") &&
             SHA256_Update(&sha, domain, sizeof domain) == 1 &&
             metadata_hash_u64(&sha, (uint64_t)before.st_size);
        uint64_t max_offset = (uint64_t)before.st_size - SAMPLE;
        for (unsigned i = 0; ok && i < POINTS; i++) {
            uint64_t offset = max_offset / (POINTS - 1) * i +
                              max_offset % (POINTS - 1) * i / (POINTS - 1);
            ok = metadata_hash_u64(&sha, offset) &&
                 metadata_hash_block(fd, &sha, (off_t)offset, SAMPLE);
        }
    }
    ok = ok && SHA256_Final(bytes, &sha) == 1 && fstat(fd, &after) == 0 &&
         lstat(path, &named) == 0 && metadata_same_file(&before, &after) &&
         metadata_same_file(&before, &named);
    close(fd);
    if (!ok) return false;
    static const char hex[] = "0123456789abcdef";
    char digest[SHA256_DIGEST_LENGTH * 2 + 1];
    for (size_t i = 0; i < sizeof bytes; i++) {
        digest[i * 2] = hex[bytes[i] >> 4];
        digest[i * 2 + 1] = hex[bytes[i] & 15];
    }
    digest[sizeof digest - 1] = 0;
    return !strcmp(digest, expected);
}

#endif
