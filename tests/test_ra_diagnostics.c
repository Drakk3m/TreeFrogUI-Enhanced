/* Exercise the actual diagnostic Libretro adapter with a disposable SD root. */
#define RA_TEST_CARD
#define RA_CHECK_TIMEOUT_MS 250
#include "../apps/ra_diagnostics/stock_app.c"
#include <assert.h>

static bool shutdown_requested;
static unsigned held_key = 99;
static unsigned frames;
static uint16_t first[640 * 480];
static bool env(unsigned command, void *data)
{
    if (command == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT)
        return *(enum retro_pixel_format *)data == RETRO_PIXEL_FORMAT_RGB565;
    if (command == RETRO_ENVIRONMENT_SHUTDOWN) { shutdown_requested = true; return true; }
    return false;
}
static void frame(const void *data, unsigned w, unsigned h, size_t pitch)
{
    assert(data && w == 640 && h == 480 && pitch == 1280);
    if (!frames) memcpy(first, data, sizeof first);
    ++frames;
}
static void poll(void) {}
static int16_t key(unsigned port, unsigned device, unsigned index, unsigned id)
{ (void)port; (void)device; (void)index; return id == held_key; }

int main(void)
{
    retro_set_environment(env);
    retro_set_video_refresh(frame);
    retro_set_input_poll(poll);
    retro_set_input_state(key);
    retro_init();
    assert(retro_load_game(NULL));
    retro_run();
    assert(frames == 1);
    for (unsigned i = 0; i < 1000 && !rendered_result; ++i) { retro_run(); usleep(2000); }
    assert(rendered_result && saved && result.complete && result.code == 1 && !result.pass);
    assert(strstr(result.output, "profile=missing or invalid"));
    assert(memcmp(first, framebuffer, sizeof first));
    held_key = RETRO_DEVICE_ID_JOYPAD_DOWN;
    retro_run();
    assert(page == 1);
    held_key = RETRO_DEVICE_ID_JOYPAD_B;
    retro_run();
    assert(shutdown_requested);
    retro_unload_game();
    retro_deinit();
    struct result timeout = {0};
    run_check(CARD "/hang.sh", &timeout);
    assert(timeout.timed_out && !timeout.complete && !timeout.pass);
    struct result missing = {0};
    run_check(CARD "/not-present", &missing);
    assert(missing.code == 127 && !missing.pass);
    puts("PASS RGB565 startup/results, missing profile, page navigation, B exit, persistent report, timeout and missing helper");
    return 0;
}
