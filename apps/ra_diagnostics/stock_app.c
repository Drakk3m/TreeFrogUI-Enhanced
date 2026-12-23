#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/resource.h>
#include <time.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "font.h"

#ifndef CARD
#define CARD "/mnt/sdcard"
#endif
#define CHECK CARD "/roms/ports/.ra-kernel-stock/run.sh"
#define REPORTS CARD "/RA-diagnostics-reports"

enum { CAPTURE = 8192, COLS = 58, PAGE = 11 };
struct result {
    char output[CAPTURE + 1], error[CAPTURE + 1];
    int code, signal, capture_error;
    bool complete, pass, timed_out;
};

static bool collect(FILE *stream, char *text)
{
    rewind(stream);
    size_t size = fread(text, 1, CAPTURE, stream);
    text[size] = 0;
    return !ferror(stream) && fgetc(stream) == EOF && !ferror(stream);
}

#ifndef RA_CHECK_TIMEOUT_MS
#define RA_CHECK_TIMEOUT_MS 12000
#endif

static long long monotonic_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return -1;
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void run_check(const char *binary, struct result *r)
{
    r->code = -1;
    FILE *output = tmpfile(), *error = tmpfile();
    if (!output || !error) {
        r->capture_error = errno;
        goto done;
    }
    int out_fd = fileno(output), err_fd = fileno(error);
    pid_t child = fork();
    if (!child) {
        setpgid(0, 0);
        struct rlimit limit = {CAPTURE + 1, CAPTURE + 1};
        if (setrlimit(RLIMIT_FSIZE, &limit) || dup2(out_fd, STDOUT_FILENO) < 0 ||
            dup2(err_fd, STDERR_FILENO) < 0) _exit(125);
        close(out_fd);
        close(err_fd);
        execl(binary, binary, (char *)NULL);
        _exit(errno == ENOENT ? 127 : 126);
    }
    if (child < 0) {
        r->capture_error = errno;
        goto done;
    }
    setpgid(child, child);
    int status = 0;
    pid_t waited = 0;
    long long start = monotonic_ms();
    while (!waited) {
        waited = waitpid(child, &status, WNOHANG);
        if (waited < 0 && errno == EINTR) { waited = 0; continue; }
        if (waited) break;
        long long now = monotonic_ms();
        if (start < 0 || now < 0 || now - start >= RA_CHECK_TIMEOUT_MS) {
            r->timed_out = true;
            kill(-child, SIGKILL);
            kill(child, SIGKILL);
            for (unsigned attempt = 0; attempt < 20 && !waited; ++attempt) {
                waited = waitpid(child, &status, WNOHANG);
                if (waited < 0 && errno == EINTR) waited = 0;
                if (!waited) usleep(10000);
            }
            break;
        }
        usleep(20000);
    }
    if (waited == child) {
        if (WIFEXITED(status)) r->code = WEXITSTATUS(status);
        if (WIFSIGNALED(status)) r->signal = WTERMSIG(status);
    } else r->capture_error = r->timed_out ? ETIMEDOUT : errno;
    bool full_output = collect(output, r->output);
    bool full_error = collect(error, r->error);
    r->complete = waited == child && !r->timed_out && full_output && full_error;
    unsigned passed = 0;
    const char *line = r->output;
    while ((line = strstr(line, " result=PASS\n"))) { ++passed; ++line; }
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
            "Capture complete: %s\nCapture errno: %d\nTimed out: %s\n\n"
            "[stdout]\n%s\n[stderr]\n%s\n",
            r->pass ? "PASS" : "FAIL", r->code, r->signal,
            r->complete ? "yes" : "no", r->capture_error, r->timed_out ? "yes" : "no",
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
#ifdef RA_TEST_CARD
    return true;
#else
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
#endif
}

#include <pthread.h>
#include "libretro.h"
static uint16_t framebuffer[640 * 480];
static retro_environment_t environment;
static retro_video_refresh_t video;
static retro_input_poll_t poll_input;
static retro_input_state_t input;
static struct result result;
static char report_path[512];
static bool saved, worker_started, ready, first_frame, rendered_result;
static pthread_t worker;
static size_t page;
static unsigned previous;

static uint32_t color(unsigned r, unsigned g, unsigned b)
{
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

static void rect(unsigned x, unsigned y, unsigned w, unsigned h, uint32_t ink)
{
    for (unsigned row = y; row < y + h && row < 480; ++row)
        for (unsigned col = x; col < x + w && col < 640; ++col)
            framebuffer[row * 640 + col] = (uint16_t)ink;
}

static void startup_log(const char *message)
{
    if (!card_mounted()) return;
    if (mkdir(REPORTS, 0700) && errno != EEXIST) return;
    int dir = open(REPORTS, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir < 0) return;
    int fd = openat(dir, "startup.log", O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd >= 0) {
        struct stat st;
        if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size < 16384) {
            dprintf(fd, "%s\n", message);
            fsync(fd);
        }
        close(fd);
    }
    close(dir);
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
    text(24, 12, "R36SX  /  RA DIAGNOSTICS", ink, 1);
    text(24, 39, r->pass ? "SEAL PASS" : "SEAL FAIL", status, 2);
    char msg[128];
    if (r->timed_out) snprintf(msg, sizeof msg, "Diagnostic timed out");
    else if (strstr(r->output, "profile=missing or invalid")) snprintf(msg, sizeof msg, "Export player from ROM Studio");
    else if (r->code == 126 || r->code == 127) snprintf(msg, sizeof msg, "Cannot execute diagnostic helper");
    else if (r->signal) snprintf(msg, sizeof msg, "Terminated by signal %d", r->signal);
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

static void *check_worker(void *unused)
{
    (void)unused;
    startup_log("check worker started");
    run_check(CHECK, &result);
    saved = card_mounted() && write_report(REPORTS, &result, report_path);
    startup_log(saved ? "report persisted" : "report could not be saved");
    __atomic_store_n(&ready, true, __ATOMIC_RELEASE);
    return NULL;
}

void retro_set_environment(retro_environment_t cb) { environment = cb; }
void retro_set_video_refresh(retro_video_refresh_t cb) { video = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_input = cb; }
void retro_set_input_state(retro_input_state_t cb) { input = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { (void)cb; }
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
void retro_init(void) { startup_log("Libretro diagnostic initialized"); }
void retro_get_system_info(struct retro_system_info *info)
{
    *info = (struct retro_system_info){"RA Diagnostics", "1.1", "sh", true, false};
}
void retro_get_system_av_info(struct retro_system_av_info *info)
{
    *info = (struct retro_system_av_info){{640, 480, 640, 480, 4.0f / 3.0f}, {60.0, 48000.0}};
}
bool retro_load_game(const struct retro_game_info *game)
{
    (void)game;
    memset(&result, 0, sizeof result);
    memset(report_path, 0, sizeof report_path);
    saved = ready = first_frame = rendered_result = false;
    page = previous = 0;
    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (!environment || !environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
        startup_log("RGB565 negotiation failed");
        return false;
    }
    rect(0, 0, 640, 480, color(13, 22, 36));
    text(24, 24, "R36SX / RA DIAGNOSTICS", color(240, 247, 255), 1);
    text(24, 90, "Checking firmware, core and profile...", color(240, 247, 255), 1);
    text(24, 448, "Please wait (up to 12 seconds)", color(255, 185, 120), 1);
    startup_log("RGB565 negotiated; waiting for first frame");
    return true;
}
void retro_run(void)
{
    if (!first_frame) {
        first_frame = true;
        video(framebuffer, 640, 480, 640 * sizeof(uint16_t));
        startup_log("first RGB565 frame submitted");
        worker_started = pthread_create(&worker, NULL, check_worker, NULL) == 0;
        if (!worker_started) {
            result.code = -1;
            strcpy(result.error, "Cannot start diagnostic worker");
            __atomic_store_n(&ready, true, __ATOMIC_RELEASE);
        }
        return;
    }
    poll_input();
    unsigned now = 0;
    const unsigned keys[] = {RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_START,
                             RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN};
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        if (input(0, RETRO_DEVICE_JOYPAD, 0, keys[i])) now |= 1u << i;
    unsigned pressed = now & ~previous;
    previous = now;
    if (__atomic_load_n(&ready, __ATOMIC_ACQUIRE)) {
        if (!rendered_result) {
            rendered_result = true;
            draw(&result, saved, report_path, page);
            startup_log("result frame prepared");
        }
        if (pressed & 3u) { environment(RETRO_ENVIRONMENT_SHUTDOWN, NULL); return; }
        size_t next = page;
        if ((pressed & 4u) && next) --next;
        if ((pressed & 8u) && next < last_page(&result)) ++next;
        if (next != page) draw(&result, saved, report_path, page = next);
    }
    video(framebuffer, 640, 480, 640 * sizeof(uint16_t));
}
void retro_unload_game(void)
{
    if (worker_started) { pthread_join(worker, NULL); worker_started = false; }
    startup_log("Libretro diagnostic unloaded");
}
void retro_deinit(void) { if (worker_started) retro_unload_game(); }
void retro_reset(void) {}
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *data, size_t size) { (void)data; (void)size; return false; }
bool retro_unserialize(const void *data, size_t size) { (void)data; (void)size; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned index, bool enabled, const char *code) { (void)index; (void)enabled; (void)code; }
bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t count)
{ (void)type; (void)info; (void)count; return false; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
#else
int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    static struct result result;
    run_check(argv[1], &result);
    char path[512] = "";
    bool saved = write_report(argv[2], &result, path);
    return result.pass && saved ? 0 : 1;
}
#endif
