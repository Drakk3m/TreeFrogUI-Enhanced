#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "font.h"

#ifndef RA_TEST
#define CARD "/mnt/sdcard"
#define CHECK CARD "/roms/ports/.ra-kernel-stock/run.sh"
#define REPORTS CARD "/RA-diagnostics-reports"
#endif

enum { CAPTURE = 8192, COLS = 58, PAGE = 11 };
struct result {
    char output[CAPTURE + 1], error[CAPTURE + 1];
    int code, signal, capture_error;
    bool complete, pass;
};

static bool collect(FILE *stream, char *text)
{
    rewind(stream);
    size_t size = fread(text, 1, CAPTURE, stream);
    text[size] = 0;
    return !ferror(stream) && fgetc(stream) == EOF && !ferror(stream);
}

static void run_check(const char *binary, struct result *r)
{
    r->code = -1;
    FILE *output = tmpfile(), *error = tmpfile();
    if (!output || !error) {
        r->capture_error = errno;
        goto done;
    }
    pid_t child = fork();
    if (!child) {
        if (dup2(fileno(output), STDOUT_FILENO) < 0 ||
            dup2(fileno(error), STDERR_FILENO) < 0) _exit(125);
        fclose(output);
        fclose(error);
        execl(binary, binary, (char *)NULL);
        int reason = errno;
        dprintf(STDERR_FILENO, "Cannot execute ra-seal-diag: errno=%d (%s)\n",
                reason, strerror(reason));
        _exit(reason == ENOENT ? 127 : 126);
    }
    if (child < 0) {
        r->capture_error = errno;
        goto done;
    }
    int status;
    pid_t waited;
    do { waited = waitpid(child, &status, 0); } while (waited < 0 && errno == EINTR);
    if (waited < 0) {
        r->capture_error = errno;
        goto done;
    }
    if (WIFEXITED(status)) r->code = WEXITSTATUS(status);
    if (WIFSIGNALED(status)) r->signal = WTERMSIG(status);
    bool full_output = collect(output, r->output);
    bool full_error = collect(error, r->error);
    r->complete = full_output && full_error;
    unsigned passed = 0;
    const char *line = r->output;
    while ((line = strstr(line, " result=PASS\n"))) {
        ++passed;
        ++line;
    }
    r->pass = r->code == 0 && r->complete && passed == 2 &&
              !strstr(r->output, "result=FAIL") && !*r->error;
done:
    if (output) fclose(output);
    if (error) fclose(error);
}

static bool write_report(const char *folder, const struct result *r, char path[512])
{
    if (mkdir(folder, 0700) && errno != EEXIST) return false;
    int dir = open(folder, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir < 0) return false;
    int n = snprintf(path, 512, "%s/ra-seal-XXXXXX.txt", folder);
    int fd = n > 0 && n < 512 ? mkstemps(path, 4) : -1;
    if (fd < 0) { close(dir); return false; }
    FILE *report = fdopen(fd, "w");
    bool saved = false;
    if (report) {
        saved = fprintf(report, "R36SX RA diagnostics\n"
            "Seal verdict: %s\nExit code: %d\nSignal: %d\n"
            "Capture complete: %s\nCapture errno: %d\n\n"
            "[stdout]\n%s\n[stderr]\n%s\n",
            r->pass ? "PASS" : "FAIL", r->code, r->signal,
            r->complete ? "yes" : "no", r->capture_error,
            *r->output ? r->output : "(empty)",
            *r->error ? r->error : "(empty)") >= 0 &&
            fflush(report) == 0 && fsync(fd) == 0;
        if (fclose(report)) saved = false;
    } else close(fd);
    if (saved) saved = fsync(dir) == 0;
    close(dir);
    return saved;
}

#ifndef RA_TEST
static bool card_mounted(void)
{
    FILE *mounts = fopen("/proc/mounts", "r");
    if (!mounts) return false;
    char line[2048], mountpoint[512], flags[512];
    bool writable = false;
    while (fgets(line, sizeof line, mounts)) {
        if (sscanf(line, "%*s %511s %*s %511s", mountpoint, flags) != 2 ||
            strcmp(mountpoint, CARD)) continue;
        char *rest;
        for (char *flag = strtok_r(flags, ",", &rest); flag; flag = strtok_r(NULL, ",", &rest))
            if (!strcmp(flag, "rw")) writable = true;
    }
    fclose(mounts);
    return writable;
}

static struct fb_var_screeninfo var;
static struct fb_fix_screeninfo fix;
static unsigned char *pixels;
static unsigned bpp;

static bool field(struct fb_bitfield channel)
{
    return channel.length > 0 && channel.length <= 8 &&
           channel.offset <= var.bits_per_pixel - channel.length && !channel.msb_right;
}

static bool screen_open(void)
{
    int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;
    bool ok = !ioctl(fd, FBIOGET_VSCREENINFO, &var) && !ioctl(fd, FBIOGET_FSCREENINFO, &fix) &&
        fix.type == FB_TYPE_PACKED_PIXELS && (var.bits_per_pixel == 16 || var.bits_per_pixel == 32) &&
        var.xres >= 320 && var.yres >= 240 && var.xres <= 1920 && var.yres <= 1920 &&
        field(var.red) && field(var.green) && field(var.blue);
    bpp = var.bits_per_pixel / 8;
    uint64_t x_end = (uint64_t)var.xoffset + var.xres, y_end = (uint64_t)var.yoffset + var.yres;
    ok = ok && x_end <= var.xres_virtual && y_end <= var.yres_virtual &&
         x_end * bpp <= fix.line_length &&
         (y_end - 1) * fix.line_length + x_end * bpp <= fix.smem_len;
    void *mapping = ok ? mmap(NULL, fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0) : MAP_FAILED;
    close(fd);
    if (mapping == MAP_FAILED) return false;
    pixels = mapping;
    return true;
}

static uint32_t color(unsigned r, unsigned g, unsigned b)
{
    uint32_t result = ((r >> (8 - var.red.length)) << var.red.offset) |
        ((g >> (8 - var.green.length)) << var.green.offset) |
        ((b >> (8 - var.blue.length)) << var.blue.offset);
    if (field(var.transp)) result |= ((1u << var.transp.length) - 1) << var.transp.offset;
    return result;
}

static void rect(unsigned x, unsigned y, unsigned w, unsigned h, uint32_t ink)
{
    unsigned x1 = (x + w) * var.xres / 640, y1 = (y + h) * var.yres / 480;
    x = x * var.xres / 640;
    y = y * var.yres / 480;
    for (; y < y1 && y < var.yres; ++y)
        for (unsigned col = x; col < x1 && col < var.xres; ++col) {
            size_t offset = (size_t)(var.yoffset + y) * fix.line_length + (var.xoffset + col) * bpp;
            memcpy(pixels + offset, &ink, bpp);
        }
}

static void text(unsigned x, unsigned y, const char *message, uint32_t ink, unsigned scale)
{
    for (; *message && x < 630; ++message, x += 10 * scale) {
        unsigned glyph = (unsigned char)*message;
        if (glyph < 32 || glyph > 126) glyph = '?';
        for (unsigned dy = 0; dy < 19; ++dy)
            for (unsigned dx = 0; dx < 10; ++dx)
                if (glyphs[glyph - 32][dy] & (1u << dx))
                    rect(x + dx * scale, y + dy * scale, scale, scale, ink);
    }
}

static const char *wrapped(const char *source, char line[COLS + 1])
{
    size_t length = strcspn(source, "\n");
    if (length > COLS) length = COLS;
    memcpy(line, source, length);
    line[length] = 0;
    source += length;
    return *source == '\n' ? source + 1 : source;
}

static void draw(const struct result *r, bool saved, const char *report, size_t page)
{
    uint32_t backdrop = color(13, 22, 36), band = color(22, 38, 58);
    uint32_t ink = color(240, 247, 255);
    uint32_t status = r->pass ? color(120, 233, 155) : color(255, 135, 132);
    rect(0, 0, 640, 480, backdrop);
    rect(0, 0, 640, 114, band);
    text(24, 12, "R36SX  /  RA STOCK KERNEL PROBE", ink, 1);
    text(24, 39, r->pass ? "PASS" : "FAIL", status, 2);
    char msg[128];
    if (r->signal) snprintf(msg, sizeof msg, "Terminated by signal %d", r->signal);
    else snprintf(msg, sizeof msg, "Diagnostic exit code: %d", r->code);
    text(24, 86, msg, ink, 1);
    char combined[2 * CAPTURE + 256];
    snprintf(combined, sizeof combined, "STDOUT\n%s\nSTDERR\n%s\nCapture errno: %d / complete: %s",
             *r->output ? r->output : "(empty)", *r->error ? r->error : "(empty)",
             r->capture_error, r->complete ? "yes" : "no");
    char line[COLS + 1];
    const char *cursor = combined;
    for (size_t i = 0; i < page * PAGE && *cursor; ++i) cursor = wrapped(cursor, line);
    for (unsigned i = 0; i < PAGE && *cursor; ++i) {
        cursor = wrapped(cursor, line);
        text(24, 124 + i * 21, line, ink, 1);
    }
    rect(0, 371, 640, 109, band);
    if (saved) {
        text(24, 382, "Report saved in RA-diagnostics-reports/", ink, 1);
        text(24, 408, strrchr(report, '/') + 1, ink, 1);
    } else text(24, 382, "Report not confirmed on SD. Photograph this result.", status, 1);
    snprintf(msg, sizeof msg, "Page %zu   UP/DOWN Scroll   B/START Exit", page + 1);
    text(24, 448, msg, ink, 1);
}

static size_t last_page(const struct result *r)
{
    char combined[2 * CAPTURE + 256], line[COLS + 1];
    snprintf(combined, sizeof combined, "STDOUT\n%s\nSTDERR\n%s\nCapture errno: %d / complete: %s",
             *r->output ? r->output : "(empty)", *r->error ? r->error : "(empty)",
             r->capture_error, r->complete ? "yes" : "no");
    size_t lines = 0;
    const char *cursor = combined;
    while (*cursor) { cursor = wrapped(cursor, line); ++lines; }
    return lines ? (lines - 1) / PAGE : 0;
}

static void view(const struct result *r, bool saved, const char *path)
{
    if (!screen_open()) {
        fputs("RA Seal Diagnostic: framebuffer unavailable; check the SD report.\n", stderr);
        return;
    }
    draw(r, saved, path, 0);
    key_t key = ftok("/tmp/joy_key", 'a');
    int id = key == (key_t)-1 ? -1 : shmget(key, sizeof(uint32_t), 0444);
    void *memory = id < 0 ? (void *)-1 : shmat(id, NULL, SHM_RDONLY);
    if (memory == (void *)-1) {
        rect(0, 444, 640, 36, color(22, 38, 58));
        text(24, 448, "Controller unavailable. Returning in 15 seconds.", color(255, 185, 120), 1);
        sleep(15);
    } else {
        const volatile uint32_t *state = memory;
        uint32_t previous = *state;
        size_t page = 0, end = last_page(r);
        for (;;) {
            uint32_t now = *state, pressed = now & ~previous;
            previous = now;
            if (pressed & ((1u << 14) | (1u << 3))) break;
            size_t target = page;
            if ((pressed & (1u << 4)) && page) --target;
            if ((pressed & (1u << 6)) && page < end) ++target;
            if (target != page) draw(r, saved, path, page = target);
            usleep(25000);
        }
        shmdt(memory);
    }
    munmap(pixels, fix.smem_len);
}
#endif

int main(int argc, char **argv)
{
#ifdef RA_TEST
    if (argc != 3) return 2;
    const char *binary = argv[1], *reports = argv[2];
#else
    (void)argc;
    (void)argv;
    const char *binary = CHECK, *reports = REPORTS;
#endif
    static struct result result;
    run_check(binary, &result);
    char report[512] = "";
#ifdef RA_TEST
    bool saved = write_report(reports, &result, report);
#else
    bool saved = card_mounted() && write_report(reports, &result, report);
#endif
    fprintf(stderr, "RA Seal Diagnostic: %s; exit=%d; report=%s\n",
            result.pass ? "PASS" : "FAIL", result.code, saved ? report : "not confirmed");
#ifndef RA_TEST
    view(&result, saved, report);
#endif
    return result.pass && saved ? 0 : 1;
}
