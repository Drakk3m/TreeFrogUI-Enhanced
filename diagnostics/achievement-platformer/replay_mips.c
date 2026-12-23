/* Main for the existing PicoArch headless adapter. Included by replay_mips.sh. */
int main(int argc, char **argv)
{
    assert(argc == 4 || (argc == 5 && !strcmp(argv[4], "inactive")));
    bool expect_active = argc == 4;
    void *handle = core_load_library(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!handle) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    assert(strlen(argv[1]) < sizeof core_path);
    strcpy(core_path, argv[1]);
    BIND(init); BIND(deinit); BIND(get_system_info); BIND(get_system_av_info);
    BIND(load_game); BIND(unload_game); BIND(run); BIND(get_memory_data); BIND(get_memory_size);
    SET(environment, env); SET(video_refresh, video); SET(audio_sample, audio);
    SET(audio_sample_batch, batch); SET(input_poll, poll); SET(input_state, input);
    core_load();
    content = content_init(argv[2]);
    assert(content && core_load_content(content) == 0);
    assert(ra_lab_active() == expect_active);
    printf("RA activation expected=%d actual=%d\n", expect_active, ra_lab_active());
    FILE *input_trace = fopen(argv[3], "rb");
    assert(input_trace);
    for (;;) {
        int low = fgetc(input_trace);
        if (low == EOF) break;
        int high = fgetc(input_trace);
        assert(high != EOF);
        buttons = (unsigned)(low | high << 8);
        core_run_forward_frame();
    }
    assert(feof(input_trace) && !ferror(input_trace));
    fclose(input_trace);
    const unsigned char *ram = current_core.retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    assert(ram && ram[0x22] == 2 && ram[0x10] >= 20 && ram[0x11] == 3 && ram[0x12] == 100);
    printf("QEMU trail complete: %u coins, %u defeats, %u HP\n", ram[0x10], ram[0x13], ram[0x12]);
    core_unload_content();
    current_core.retro_deinit();
    core_close_library(handle);
    return 0;
}
