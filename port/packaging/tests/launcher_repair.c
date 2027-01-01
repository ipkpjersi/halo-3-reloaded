// Build with the same flags as launcher_linux.c. No retail data or display needed.
#define main launcher_main
#include "../launcher_linux.c"
#undef main
#include <assert.h>

int main(void) {
    char temp[] = "/tmp/halo3-repair-XXXXXX";
    assert(mkdtemp(temp) && chdir(temp) == 0);
    assert(pthread_mutex_init(&g_ui.lock, NULL) == 0);
    g_ui.wake_pipe[0] = g_ui.wake_pipe[1] = -1;
    strcpy(g_cfg.data_dir, temp);
    assert(unsetenv("HALO3_DLC") == 0);
    begin_repair(REPAIR_SCAN);
    assert(!repair_clear_web_cache());
    assert(!mkdir("cache1", 0700) && !mkdir("cache1/webcache", 0700));
    assert(write_small_text_file("cache1/autosave", "keep"));
    assert(write_small_text_file("cache1/webcache/dir_001", "index"));
    assert(write_small_text_file("cache1/webcache/0123456789012345678901234567890123456789", "old"));
    repair_complete(0);
    assert(repair_web_cache == 1 && !dir_exists("cache1/webcache") && file_exists("cache1/autosave"));
    assert(!mkdir("outside", 0700) && write_small_text_file("outside/dir_001", "keep"));
    assert(!symlink("../outside", "cache1/webcache"));
    assert(repair_clear_web_cache() == -1 && file_exists("outside/dir_001"));

    // A synthetic cache header and one payload word.
    unsigned char bytes[0x3004] = {0};
    memcpy(bytes, "head\0\0\0\x0b\0\0\x30\x04", 12);
    memcpy(bytes + 0x2ffc, "foot", 4);
    bytes[0x2c4] = bytes[0x3000] = 7;
    FILE *f = fopen("map-test", "wb");
    assert(f && fwrite(bytes, 1, sizeof(bytes), f) == sizeof(bytes) && !fclose(f));
    assert(repair_map_valid("map-test"));
    g_ui.cancel_requested = 1;
    assert(!repair_map_valid("map-test"));
    g_ui.cancel_requested = 0;
    f = fopen("map-test", "r+b");
    assert(f && !fseek(f, 0x3000, SEEK_SET) && fputc(6, f) == 6 && !fclose(f));
    assert(!repair_map_valid("map-test"));
    assert(!truncate("map-test", 0x3000) && !repair_map_valid("map-test"));

    assert(write_small_text_file("halo3.ini", "keep"));
    assert(write_small_text_file("program", "data"));
    assert(write_small_text_file("shaders-test", "pack"));
    SetupFile stamp = {0};
    assert(!repair_fingerprints("program", "shaders-test", NULL));
    assert(repair_fingerprints("program", "shaders-test", &stamp));
    assert(publish_setup(&stamp, 1, "", "", ""));
    assert(repair_fingerprints("program", "shaders-test", NULL));
    assert(write_small_text_file("shaders-test", "pAck"));
    assert(!repair_fingerprints("program", "shaders-test", NULL));
    assert(write_small_text_file("shaders-test", "pack"));
    assert(write_small_text_file("program", "dAta"));
    assert(!repair_fingerprints("program", "shaders-test", NULL));

    assert(!mkdir("disc.bak", 0700));
    assert(repair_recover_disc("disc") && dir_exists("disc"));
    assert(repair_check_dlc("dlc"));
    assert(!mkdir("shaders", 0700));
    assert(write_small_text_file("shaders/dlc.txt", "1"));
    assert(!repair_check_dlc("dlc"));
    g_ui.busy = 1;
    assert(setup_worker_proc(NULL) && repair_request == REPAIR_DLC);
    begin_repair(REPAIR_SCAN);
    assert(write_small_text_file("shaders/dlc.txt", "0"));
    assert(setup_worker_proc(NULL) && repair_request == REPAIR_DISC);

    char dest[PATH_CAP], stage[PATH_CAP], backup[PATH_CAP];
    assert(repair_stage_dlc("dlc", dest, stage, backup));
    assert(!mkdir(dest, 0700));
    assert(write_small_text_file("dlc/odst_mythic/old", "keep"));
    g_ui.cancel_requested = 1;
    assert(!repair_publish_dlc(dest, stage, backup));
    assert(file_exists("dlc/odst_mythic/old"));
    char value[16];
    read_small_text_file("halo3.ini", value, sizeof(value));
    assert(!strcmp(value, "keep"));
    assert(chdir("/") == 0);
    remove_disc_tree(temp, 8);
    puts("Launcher repair checks passed.");
    return 0;
}
