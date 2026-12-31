#include "frogui_libretro.c"

static bool measure_draw;
static size_t allocations, largest;
void *__real_malloc(size_t size);
void *__wrap_malloc(size_t size) {
    if (measure_draw) { allocations++; if (size > largest) largest = size; }
    return __real_malloc(size);
}


int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const char *media = getenv("FROGUI_FIXTURE_MEDIA");
    const char *language = getenv("FROGUI_FIXTURE_LANGUAGE");
    static uint16_t frame[640 * 480];
    static DirEntry platforms[] = {
        {.name="NES", .is_dir=1}, {.name="SNES", .is_dir=1}, {.name="GBA", .is_dir=1},
        {.name="MD", .is_dir=1}
    };
    static DirEntry games[] = {
        {.name="Aurora Circuit.gba"}, {.name="Tiny Atlas.gba"}, {.name="Lumen Harbor.gba"}
    };
    framebuffer = frame;
    settings_graphical_home = true;
    settings_anim = false;
    render_set_geometry(640, 480, 100);
    if (media) theme_load_from_settings("Red");
    else theme_apply(0);
    render_theme_load("vertical", NULL);
    i18n_init(language ? language : "en_US");
    font_init();
    font_set_size(23);
    long long load_start = monotonic_ms();
    enhanced_theme = theme_resource_create(argv[2], THEME_RESOURCE_CACHE_MAX);
    if (!enhanced_theme || !theme_resource_load_manifest(enhanced_theme, "theme.ini"))
        return 3;
    const char *mode = argv[1];
    bool profile = !strcmp(mode, "profile");
    bool home = profile || !strcmp(mode, "home");
    bool apps = !strcmp(mode, "apps");
    bool settings = !strcmp(mode, "settings");
    bool gallery = !strcmp(mode, "gallery");
    bool compare = media && !apps && !settings;
    bool dialog = !strcmp(mode, "dialog");
    bool menu = !strcmp(mode, "context");
    bool details = menu || !strcmp(mode, "details");
    bool favorites = !strncmp(mode, "favorites", 9);
    bool empty = strstr(mode, "empty") != NULL;
    static DirEntry applications[] = {
        {.name="activity", .is_dir=1}, {.name="usbmode", .is_dir=1},
        {.name="ebook", .is_dir=1}
    };
    input_set_raw_bit(FROG_BTN_R2, 9);
    if (compare) {
        ra_home_profile_valid = true;
        snprintf(ra_home_profile.username, sizeof ra_home_profile.username, "%s", "Studio Player");
        ra_home_local_count = 4;
        ra_home_v1_test_count = 11;
        load_ra_trophy();
    }
    if (home) {
        snprintf(platforms[0].name, sizeof platforms[0].name, "%s", "GB");
        snprintf(platforms[1].name, sizeof platforms[1].name, "%s", "NES");
        snprintf(platforms[3].name, sizeof platforms[3].name, "%s", "PSP");
        entries = platforms;
        entry_count = sizeof platforms / sizeof platforms[0];
        strcpy(current_path, ROMS_PATH);
        enhanced_home_kind = compare ? ENHANCED_HOME_PLATFORM : ENHANCED_HOME_FAVOURITES;
        selected_index = compare ? 1 : 0;
        prepare_enhanced_grid();
        if (media) {
            static SystemIcon art[4];
            static uint16_t pixels[4][250 * 250];
            static uint8_t alpha[4][250 * 250];
            static const char *files[] = {"gb.png", "nes.png", "gba.png", "psp.png"};
            for (int i = 0; i < 4; i++) {
                char path[1024];
                snprintf(path, sizeof path, "%s/%s", media, files[i]);
                Thumbnail thumb;
                if (!load_bounded_png_thumbnail(path, &thumb)) continue;
                if (thumb.width > 250 || thumb.height > 250) continue;
                size_t count = (size_t)thumb.width * thumb.height;
                memcpy(pixels[i], thumb.data, count * sizeof(uint16_t));
                memcpy(alpha[i], thumb.alpha, count);
                art[i] = (SystemIcon){.pixels=pixels[i], .alpha=alpha[i], .width=thumb.width, .height=thumb.height};
                enhanced_grid_icons[i] = &art[i];
            }
        }
        load_ra_trophy();
    } else if (apps) {
        viewing_apps = true;
        entries = applications;
        entry_count = sizeof applications / sizeof applications[0];
        selected_index = 1;
        prepare_enhanced_library(true);
    } else if (settings) {
        settings_menu_active = enhanced_settings_visit = true;
        settings_build_vis_rows();
        prepare_enhanced_settings_icons(true);
    } else {
        snprintf(current_path, sizeof current_path, "%s/GBA", ROMS_PATH);
        entries = games;
        entry_count = empty ? 0 : 3;
        selected_index = 1;
        viewing_favourites = favorites || (compare && !details && !gallery && !strcmp(mode, "library"));
        viewing_recents = !strcmp(mode, "recents");
        coverflow_first = 0;
        coverflow_last = entry_count;
        coverflow_target = 1;
        coverflow_frame = SYSTEM_CAROUSEL_FRAMES;
        coverflow_from = coverflow_visible = 1;
        prepare_cover_placeholder();
        static uint16_t covers[3][90 * 124];
        static Thumbnail thumbs[3];
        for (int card = 0; card < entry_count; card++) {
            for (int y = 0; y < 124; y++) for (int x = 0; x < 90; x++) {
                int ray = (x + y * (card + 1)) % 38;
                covers[card][y * 90 + x] = RGB565(35 + 13 * ray / 4,
                                                   70 + y / 2, 132 + x);
            }
            thumbs[card] = (Thumbnail){.data=covers[card], .width=90, .height=124};
            coverflow_images[card] = card == 0 ? NULL : &thumbs[card];
        }
        strcpy(coverflow_title_text, "Tiny Atlas");
        if (media) {
            char rom[1024];
            snprintf(rom, sizeof rom, "%s/%s", media, details ? "details.rom" : "center.rom");
            coverflow_images[1] = boxart_get(rom, true);
            snprintf(rom, sizeof rom, "%s/left.rom", media);
            coverflow_images[0] = boxart_get(rom, true);
            coverflow_images[2] = NULL;
        }

        strcpy(details_title_text, "Tiny Atlas");
        coverflow_title_width = font_measure_text(coverflow_title_text);
        strcpy(details_metadata.release_date, "1998-10-01");
        if (compare) {
            const char *title = details ? "Brave Prove" : "Castlevania III: Dracula's Curse";
            snprintf(coverflow_title_text, sizeof coverflow_title_text, "%s", title);
            snprintf(details_title_text, sizeof details_title_text, "%s", title);
            coverflow_title_width = font_measure_text(coverflow_title_text);
            snprintf(current_path, sizeof current_path, "%s/PS1", ROMS_PATH);
            strcpy(details_metadata.players, "1");
            strcpy(details_metadata.developer, "DataWest");
            strcpy(details_metadata.genre, "Action / RPG");
            strcpy(details_metadata.description, "A young explorer searches for the Crystal of Light to save Sheena and restore balance to their world.");
        }
        strcpy(enhanced_settings_navigation.state.platform_id, "GBA");
        selected_favorite = p9_rom_available = true;
        details_play_stats = (DetailsPlayStats){ .last = 1785000000, .seconds = 7200,
                                               .last_seconds = 750, .runs = 7 };
        if (details) {
            enhanced_settings_navigation.state.screen = NAV_GAME_DETAILS;
            if (compare) strcpy(enhanced_settings_navigation.state.platform_id, "PS1");
        }
        if (gallery) enhanced_settings_navigation.state.screen = NAV_ACHIEVEMENTS_GALLERY;
        if (menu) context_open = true;
        if (gallery) {
            details_achievements_valid = true;
            details_public_metadata.game_id = 1;
            details_public_metadata.achievement_count = compare ? 3 : 1;
            details_public_metadata.achievements[0].points = 5;
            strcpy(details_public_metadata.achievements[0].title, "Surveyor");
            strcpy(details_public_metadata.achievements[0].description, "Find the northern observatory.");
            if (compare) {
                strcpy(details_title_text, "Castlevania III");
                strcpy(details_public_metadata.achievements[0].title, "Cross Your Heart");
                strcpy(details_public_metadata.achievements[1].title, "Castlevanian Delicacy");
                strcpy(details_public_metadata.achievements[2].title, "Double Shot");
                details_progress_known = true;
                details_unlocked_count = 2;
            }
            load_ra_trophy();
            prepare_achievement_placeholder();
        }
    }
    ThemeResourceDescriptor backdrop;
    if (theme_resource_resolve(enhanced_theme, "home.background", &backdrop) &&
        use_enhanced_background(&backdrop)) {
        for (int i = 0; i < 64; i++) banner_render(frame);
    }
    if (media) {
        char path[1024];
        snprintf(path, sizeof path, "%s/background.jpg", media);
        banner_load(path);
        for (int i = 0; i < 64; i++) banner_render(frame);
    }
    size_t icon_bytes = 0;
    for (int i = 0; i < SYSTEM_ICON_CACHE_N; i++)
        if (system_icons[i].pixels)
            icon_bytes += (size_t)system_icons[i].width * system_icons[i].height * 3;
    fprintf(stderr, "%s: preparation %lld ms; icon cache %zu bytes\n",
            mode, monotonic_ms() - load_start, icon_bytes);
    int repeats = 80;
    long long start = monotonic_ms();
    measure_draw = true;
    for (int i = 0; i < repeats; i++) {
        if (banner_is_loaded()) banner_render(frame);
        else render_clear_screen(frame);
#ifdef ENH_HEADER
        if (!settings && !dialog) enh_background(frame, !details && !gallery && banner_is_loaded());
        if (profile) render_enhanced_profile(frame);
        else
#endif
        if (home) render_enhanced_home(frame);
        else if (details) render_enhanced_game_details(frame);
        else if (apps) render_enhanced_apps(frame);
        else if (settings) render_enhanced_settings_menu();
        else if (gallery) render_enhanced_achievements(frame);
        else if (dialog) render_usb_confirm();
        else render_enhanced_library(frame);
        if (!profile) render_enhanced_context(frame);
    }
    measure_draw = false;
    fprintf(stderr,"%s: %lld ms/%d frames; %zu native allocations; max request %zu bytes\n",
            argv[1], monotonic_ms()-start, repeats, allocations, largest);
    printf("P6\n640 480\n255\n");
    for (size_t i = 0; i < sizeof frame / sizeof *frame; i++) {
        putchar(((frame[i] >> 11) & 31) * 255 / 31);
        putchar(((frame[i] >> 5) & 63) * 255 / 63);
        putchar((frame[i] & 31) * 255 / 31);
    }
    return 0;
}
