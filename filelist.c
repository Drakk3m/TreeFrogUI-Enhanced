#define _POSIX_C_SOURCE 200809L
#include "filelist.h"

#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Every byte may be represented as an escaped quote. */
enum { EXTRA_COLUMNS = 16 };
#define ROW_BYTES ((3 + EXTRA_COLUMNS) * (2 * FILELIST_MAX_FIELD + 3) + 5)

static bool utf8_field(const char *field) {
    const unsigned char *p = (const unsigned char *)field;
    while (*p) {
        unsigned lead = *p++;
        if (lead < 0x20 || lead == 0x7f) return false;
        if (lead < 0x80) continue;
        if (lead < 0xc2 || lead > 0xf4) return false;
        unsigned n = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
        if ((lead == 0xc2 && *p < 0xa0) ||
            (lead == 0xe0 && *p < 0xa0) || (lead == 0xed && *p >= 0xa0) ||
            (lead == 0xf0 && *p < 0x90) || (lead == 0xf4 && *p >= 0x90)) return false;
        while (n--) {
            if ((*p & 0xc0) != 0x80) return false;
            p++;
        }
    }
    return true;
}

static bool read_field(const char **cursor, char output[FILELIST_MAX_FIELD + 1]) {
    const char *p = *cursor;
    bool quoted = *p == '"';
    size_t size = 0;
    if (quoted) p++;
    while (*p && (quoted || *p != ',')) {
        char value = *p++;
        if (value == '"') {
            if (!quoted) return false;
            if (*p != '"') {
                quoted = false;
                break;
            }
            p++;
        }
        if (size == FILELIST_MAX_FIELD) return false;
        output[size++] = value;
    }
    if (quoted || (*p && *p != ',')) return false;
    output[size] = 0;
    *cursor = p;
    return true;
}

static void read_row(char *row, size_t bytes, bool first, bool *has_header,
                     filelist_accept_fn accept, void *context) {
    if (bytes && row[bytes - 1] == '\r') bytes--;
    row[bytes] = 0;
    const char *p = row;
    if (first && bytes >= 3 && !memcmp(row, "\xef\xbb\xbf", 3)) p += 3;
    char filename[FILELIST_MAX_FIELD + 1], title[FILELIST_MAX_FIELD + 1];
    char third[FILELIST_MAX_FIELD + 1];
    if (!read_field(&p, filename) || *p != ',') return;
    p++;
    if (!read_field(&p, title) || *p != ',') return;
    p++;
    if (!read_field(&p, third)) return;
    bool header = first && !strcmp(filename, "Rom.ext") &&
                  !strcmp(title, "Display Title") && !strcmp(third, "ChineseTitle");
    if (header) {
        *has_header = true;
        return;
    }
    if (!filename[0] || !strcmp(filename, ".") || !strcmp(filename, "..") ||
        strpbrk(filename, "/\\:") || !utf8_field(filename) ||
        !utf8_field(title) || !utf8_field(third)) return;
    /* A legacy header may declare extra columns. Studio migrates those;
     * only the display-title columns are consumed here. */
    if (*p && !*has_header) return;
    accept(context, filename, title);
}

bool filelist_read(const char *path, filelist_accept_fn accept, void *context) {
    int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return false;
    struct stat info;
    if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0 ||
        info.st_size > FILELIST_MAX_BYTES) {
        close(fd);
        return false;
    }
    FILE *file = fdopen(fd, "rb");
    if (!file) { close(fd); return false; }

    char row[ROW_BYTES];
    size_t total = 0, used = 0;
    bool first = true, invalid = false;
    bool has_header = false;
    int ch;
    while ((ch = fgetc(file)) != EOF) {
        if (++total > FILELIST_MAX_BYTES) break;
        if (ch == '\n') {
            if (!invalid) read_row(row, used, first, &has_header, accept, context);
            first = false;
            invalid = false;
            used = 0;
        } else if (ch == 0 || used == sizeof row - 1) {
            invalid = true;
        } else if (!invalid) {
            row[used++] = (char)ch;
        }
    }
    bool complete = ch == EOF && !ferror(file) && total == (size_t)info.st_size;
    if (complete && !invalid && used) read_row(row, used, first, &has_header, accept, context);
    if (fclose(file) != 0) complete = false;
    return complete;
}
