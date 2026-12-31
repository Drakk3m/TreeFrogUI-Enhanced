#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "game_metadata.h"
#include "game_metadata_identity.h"
#include "common/json_string.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    FILE_MAX = 32 * 1024 * 1024,
    RECORD_MAX = 128 * 1024,
    ENTRY_MAX = 100000,
    PATH_CAP = 1024,
    JSON_DEPTH = 32
};

typedef struct {
    uint64_t path_hash;
    uint32_t start, size;
} MetadataEntry;

struct GameMetadataIndex {
    FILE *file;
    struct stat file_stamp, root_stamp, rom_stamp;
    char file_path[PATH_CAP], last_rom[PATH_CAP];
    unsigned char *record;
    MetadataEntry *entries;
    size_t count, capacity;
    bool usable, last_valid;
    GameMetadata last_metadata;
};

typedef struct {
    char path[PATH_CAP], method[32], digest[65];
    bool studio;
} MetadataIdentity;

static bool json_literal(Json *json, const char *value) {
    ws(json);
    size_t length = strlen(value);
    if ((size_t)(json->end - json->p) < length || memcmp(json->p, value, length)) return false;
    json->p += length;
    return true;
}

static bool digit(unsigned char c) { return c >= '0' && c <= '9'; }

static bool json_number(Json *json) {
    const unsigned char *p = json->p, *end = json->end;
    if (p < end && *p == '-') p++;
    if (p >= end || !digit(*p)) return false;
    if (*p++ != '0') while (p < end && digit(*p)) p++;
    if (p < end && *p == '.') {
        p++;
        if (p >= end || !digit(*p)) return false;
        while (p < end && digit(*p)) p++;
    }
    if (p < end && (*p == 'e' || *p == 'E')) {
        p++;
        if (p < end && (*p == '+' || *p == '-')) p++;
        if (p >= end || !digit(*p)) return false;
        while (p < end && digit(*p)) p++;
    }
    json->p = p;
    return true;
}

static bool json_skip(Json *json, unsigned depth) {
    ws(json);
    if (depth > JSON_DEPTH || json->p == json->end) return false;
    unsigned char c = *json->p;
    if (c == '"') return string(json, NULL, 0);
    if (c == 't') return json_literal(json, "true");
    if (c == 'f') return json_literal(json, "false");
    if (c == 'n') return json_literal(json, "null");
    if (c != '{' && c != '[') return json_number(json);
    json->p++;
    unsigned char end = c == '{' ? '}' : ']';
    if (take(json, end)) return true;
    do {
        if (c == '{' && (!string(json, NULL, 0) || !take(json, ':'))) return false;
        if (!json_skip(json, depth + 1)) return false;
        if (take(json, end)) return true;
    } while (take(json, ','));
    return false;
}

static bool json_key(Json *json, char *out, size_t size) {
    return string(json, out, size) && take(json, ':');
}

static bool safe_relative(const char *path) {
    const char *part = path;
    for (const unsigned char *p = (const unsigned char *)path; ; p++) {
        if (*p == '/' || !*p) {
            size_t length = (const char *)p - part;
            if (!length || (length == 1 && part[0] == '.') ||
                (length == 2 && part[0] == '.' && part[1] == '.')) return false;
            if (!*p) return true;
            part = (const char *)p + 1;
        } else if (*p < 0x20 || *p == 0x7f || *p == '\\' || *p == ':') return false;
    }
}

static bool parse_identity(Json *json, MetadataIdentity *id) {
    if (!take(json, '{')) return false;
    unsigned seen = 0;
    do {
        char key[64];
        if (!json_key(json, key, sizeof key)) return false;
        if (!strcmp(key, "method")) {
            if ((seen & 1) || !string(json, id->method, sizeof id->method)) return false;
            seen |= 1;
        } else if (!strcmp(key, "digest")) {
            if ((seen & 2) || !string(json, id->digest, sizeof id->digest)) return false;
            seen |= 2;
        } else if (!strcmp(key, "algorithm")) {
            char algorithm[16];
            if ((seen & 4) || !string(json, algorithm, sizeof algorithm) ||
                strcmp(algorithm, "sha256")) return false;
            seen |= 4;
        } else if (!strcmp(key, "content_hash")) {
            if (seen & 8) return false;
            id->digest[0] = 0;
            if (!json_literal(json, "null") &&
                (!string(json, id->digest, sizeof id->digest) || !id->digest[0])) return false;
            seen |= 8;
        } else if (!json_skip(json, 0)) return false;
        if (take(json, '}')) {
            id->studio = seen == 12;
            if (id->studio) strcpy(id->method, "sha256-full-v1");
            return (seen == 3 || id->studio) &&
                ((id->studio && !id->digest[0]) ||
                 (strlen(id->digest) == 64 && strspn(id->digest, "0123456789abcdef") == 64));
        }
    } while (take(json, ','));
    return false;
}

static void add_provider(char *providers, size_t cap, const char *source) {
    if (!*source) return;
    size_t len = strlen(source);
    size_t used = strlen(providers);
    const char *start = providers;
    while (*start) {
        const char *next = strstr(start, " / ");
        size_t size = next ? (size_t)(next - start) : strlen(start);
        if (size == len && !memcmp(start, source, len)) return;
        if (!next) break;
        start = next + 3;
    }
    if (used + len + (used ? 3u : 0u) < cap)
        snprintf(providers + used, cap - used, "%s%s", used ? " / " : "", source);
}

static bool metadata_field(Json *json, char *out, size_t cap,
                           char *providers, size_t providers_cap, bool multiline, bool players) {
    char provider[321] = "";
    if (json_literal(json, "null")) return true;
    ws(json);
    if (json->p == json->end) return false;
    if (*json->p == '"') {
        if (!string(json, out, cap)) return false;
        for (char *p = out; *p; p++)
            if ((unsigned char)*p < 0x20 && (!multiline || *p != '\n')) *p = ' ';
        return true;
    }
    if (players && digit(*json->p)) {
        const unsigned char *start = json->p;
        if (!json_number(json)) return false;
        size_t len = json->p - start;
        if (len >= cap) return false;
        for (size_t i = 0; i < len; i++) if (!digit(start[i])) return false;
        memcpy(out, start, len);
        out[len] = 0;
        return true;
    }
    if (!take(json, '{')) return false;
    if (take(json, '}')) return true;
    unsigned seen = 0;
    do {
        char member[64];
        if (!json_key(json, member, sizeof member)) return false;
        if (!strcmp(member, "value")) {
            if (seen & 1) return false;
            seen |= 1;
            if (!json_literal(json, "null") && !string(json, out, cap)) return false;
        } else if (!strcmp(member, "source")) {
            if (seen & 2) return false;
            seen |= 2;
            if (!json_literal(json, "null") && !string(json, provider, sizeof provider)) return false;
        } else if (!json_skip(json, 0)) return false;
        if (take(json, '}')) {
            /* Controls allowed via JSON escapes are presentation whitespace.
             * Preserve line breaks for Description, never for an inline row. */
            for (char *p = out; *p; p++) {
                if (multiline && *p == '\r') *p = '\n';
                if ((unsigned char)*p < 0x20 && (!multiline || *p != '\n')) *p = ' ';
            }
            if (*out && !strpbrk(provider, "\r\n\t\b\f")) add_provider(providers, providers_cap, provider);
            return true;
        }
    } while (take(json, ','));
    return false;
}

static bool parse_metadata(Json *json, GameMetadata *out) {
    static const struct {
        const char *key;
        size_t offset, cap;
    } fields[] = {
#define FIELD(key) {#key, offsetof(GameMetadata, key), sizeof(((GameMetadata *)0)->key)}
        FIELD(original_title), FIELD(release_date), FIELD(developer), FIELD(publisher),
        FIELD(genre), FIELD(players), FIELD(rating), FIELD(series), FIELD(region),
        FIELD(description)
#undef FIELD
    };
    if (!take(json, '{')) return false;
    if (take(json, '}')) return true;
    unsigned seen = 0;
    do {
        char key[64];
        if (!json_key(json, key, sizeof key)) return false;
        size_t i;
        for (i = 0; i < sizeof fields / sizeof *fields; i++)
            if (!strcmp(fields[i].key, key)) break;
        if (i == sizeof fields / sizeof *fields) {
            if (!json_skip(json, 0)) return false;
        } else {
            if ((seen & (1u << i)) ||
                !metadata_field(json, (char *)out + fields[i].offset, fields[i].cap,
                                out->provider, sizeof out->provider, !strcmp(key, "description"), !strcmp(key, "players")))
                return false;
            seen |= 1u << i;
        }
        if (take(json, '}')) return true;
    } while (take(json, ','));
    return false;
}

static bool parse_record(const unsigned char *data, size_t size, MetadataIdentity *id,
                         GameMetadata *out) {
    Json json = {data, data + size};
    char provider[96] = "";
    if (!take(&json, '{')) return false;
    unsigned seen = 0;
    do {
        char key[64];
        if (!json_key(&json, key, sizeof key)) return false;
        if (!strcmp(key, "rom")) {
            if ((seen & 1) || !string(&json, id->path, sizeof id->path) ||
                !safe_relative(id->path)) return false;
            seen |= 1;
        } else if (!strcmp(key, "identity")) {
            if ((seen & 2) || !parse_identity(&json, id)) return false;
            seen |= 2;
        } else if (!strcmp(key, "metadata")) {
            ws(&json);
            if ((seen & 4) || json.p == json.end || *json.p != '{' ||
                !(out ? parse_metadata(&json, out) : json_skip(&json, 0))) return false;
            seen |= 4;
        } else if (out && !strcmp(key, "source") && take(&json, '{')) {
            if (!take(&json, '}')) {
                do {
                    char member[64];
                    if (!json_key(&json, member, sizeof member)) return false;
                    if (!strcmp(member, "provider")) {
                        if (!json_literal(&json, "null") &&
                            !string(&json, provider, sizeof provider)) return false;
                    } else if (!json_skip(&json, 0)) return false;
                } while (take(&json, ','));
                if (!take(&json, '}')) return false;
            }
        } else if (!json_skip(&json, 0)) return false;
        if (take(&json, '}')) {
            if (out && !strpbrk(provider, "\r\n\t\b\f"))
                add_provider(out->provider, sizeof out->provider, provider);
            ws(&json);
            return seen == 7 && json.p == json.end;
        }
    } while (take(&json, ','));
    return false;
}

static bool json_space(int c) { return c == ' ' || c == '\r' || c == '\n' || c == '\t'; }

typedef struct {
    FILE *file;
    size_t remaining;
} MetadataInput;

static int file_get(MetadataInput *input) {
    if (!input->remaining) return EOF;
    int c = fgetc(input->file);
    if (c != EOF) input->remaining--;
    return c;
}

static void file_put_back(MetadataInput *input, int c) {
    if (ungetc(c, input->file) != EOF) input->remaining++;
}

static int file_peek(MetadataInput *input) {
    int c;
    do { c = file_get(input); } while (json_space(c));
    if (c != EOF) file_put_back(input, c);
    return c;
}

static bool file_take(MetadataInput *input, int c) {
    if (file_peek(input) != c) return false;
    file_get(input);
    return true;
}

/* Collect one bounded value; the memory parser subsequently validates its
 * grammar, nesting, UTF-8 and escapes. Opening a 32 MiB platform never
 * allocates a 32 MiB input buffer. */
static size_t read_value(MetadataInput *input, unsigned char *out, size_t capacity) {
    int first = file_peek(input);
    if (first == EOF) return 0;
    bool container = first == '{' || first == '[';
    bool quoted = false, escaped = false;
    unsigned depth = 0;
    size_t size = 0;
    for (;;) {
        int c = file_get(input);
        if (c == EOF) return !quoted && !depth && !ferror(input->file) ? size : 0;
        if (size && !container && first != '"' &&
            (json_space(c) || c == ',' || c == '}' || c == ']')) {
            file_put_back(input, c);
            return size;
        }
        if (size >= capacity) return 0;
        out[size++] = (unsigned char)c;
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') {
                quoted = false;
                if (!container) return size;
            }
        } else if (c == '"') quoted = true;
        else if (c == '[' || c == '{') {
            if (++depth > JSON_DEPTH) return 0;
        } else if (container && (c == ']' || c == '}') && --depth == 0) return size;
    }
}

static uint64_t path_hash(const char *path) {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        unsigned char c = *p >= 'A' && *p <= 'Z' ? *p + 'a' - 'A' : *p;
        hash = (hash ^ c) * UINT64_C(1099511628211);
    }
    return hash;
}

static int compare_entry(const void *left, const void *right) {
    uint64_t a = ((const MetadataEntry *)left)->path_hash;
    uint64_t b = ((const MetadataEntry *)right)->path_hash;
    return (a > b) - (a < b);
}

static bool add_entry(GameMetadataCache *cache, MetadataEntry entry) {
    if (cache->count == ENTRY_MAX) return false;
    if (cache->count == cache->capacity) {
        size_t capacity = cache->capacity ? cache->capacity * 2 : 256;
        if (capacity > ENTRY_MAX) capacity = ENTRY_MAX;
        MetadataEntry *grown = realloc(cache->entries, capacity * sizeof *grown);
        if (!grown) return false;
        cache->entries = grown;
        cache->capacity = capacity;
    }
    cache->entries[cache->count++] = entry;
    return true;
}

static bool index_games(GameMetadataCache *cache, MetadataInput *input) {
    if (!file_take(input, '[')) return false;
    if (file_take(input, ']')) return true;
    do {
        if (file_peek(input) != '{') return false;
        size_t start = (size_t)cache->file_stamp.st_size - input->remaining;
        size_t size = read_value(input, cache->record, RECORD_MAX);
        MetadataIdentity id;
        if (!size || !parse_record(cache->record, size, &id, NULL) ||
            !add_entry(cache, (MetadataEntry){path_hash(id.path), (uint32_t)start, (uint32_t)size}))
            return false;
        if (file_take(input, ']')) return true;
    } while (file_take(input, ','));
    return false;
}

static bool index_document(GameMetadataCache *cache, const char *platform) {
    MetadataInput stream = {cache->file, (size_t)cache->file_stamp.st_size};
    MetadataInput *input = &stream;
    if (!file_take(input, '{')) return false;
    unsigned seen = 0;
    do {
        char key[64];
        size_t size = read_value(input, cache->record, RECORD_MAX);
        Json json = {cache->record, cache->record + size};
        if (!string(&json, key, sizeof key) || json.p != json.end || !file_take(input, ':'))
            return false;
        if (!strcmp(key, "games")) {
            if ((seen & 1) || !index_games(cache, input)) return false;
            seen |= 1;
        } else {
            size = read_value(input, cache->record, RECORD_MAX);
            json = (Json){cache->record, cache->record + size};
            if (!strcmp(key, "schema_version")) {
                if ((seen & 2) || size != 1 || cache->record[0] != '1') return false;
                seen |= 2;
            } else if (!strcmp(key, "platform")) {
                char declared[64];
                if ((seen & 4) || !string(&json, declared, sizeof declared) ||
                    json.p != json.end || strcmp(declared, platform)) return false;
                seen |= 4;
            } else if (!json_skip(&json, 0) || json.p != json.end) return false;
        }
        if (file_take(input, '}')) return seen == 7 && file_peek(input) == EOF && !input->remaining && !ferror(input->file);
    } while (file_take(input, ','));
    return false;
}

void game_metadata_cache_clear(GameMetadataCache **handle) {
    GameMetadataCache *cache = *handle;
    if (!cache) return;
    if (cache->file) fclose(cache->file);
    free(cache->record);
    free(cache->entries);
    free(cache);
    *handle = NULL;
}

/* Match Studio's no-symlink rule and keep the opened file beneath the supplied
 * root. Never derive a path to open from an untrusted metadata record. */
static int open_platform(const char *root, const char *platform) {
    int dir = open(root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0) return -1;
    static const char *const parts[] = {"cubegm", "enhanced", "metadata"};
    for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) {
        int next = openat(dir, parts[i], O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        close(dir);
        if (next < 0) return -1;
        dir = next;
    }
    char name[80];
    snprintf(name, sizeof name, "%s.json", platform);
    int file = openat(dir, name, O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    close(dir);
    return file;
}

static GameMetadataCache *load_index(const char *root, const char *platform,
                                     const char *path, const struct stat *stamp,
                                     const struct stat *root_stamp) {
    GameMetadataCache *cache = calloc(1, sizeof *cache);
    if (!cache) return NULL;
    snprintf(cache->file_path, sizeof cache->file_path, "%s", path);
    cache->file_stamp = *stamp;
    cache->root_stamp = *root_stamp;
    if (stamp->st_size <= 0 || stamp->st_size > FILE_MAX) return cache;
    int fd = open_platform(root, platform);
    if (fd < 0) return cache;
    struct stat observed, after;
    if (fstat(fd, &observed) || !metadata_same_file(stamp, &observed)) {
        close(fd);
        return cache;
    }
    cache->file = fdopen(fd, "rb");
    if (!cache->file) { close(fd); return cache; }
    cache->record = malloc(RECORD_MAX);
    cache->usable = cache->record && index_document(cache, platform) &&
                    fstat(fd, &after) == 0 && metadata_same_file(stamp, &after);
    if (cache->usable) {
        if (cache->count > 1)
            qsort(cache->entries, cache->count, sizeof *cache->entries, compare_entry);
    } else {
        fclose(cache->file);
        cache->file = NULL;
        free(cache->entries);
        cache->entries = NULL;
        free(cache->record);
        cache->record = NULL;
    }
    return cache;
}

static bool read_entry(GameMetadataCache *cache, const MetadataEntry *entry,
                       MetadataIdentity *id, GameMetadata *out) {
    return !fseeko(cache->file, (off_t)entry->start, SEEK_SET) &&
           fread(cache->record, 1, entry->size, cache->file) == entry->size &&
           parse_record(cache->record, entry->size, id, out);
}

/* Studio emits null when it has only a sampled content identity. In that
 * case accept a direct platform child only if its name is unambiguous across
 * the present CubeGM and TreeFrogUI aliases. This lookup runs on the worker. */
static bool unique_studio_name(const char *root, const char *relative, const char *name) {
    const char *platform = !strncmp(relative, "roms/", 5) ? relative + 5 : relative;
    if (strchr(platform, '/') + 1 != name) return false;
    char canonical[64];
    if (!metadata_platform(relative, canonical)) return false;
    const char *prefixes[] = {"", "roms/"};
    for (size_t layout = 0; layout < 2; layout++) {
        char base[PATH_CAP];
        int length = snprintf(base, sizeof base, "%s/%s", root, prefixes[layout]);
        if (length < 0 || (size_t)length >= sizeof base) return false;
        DIR *dir = opendir(base);
        if (!dir && (errno == ENOENT || errno == ENOTDIR)) continue;
        if (!dir) return false;
        bool safe = true;
        unsigned visited = 0;
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (++visited > 4096) { safe = false; break; }
            char candidate[PATH_CAP], id[64];
            length = snprintf(candidate, sizeof candidate, "%s%s/%s",
                              prefixes[layout], entry->d_name, name);
            if (length < 0 || (size_t)length >= sizeof candidate ||
                !strcmp(candidate, relative) || !safe_relative(candidate) ||
                !metadata_platform(candidate, id) || strcmp(id, canonical)) continue;
            char absolute[PATH_CAP];
            length = snprintf(absolute, sizeof absolute, "%s/%s", root, candidate);
            struct stat stamp;
            if (length < 0 || (size_t)length >= sizeof absolute ||
                lstat(absolute, &stamp) == 0 || (errno != ENOENT && errno != ENOTDIR)) {
                safe = false;
                break;
            }
        }
        closedir(dir);
        if (!safe) return false;
    }
    return true;
}

static bool select_record(GameMetadataCache *cache, const char *root, const char *relative,
                          const char *rom, GameMetadata *out) {
    const char *folder_end = strchr(relative, '/');
    if (!folder_end) return false;
    const char *basename = strrchr(relative, '/') + 1;
    const char *keys[] = {relative, basename};
    for (size_t key = 0; key < 2; key++) {
        uint64_t hash = path_hash(keys[key]);
        size_t low = 0, high = cache->count;
        while (low < high) {
            size_t mid = low + (high - low) / 2;
            if (cache->entries[mid].path_hash < hash) low = mid + 1;
            else high = mid;
        }
        const MetadataEntry *match = NULL;
        MetadataIdentity id;
        for (size_t i = low; i < cache->count && cache->entries[i].path_hash == hash; i++) {
            const MetadataEntry *entry = &cache->entries[i];
            if (!read_entry(cache, entry, &id, NULL)) return false;
            if (strcmp(id.path, keys[key]) || id.studio != (key == 1)) continue;
            if (match) return false;
            match = entry;
        }
        if (!match) continue;
        if (!read_entry(cache, match, &id, out)) return false;
        if (id.studio && !id.digest[0])
            return unique_studio_name(root, relative, basename);
        return metadata_identity(rom, id.method, id.digest);
    }
    return false;
}

bool game_metadata_lookup(GameMetadataCache **handle, const char *root,
                          const char *absolute, GameMetadata *out) {
    memset(out, 0, sizeof *out);
    size_t root_len = strlen(root);
    if (!root_len || strncmp(root, absolute, root_len) || absolute[root_len] != '/')
        return false;
    const char *relative = absolute + root_len + 1;
    char platform[64], path[PATH_CAP];
    if (strlen(relative) >= PATH_CAP || !safe_relative(relative) ||
        !metadata_platform(relative, platform)) return false;
    int n = snprintf(path, sizeof path, "%s/cubegm/enhanced/metadata/%s.json", root, platform);
    struct stat stamp, root_stamp, rom_stamp, after;
    if (n < 0 || (size_t)n >= sizeof path || stat(root, &root_stamp) ||
        lstat(path, &stamp) || !S_ISREG(stamp.st_mode)) {
        game_metadata_cache_clear(handle);
        return false;
    }
    if (!*handle || strcmp((*handle)->file_path, path) ||
        !metadata_same_file(&(*handle)->file_stamp, &stamp) ||
        (*handle)->root_stamp.st_dev != root_stamp.st_dev ||
        (*handle)->root_stamp.st_ino != root_stamp.st_ino) {
        game_metadata_cache_clear(handle);
        *handle = load_index(root, platform, path, &stamp, &root_stamp);
    }
    GameMetadataCache *cache = *handle;
    if (!cache || !cache->usable || lstat(absolute, &rom_stamp) || !S_ISREG(rom_stamp.st_mode))
        return false;
    if (!strcmp(cache->last_rom, relative) && metadata_same_file(&cache->rom_stamp, &rom_stamp)) {
        if (cache->last_valid) *out = cache->last_metadata;
        return cache->last_valid;
    }
    cache->last_valid = select_record(cache, root, relative, absolute, out) &&
        lstat(path, &after) == 0 && metadata_same_file(&stamp, &after) &&
        lstat(absolute, &after) == 0 && metadata_same_file(&rom_stamp, &after);
    snprintf(cache->last_rom, sizeof cache->last_rom, "%s", relative);
    cache->rom_stamp = rom_stamp;
    if (cache->last_valid) cache->last_metadata = *out;
    else memset(out, 0, sizeof *out);
    return cache->last_valid;
}
