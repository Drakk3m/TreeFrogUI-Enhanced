#ifndef FROGUI_JSON_STRING_H
#define FROGUI_JSON_STRING_H

#include <stdbool.h>
#include <stddef.h>

typedef struct { const unsigned char *p, *end; } Json;

static void ws(Json *j) {
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' ||
           *j->p == '\r' || *j->p == '\n')) j->p++;
}

static bool take(Json *j, unsigned char c) {
    ws(j);
    if (j->p >= j->end || *j->p != c) return false;
    j->p++;
    return true;
}

static int hex(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool put_utf8(char *out, size_t cap, size_t *n, unsigned c) {
    size_t need = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    if ((out && *n + need >= cap) || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) return false;
    if (!out) return true;
    if (need == 1) out[(*n)++] = (char)c;
    else if (need == 2) { out[(*n)++] = (char)(0xc0 | (c >> 6)); out[(*n)++] = (char)(0x80 | (c & 63)); }
    else if (need == 3) { out[(*n)++] = (char)(0xe0 | (c >> 12)); out[(*n)++] = (char)(0x80 | ((c >> 6) & 63)); out[(*n)++] = (char)(0x80 | (c & 63)); }
    else { out[(*n)++] = (char)(0xf0 | (c >> 18)); out[(*n)++] = (char)(0x80 | ((c >> 12) & 63)); out[(*n)++] = (char)(0x80 | ((c >> 6) & 63)); out[(*n)++] = (char)(0x80 | (c & 63)); }
    out[*n] = 0;
    return true;
}

static bool string(Json *j, char *out, size_t cap) {
    size_t n = 0;
    ws(j);
    if (j->p >= j->end || *j->p++ != '"') return false;
    for (;;) {
        if (j->p >= j->end) return false;
        unsigned c = *j->p++;
        if (c == '"') { if (out) out[n] = 0; return true; }
        if (c < 0x20) return false;
        if (c == '\\') {
            if (j->p >= j->end) return false;
            c = *j->p++;
            if (c == '"' || c == '\\' || c == '/') { }
            else if (c == 'b') c = '\b';
            else if (c == 'f') c = '\f';
            else if (c == 'n') c = '\n';
            else if (c == 'r') c = '\r';
            else if (c == 't') c = '\t';
            else if (c == 'u') {
                unsigned v = 0;
                for (int i = 0; i < 4; i++) { if (j->p >= j->end || hex(*j->p) < 0) return false; v = (v << 4) | (unsigned)hex(*j->p++); }
                if (v >= 0xd800 && v <= 0xdbff) {
                    if (j->end - j->p < 6 || j->p[0] != '\\' || j->p[1] != 'u') return false;
                    j->p += 2; unsigned lo = 0;
                    for (int i = 0; i < 4; i++) { if (j->p >= j->end || hex(*j->p) < 0) return false; lo = (lo << 4) | (unsigned)hex(*j->p++); }
                    if (lo < 0xdc00 || lo > 0xdfff) return false;
                    v = 0x10000 + ((v - 0xd800) << 10) + lo - 0xdc00;
                } else if (v >= 0xdc00) return false;
                if (!v || !put_utf8(out, cap, &n, v)) return false;
                continue;
            } else return false;
        }
        if (c >= 0x80) {
            /* Preserve UTF-8 bytes after checking the complete sequence. */
            size_t width = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 0;
            if (!width || c > (width == 2 ? 0xdf : width == 3 ? 0xef : 0xf4) ||
                j->end - j->p < (ptrdiff_t)(width - 1) || (out && n + width >= cap)) return false;
            unsigned code = width == 2 ? c & 31 : width == 3 ? c & 15 : c & 7;
            for (size_t i = 1; i < width; i++) {
                if ((j->p[i - 1] & 0xc0) != 0x80) return false;
                code = (code << 6) | (j->p[i - 1] & 63);
            }
            if ((width == 2 && code < 0x80) || (width == 3 && code < 0x800) ||
                (width == 4 && code < 0x10000) || code > 0x10ffff ||
                (code >= 0xd800 && code <= 0xdfff)) return false;
            if (out) {
                out[n++] = (char)c;
                for (size_t i = 1; i < width; i++) out[n++] = (char)j->p[i - 1];
                out[n] = 0;
            }
            j->p += width - 1;
            continue;
        }
        if (!put_utf8(out, cap, &n, c)) return false;
    }
}

#endif
