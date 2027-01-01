// clang -O1 port/tools/tests/display_settings.c port/sdk/runtime/start_menu_settings.c port/sdk/input/kbm_bindings.c -o display_settings
#include "settings_fixture.h"
#include "../../sdk/include/port_start_menu_settings.h"
#include "../../sdk/include/port_binding_edit.h"
#include "../../sdk/include/port_display_settings.h"
#include "../../sdk/include/port_context_settings.h"
#include "../../sdk/xhv/xhv_voice.h"

static int menu_installed;
int port_mythic_menu_available(void) { return menu_installed; }
static int brightness = 2, subtitles = 0;
PORT_MS_ABI int port_display_preference_get(int setting)
{
    if (setting == PORT_DISPLAY_BRIGHTNESS) return brightness;
    if (setting == PORT_DISPLAY_SUBTITLES) return subtitles;
    return -1;
}
PORT_MS_ABI void port_display_preference_set(int setting, int value)
{
    if (setting == PORT_DISPLAY_BRIGHTNESS) brightness = value;
    if (setting == PORT_DISPLAY_SUBTITLES) subtitles = value;
}
unsigned PORT_MS_ABI xhv_voice_devices(xhv_voice_device *out, unsigned capacity)
{
    (void)out; (void)capacity;
    return 0;
}
unsigned PORT_MS_ABI xhv_voice_refresh(void) { return 0; }
// The Playlist row's choice (port/sdk/online/playlists_files.c), over a playlists.ini of two playlists.
static const char *const k_playlists[] = { "Social Slayer", "MLG" };
static int playlist_place = -1; // Off
PORT_MS_ABI int port_playlists_choice(char *name, unsigned int size)
{
    snprintf(name, size, "%s", playlist_place < 0 ? "" : k_playlists[playlist_place]);
    return playlist_place + 1;
}
PORT_MS_ABI int port_playlists_choose(int step)
{
    playlist_place += step;
    if (playlist_place > 1) playlist_place = -1;
    if (playlist_place < -1) playlist_place = 1;
    return 1;
}
PORT_MS_ABI int port_playlists_next(void) { return playlist_place >= 0; }
static int kbm_last = 1;
PORT_MS_ABI int port_input_last_source_is_kbm(void) { return kbm_last; }

static int find_row(int setting)
{
    int count, index = -1;
    const port_settings_category *categories = port_settings_categories(&count);
    for (int c = 0; c < count; ++c)
        for (int i = 0; i < categories[c].row_count; ++i)
            if (categories[c].rows[i].setting == setting) {
                if (c != PORT_DISPLAY_CATEGORY || index != -1) return -1;
                index = i;
            }
    return index;
}

static int check_binding_edits(void)
{
    port_binding_edit edit, pending;
    port_kbm_bindings actual;
    const int side = PORT_KBM_MOUSE(k_port_mouse_4), right = PORT_KBM_MOUSE(k_port_mouse_right);
    const int w = k_port_key_w, s = k_port_key_s;
    writes = 0;
    CHECK(port_settings_plan_binding(&edit, 0, PORT_KBM_PAUSE, 0, side) == PORT_BIND_RESERVED);
    CHECK(port_settings_plan_binding(&edit, w, 0, 0, k_port_key_escape) == PORT_BIND_RESERVED);
    CHECK(port_settings_plan_binding(&edit, w, 0, 0, w) == PORT_BIND_UNCHANGED);

    // Discarding previews must not mutate live bindings or write the file.
    CHECK(port_settings_plan_binding(&pending, w, 0, 0, s) == PORT_BIND_REVIEW);
    CHECK(pending.after.codes[PORT_KBM_MOVE_FORWARD][0] == s && pending.after.codes[PORT_KBM_MOVE_BACK][0] == w);
    CHECK(port_settings_plan_binding(&edit, 0, PORT_KBM_JUMP, 0, side) == PORT_BIND_REVIEW);
    CHECK(edit.after.codes[PORT_KBM_JUMP][0] == side);
    CHECK(port_settings_plan_binding(&edit, 0, PORT_KBM_JUMP, 1, w) == PORT_BIND_REVIEW);
    CHECK(!edit.after.codes[PORT_KBM_MOVE_FORWARD][0]);
    CHECK(port_settings_plan_binding(&edit, PORT_KBM_WHEEL_UP, 0, 0, 0) == PORT_BIND_REVIEW);
    CHECK(edit.before.codes[PORT_KBM_SWITCH_WEAPON][1] == PORT_KBM_WHEEL);
    CHECK(!edit.after.codes[PORT_KBM_SWITCH_WEAPON][1]);
    port_config_kbm_bindings(&actual);
    CHECK(!memcmp(&actual, &pending.before, sizeof(actual)) && !writes);

    CHECK(port_settings_plan_binding(&edit, 0, PORT_KBM_JUMP, 1, side) == PORT_BIND_READY);
    CHECK(port_settings_apply_binding(&edit) == 1 && writes == 1);
    CHECK(!port_settings_apply_binding(&pending) && writes == 1);
    port_config_kbm_bindings(&actual);
    CHECK(actual.codes[PORT_KBM_JUMP][0] == k_port_key_space && actual.codes[PORT_KBM_JUMP][1] == side);
    CHECK(port_settings_plan_binding(&edit, right, 0, 0, k_port_key_k) == PORT_BIND_READY);
    CHECK(edit.after.codes[PORT_KBM_ZOOM][0] == k_port_key_k && edit.after.codes[PORT_KBM_FIRE_LEFT][0] == k_port_key_k);
    CHECK(port_settings_apply_binding(&edit) == 1 && writes == 2);
    CHECK(port_settings_plan_binding(&edit, w, 0, 0, s) == PORT_BIND_REVIEW);
    CHECK(port_settings_apply_binding(&edit) == 1 && writes == 3);
    port_config_kbm_bindings(&actual);
    CHECK(!memcmp(&actual, &edit.after, sizeof(actual)));
    port_config_apply_kbm_preset(PORT_KBM_PRESET_MODERN);
    return 0;
}

static int check_context_settings(void)
{
    int count, privacy = -1;
    const port_settings_category *categories = port_settings_categories(&count);
    for (int c = 0; c < count; ++c) {
        for (int r = 0; r < categories[c].row_count; ++r) {
            int setting = categories[c].rows[r].setting;
            CHECK(setting != PORT_SETTING_CONTROLLER_AIMING && setting != PORT_SETTING_VIBRATION);
            CHECK(setting != PORT_SETTING_COOP_4P && setting != PORT_SETTING_BOT_BACKFILL);
            if (setting == PORT_SETTING_BOT_TELEMETRY) {
                CHECK(privacy == -1 && r == 0 && !strcmp(categories[c].title, "Privacy"));
                privacy = c;
            }
        }
    }
    CHECK(privacy >= 0 && privacy < port_settings_listed_count());
    CHECK(port_settings_kbm_category() == port_settings_listed_count());
    port_settings_row row;
    CHECK(!port_context_read(PORT_CONTEXT_COUNT, &row) && !port_context_change(-1, 1));
    CHECK(port_context_read(PORT_CONTEXT_AIMING, &row) && !strcmp(row.detail, "Original"));
    CHECK(port_context_change(PORT_CONTEXT_AIMING, 1) && port_config_controller_aiming() == 1);
    CHECK(port_context_change(PORT_CONTEXT_VIBRATION, -1) && port_config_vibration() == 75);
    CHECK(!port_config_guide_shortcut());
    CHECK(port_context_change(PORT_CONTEXT_GUIDE_SHORTCUT, 1) && port_config_guide_shortcut());
    CHECK(port_context_read(PORT_CONTEXT_GUIDE_SHORTCUT, &row) && !strcmp(row.detail, "Back + Start"));
    CHECK(port_context_change(PORT_CONTEXT_COOP, 1) && !port_config_coop_4p());
    CHECK(port_context_change(PORT_CONTEXT_BACKFILL, 1) && port_config_bot_backfill() == 1);
    CHECK(port_context_change(PORT_CONTEXT_BACKFILL, 1) && port_config_bot_backfill() == 2);
    CHECK(port_context_read(PORT_CONTEXT_BACKFILL, &row) && !strcmp(row.detail, "Humans Only"));
    CHECK(port_context_offered(PORT_CONTEXT_BACKFILL) && !port_context_offered(PORT_CONTEXT_COUNT));
    CHECK(!port_context_offered(PORT_CONTEXT_PLAYLIST) && !port_context_change(PORT_CONTEXT_PLAYLIST, 1));
    CHECK(!port_context_playlist_next());
    CHECK(port_config_set(PORT_SETTING_LOBBY_PLAYLISTS, "1") > 0 && port_context_offered(PORT_CONTEXT_PLAYLIST));
    CHECK(port_context_read(PORT_CONTEXT_PLAYLIST, &row) && !strcmp(row.text, "Playlist"));
    CHECK(!strcmp(row.detail, "Off") && row.arg == 0 && row.enabled);
    CHECK(port_context_change(PORT_CONTEXT_PLAYLIST, 1) && port_context_read(PORT_CONTEXT_PLAYLIST, &row));
    CHECK(!strcmp(row.detail, "Social Slayer") && row.arg == 1);
    CHECK(port_context_playlist_next()); // (Social Slayer being played)
    char hint[64];
    CHECK(port_context_playlist_hint(hint, sizeof(hint)) && !strcmp(hint, "F2: Next Game"));
    kbm_last = 0;
    CHECK(port_context_playlist_hint(hint, sizeof(hint)) && !strcmp(hint, "Left Stick Click: Next Game"));
    CHECK(port_context_change(PORT_CONTEXT_PLAYLIST, -1) && port_context_read(PORT_CONTEXT_PLAYLIST, &row));
    CHECK(!strcmp(row.detail, "Off") && row.arg == 0);
    CHECK(!port_context_playlist_next() && !port_context_playlist_hint(hint, sizeof(hint))); // (no playlist)
    CHECK(port_config_set(PORT_SETTING_LOBBY_PLAYLISTS, "0") > 0 && !port_context_offered(PORT_CONTEXT_PLAYLIST));
    CHECK(port_settings_read(privacy, 0, 1, 0, 0, &row) && !strcmp(row.detail, "Off"));
    CHECK(port_settings_change(privacy, 0, 1) && port_config_bot_telemetry() == 1);
    CHECK(port_settings_read(privacy, 0, 1, 0, 0, &row) && !strcmp(row.detail, "Match Summary"));
    unsigned epoch = port_config_bot_telemetry_epoch();
    CHECK(port_settings_change(privacy, 0, -1) && port_config_bot_telemetry() == 0);
    CHECK(port_config_bot_telemetry_epoch() == epoch + 1);
    CHECK(!port_config_set(PORT_SETTING_BOT_TELEMETRY, "off"));
    CHECK(port_config_bot_telemetry_epoch() == epoch + 1);
    CHECK(!port_config_diagnostics());
    CHECK(port_settings_read(privacy, 1, 1, 0, 0, &row) && !strcmp(row.detail, "Off"));
    CHECK(port_settings_change(privacy, 1, 1) && port_config_diagnostics() == 1);
    CHECK(port_settings_change(privacy, 1, 1) && port_config_diagnostics() == 2);
    CHECK(port_settings_change(privacy, 1, -1) && port_config_diagnostics() == 1);
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_config_controller_aiming() == 1 && port_config_vibration() == 75);
    CHECK(port_config_guide_shortcut());
    CHECK(!port_config_coop_4p() && port_config_bot_backfill() == 2 && port_config_bot_telemetry() == 0);
    port_settings_reset_defaults();
    CHECK(port_config_controller_aiming() == 0 && port_config_vibration() == 100);
    CHECK(!port_config_guide_shortcut());
    CHECK(port_config_coop_4p() && port_config_bot_backfill() == 0 && port_config_bot_telemetry() == 0);
    CHECK(port_config_diagnostics() == 1);
    memset(&g_config, 0, sizeof(g_config));
    launch_name = "HALO3_DIAGNOSTICS";
    launch_value = "share";
    port_config_init();
    CHECK(port_config_diagnostics() == 2);
    memset(&g_config, 0, sizeof(g_config));
    launch_name = "HALO3_BOT_TELEMETRY";
    launch_value = "full";
    port_config_init();
    CHECK(port_config_bot_telemetry() == 2);
    memset(&g_config, 0, sizeof(g_config));
    launch_name = "HALO3_BOT_BACKFILL";
    launch_value = "delay";
    port_config_init();
    CHECK(port_context_read(PORT_CONTEXT_BACKFILL, &row) && !row.enabled);
    CHECK(!port_context_change(PORT_CONTEXT_BACKFILL, 1) && port_config_bot_backfill() == 1);
#if defined(_WIN32)
    int network = -1, provider = -1;
    for (int c = 0; c < count; ++c)
        for (int r = 0; r < categories[c].row_count; ++r)
            if (categories[c].rows[r].setting == PORT_SETTING_HTTPS_PROVIDER) {
                CHECK(network == -1 && !strcmp(categories[c].title, "Network"));
                network = c;
                provider = r;
            }
    CHECK(network >= 0 && !port_config_use_openssl());
    CHECK(port_settings_read(network, provider, 0, 0, 0, &row) && !strcmp(row.detail, "Windows (Schannel)"));
    CHECK(port_settings_change(network, provider, 1));
    CHECK(port_config_restart_pending(PORT_SETTING_HTTPS_PROVIDER) && !port_config_use_openssl());
    launch_name = launch_value = NULL;
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_config_use_openssl() && !port_config_restart_pending(PORT_SETTING_HTTPS_PROVIDER));
    CHECK(port_settings_read(network, provider, 0, 0, 0, &row) && !strcmp(row.detail, "OpenSSL"));
    CHECK(port_settings_change(network, provider, -1) && port_config_use_openssl());
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(!port_config_use_openssl() && !port_config_restart_pending(PORT_SETTING_HTTPS_PROVIDER));
    launch_name = "HALO3_HTTPS_PROVIDER";
    launch_value = "openssl";
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_config_use_openssl() && !port_settings_change(network, provider, -1));
#endif
    return 0;
}

static void restart_with(const char *version, const char *text)
{
    launch_name = "HALO3_RELEASE_VERSION";
    launch_value = version;
    if (text) strcpy(ini, text);
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
}

// A saved automatic choice follows the build channel, even after the first sharing notice.
static int check_sharing_defaults(void)
{
    static const char beta[] = "v1.0.0-beta.16", dev[] = "dev-1237919a", stable[] = "v1.0.0";
    char saved[CONFIG_TEXT_MAX];
    strcpy(saved, ini);

    restart_with(beta, "[network]\n");
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2);
    CHECK(port_config_performance_profiling() && !port_config_performance_overlay());
    CHECK(port_config_sharing_notice() && !port_config_sharing_notice());
    CHECK(strstr(ini, "performance_profiling = auto") && strstr(ini, "diagnostics = auto") && strstr(ini, "bot_telemetry = auto"));
    restart_with(beta, 0);
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2 && !port_config_sharing_notice());
    const char *quiet[] = { stable, "", "unknown", "device", "v1.0.0+test-beta.16" };
    for (unsigned i = 0; i < sizeof(quiet) / sizeof(quiet[0]); ++i) {
        restart_with(quiet[i], 0);
        CHECK(!port_config_diagnostics() && !port_config_bot_telemetry() && !port_config_performance_profiling());
        CHECK(!port_config_sharing_notice());
    }
    restart_with(dev, 0);
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2 && port_config_performance_profiling());
    CHECK(!port_config_sharing_notice());
    restart_with("dev", "[network]\n");
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2 && port_config_performance_profiling());
    CHECK(port_config_sharing_notice() && !port_config_sharing_notice());

    // A pre-profiler config with explicit sharing picks up automatic local profiling on dev.
    restart_with(dev, "[network]\ndiagnostics = share\nbot_telemetry = full\nsharing_chosen = 1\n");
    const int profiling = find_row(PORT_SETTING_PERFORMANCE_PROFILING);
    port_settings_row row;
    CHECK(port_settings_read(PORT_DISPLAY_CATEGORY, profiling, 1, 0, 0, &row) && !strcmp(row.detail, "On"));
    CHECK(port_settings_change(PORT_DISPLAY_CATEGORY, profiling, 1) && !port_config_performance_profiling());
    port_settings_reset_defaults();
    restart_with(beta, 0);
    CHECK(!port_config_performance_profiling() && port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2);
    restart_with(stable, 0);
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2 && !port_config_performance_profiling());

    // Turning either off holds across restarts and Reset PC Defaults.
    restart_with(beta, "[network]\n");
    CHECK(port_config_set(PORT_SETTING_DIAGNOSTICS, "off") == 1 && !port_config_save());
    CHECK(!port_config_performance_profiling());
    restart_with(dev, 0);
    CHECK(port_config_diagnostics() == 0 && port_config_bot_telemetry() == 2);
    CHECK(!port_config_performance_profiling());
    CHECK(port_config_set(PORT_SETTING_BOT_TELEMETRY, "off") == 1 && !port_config_save());
    port_settings_reset_defaults();
    restart_with(beta, 0);
    CHECK(port_config_diagnostics() == 0 && port_config_bot_telemetry() == 0 && !port_config_sharing_notice());
    CHECK(!port_config_performance_profiling());
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_PROFILING, "on") == 1 && !port_config_save());
    restart_with(stable, 0);
    CHECK(port_config_performance_profiling() && !port_config_diagnostics() && !port_config_bot_telemetry());
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_PROFILING, "auto") == 1 && !port_config_performance_profiling());

    restart_with(dev, "[network]\ndiagnostics = off\nbot_telemetry = off\n");
    CHECK(!port_config_diagnostics() && !port_config_bot_telemetry() && !port_config_performance_profiling());
    restart_with(dev, "[network]\ndiagnostics = local\nbot_telemetry = summary\n");
    CHECK(port_config_performance_profiling());
    port_settings_reset_defaults();
    restart_with(beta, 0);
    CHECK(port_config_diagnostics() == 1 && port_config_bot_telemetry() == 1 && !port_config_sharing_notice());

    // Files from earlier builds: their written defaults follow the build, their choices stay.
    restart_with(beta, "[network]\n; summary (default, match stats)\nbot_telemetry = summary\ndiagnostics = off\n");
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2 && port_config_sharing_notice());
    restart_with(beta, "[network]\n; bots: off (default), summary (~15 KB)\nbot_telemetry = off\n");
    CHECK(port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2 && port_config_sharing_notice());
    restart_with(beta, "[network]\n; summary (default, match stats)\nbot_telemetry = off\ndiagnostics = off\n");
    CHECK(port_config_diagnostics() == 0 && port_config_bot_telemetry() == 0 && !port_config_sharing_notice());
    restart_with(beta, "[network]\nbot_telemetry = full\ndiagnostics = local\n");
    CHECK(port_config_diagnostics() == 1 && port_config_bot_telemetry() == 2 && !port_config_sharing_notice());

    // Typed into a current file before the notice: kept.
    restart_with(beta, "[network]\nbot_telemetry = summary\ndiagnostics = off\nsharing_chosen = 0\n");
    CHECK(port_config_diagnostics() == 0 && port_config_bot_telemetry() == 1 && !port_config_sharing_notice());
    restart_with(dev, "[display]\nperformance_profiling = 0\n[network]\ndiagnostics = auto\nbot_telemetry = auto\n");
    CHECK(!port_config_performance_profiling() && port_config_diagnostics() == 2 && port_config_bot_telemetry() == 2);

    launch_name = launch_value = NULL;
    strcpy(ini, saved);
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    return 0;
}

static int check_splitscreen_settings(void)
{
    int count = 0, gameplay = -1, layout = -1, shapes = -1;
    const port_settings_category *categories = port_settings_categories(&count);
    for (int c = 0; c < count; ++c)
        if (!strcmp(categories[c].title, "Gameplay / HUD"))
            gameplay = c;
    CHECK(gameplay >= 0);
    for (int r = 0; r < categories[gameplay].row_count; ++r) {
        int setting = categories[gameplay].rows[r].setting;
        if (setting == PORT_SETTING_SPLITSCREEN_LAYOUT) layout = r;
        if (setting == PORT_SETTING_SPLITSCREEN_HUD_SHAPES) shapes = r;
    }
    CHECK(layout >= 0 && shapes >= 0);
    port_settings_row row;
    CHECK(port_config_splitscreen_layout() == 0 && !port_config_splitscreen_hud_shapes());
    CHECK(port_settings_change(gameplay, layout, 1) && port_config_splitscreen_layout() == 1);
    CHECK(port_settings_read(gameplay, layout, 0, 0, 0, &row) && !strcmp(row.detail, "Auto"));
    CHECK(port_settings_change(gameplay, layout, 1) && port_config_splitscreen_layout() == 2);
    CHECK(port_settings_read(gameplay, layout, 0, 0, 0, &row) && !strcmp(row.detail, "Side by Side"));
    CHECK(!port_config_splitscreen_hud_shapes());
    CHECK(port_settings_change(gameplay, shapes, 1) && port_config_splitscreen_hud_shapes());
    CHECK(port_settings_read(gameplay, shapes, 0, 0, 0, &row) && !strcmp(row.detail, "Natural"));
    CHECK(port_config_save() == 0 && strstr(ini, "splitscreen_layout = side_by_side"));
    CHECK(strstr(ini, "splitscreen_hud_shapes = 1"));
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_config_splitscreen_layout() == 2 && port_config_splitscreen_hud_shapes());
    port_settings_reset_defaults();
    CHECK(port_config_splitscreen_layout() == 0 && !port_config_splitscreen_hud_shapes());
    return 0;
}

static int check_graphics_quality_settings(void)
{
    int count = 0, graphics = -1;
    const port_settings_category *categories = port_settings_categories(&count);
    for (int c = 0; c < count; ++c)
        if (!strcmp(categories[c].title, "Graphics"))
            graphics = c;
    CHECK(graphics >= 0);
    int r_shadow = -1, r_ao = -1, r_cas = -1, r_material = -1, r_reflections = -1;
    for (int r = 0; r < categories[graphics].row_count; ++r) {
        int s = categories[graphics].rows[r].setting;
        if (s == PORT_SETTING_SHADOW_QUALITY) r_shadow = r;
        if (s == PORT_SETTING_AMBIENT_OCCLUSION) r_ao = r;
        if (s == PORT_SETTING_MATERIAL_DETAIL) r_material = r;
        if (s == PORT_SETTING_SHARPENING) r_cas = r;
        if (s == PORT_SETTING_REFLECTIONS) r_reflections = r;
    }
    CHECK(r_shadow >= 0 && r_ao >= 0 && r_cas >= 0 && r_reflections >= 0);
    // Halo 3's own behaviour is the default of each
    CHECK(port_config_shadow_quality() == 0u);
    CHECK(port_config_ambient_occlusion() == 0u);
    CHECK(port_config_sharpening() == 0u);
    CHECK(port_config_reflections() == 0u);
    port_settings_row row;
    CHECK(port_settings_read(graphics, r_reflections, 0, 0, 0, &row) && !strcmp(row.detail, "Original"));
    CHECK(port_settings_change(graphics, r_reflections, 1) && port_config_reflections() == 512u);
    CHECK(port_settings_read(graphics, r_reflections, 0, 0, 0, &row) && !strcmp(row.detail, "High (512)"));
    CHECK(port_settings_change(graphics, r_reflections, 1) && port_config_reflections() == 1024u);
    CHECK(port_settings_read(graphics, r_reflections, 0, 0, 0, &row) && !strcmp(row.detail, "Ultra (1024)"));
    CHECK(port_settings_read(graphics, r_shadow, 0, 0, 0, &row) && !strcmp(row.detail, "Original"));
    CHECK(port_settings_change(graphics, r_shadow, 1) && port_config_shadow_quality() == 1u);
    CHECK(port_settings_read(graphics, r_shadow, 0, 0, 0, &row) && !strcmp(row.detail, "Soft"));
    CHECK(port_settings_read(graphics, r_ao, 0, 0, 0, &row) && !strcmp(row.detail, "Off (Original)"));
    CHECK(port_settings_change(graphics, r_ao, 1) && port_config_ambient_occlusion() == 1u);
    CHECK(port_settings_read(graphics, r_ao, 0, 0, 0, &row) && !strcmp(row.detail, "Medium"));
    CHECK(port_settings_change(graphics, r_ao, 1) && port_config_ambient_occlusion() == 2u);
    CHECK(port_settings_read(graphics, r_ao, 0, 0, 0, &row) && !strcmp(row.detail, "High"));
    CHECK(port_settings_read(graphics, r_cas, 0, 0, 0, &row) && !strcmp(row.detail, "Off (Original)"));
    CHECK(port_settings_change(graphics, r_cas, 1) && port_config_sharpening() == 1u);
    CHECK(port_settings_read(graphics, r_cas, 0, 0, 0, &row) && !strcmp(row.detail, "Low"));
    CHECK(port_settings_change(graphics, r_cas, 1) && port_config_sharpening() == 2u);
    CHECK(port_settings_read(graphics, r_cas, 0, 0, 0, &row) && !strcmp(row.detail, "Medium"));
    CHECK(port_settings_change(graphics, r_cas, 1) && port_config_sharpening() == 3u);
    CHECK(port_settings_read(graphics, r_cas, 0, 0, 0, &row) && !strcmp(row.detail, "High"));
    CHECK(r_material >= 0 && port_config_material_detail() == 0u);
    CHECK(port_settings_change(graphics, r_material, 1));
    CHECK(port_config_material_detail() == 0u);
    // read back from the saved halo3.ini
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_config_shadow_quality() == 1u);
    CHECK(port_config_ambient_occlusion() == 2u);
    CHECK(port_config_sharpening() == 3u);
    CHECK(port_config_reflections() == 1024u);
    CHECK(port_config_material_detail() == 1u);
    // Reset to Defaults is Halo 3's own behaviour again
    port_settings_reset_defaults();
    CHECK(port_config_shadow_quality() == 0u);
    CHECK(port_config_ambient_occlusion() == 0u);
    CHECK(port_config_sharpening() == 0u);
    CHECK(port_config_reflections() == 0u);
    return 0;
}

// halo3.ini's list and the menus' lists agree, whatever is added to either.
static int check_every_setting(void)
{
    static const int elsewhere[] = { // on another of the game's screens (port_context_settings.h) ...
        PORT_SETTING_CONTROLLER_AIMING, PORT_SETTING_VIBRATION, PORT_SETTING_GUIDE_SHORTCUT, PORT_SETTING_COOP_4P,
        PORT_SETTING_BOT_BACKFILL,
        // ... or set by hand in halo3.ini, by the launcher, or by the game itself
#if defined(__ANDROID__)
        PORT_SETTING_RENDERER,
#endif
        PORT_SETTING_AUDIO_BACKEND, PORT_SETTING_LAN_PORT, PORT_SETTING_LAN_PEER,
        PORT_SETTING_LIVE_SERVER, PORT_SETTING_SHARING_CHOSEN, PORT_SETTING_CUSTOM_BOTS, PORT_SETTING_MAPS_DIR,
        PORT_SETTING_SHADERS_PACK, PORT_SETTING_SHADERS_PACK_DXIL, PORT_SETTING_USERDATA_DIR,
    };
    int rows[PORT_SETTING_COUNT] = { 0 }, count;
    char kept[PORT_CONFIG_VALUE];
    const port_settings_category *categories = port_settings_categories(&count);
    for (int c = 0; c < count; ++c) {
        for (int r = 0; r < categories[c].row_count; ++r) {
            const port_setting_descriptor *row = &categories[c].rows[r];
            CHECK(row->label[0] && row->about[0]);
            if (row->setting < 0 || row->setting >= PORT_SETTING_COUNT)
                continue; // (the console's own brightness and subtitles)
            const config_setting *s = &k_settings[row->setting];
            int has_default = row->values[0] == 0;
            CHECK(++rows[row->setting] == 1);
            for (int i = 0; row->values[i]; ++i) {
                CHECK(row->names[i] && row->names[i][0]);
                CHECK(normalize_string(row->setting, row->values[i], kept) && !strcmp(kept, row->values[i]));
                has_default |= !strcmp(s->fallback, row->values[i]) || !strcmp(s->fallback, "auto");
            }
            CHECK(has_default);
            for (int i = 0; s->kind == k_kind_choice && s->choices[i]; ++i) { // no choice that only the file has
#if defined(__APPLE__)
                if (row->setting == PORT_SETTING_RENDERER && !strcmp(s->choices[i], "opengl")) continue;
#endif
                int listed = !strcmp(s->choices[i], "auto");
                for (int v = 0; row->values[v]; ++v)
                    listed |= !strcmp(s->choices[i], row->values[v]);
                if (!listed)
                    fprintf(stderr, "%s = %s is not in the menu\n", s->key, s->choices[i]);
                CHECK(listed);
            }
        }
    }
    for (unsigned i = 0; i < sizeof(elsewhere) / sizeof(elsewhere[0]); ++i)
        ++rows[elsewhere[i]];
    for (int i = 0; i < PORT_SETTING_COUNT; ++i) {
        const config_setting *s = &k_settings[i];
        if (i < PORT_SETTING_BINDING_FIRST && rows[i] != 1)
            fprintf(stderr, "%s is in %d menu rows\n", s->key, rows[i]);
        CHECK(i >= PORT_SETTING_BINDING_FIRST || rows[i] == 1);
        CHECK(s->key && s->key[0]);
        CHECK(normalize_string(i, s->fallback, kept) && !strcmp(kept, s->fallback));
        for (int j = 0; j < i; ++j) {
            CHECK(s->section != k_settings[j].section || strcmp(s->key, k_settings[j].key));
            CHECK(!s->variable || !s->variable[0] || !k_settings[j].variable || strcmp(s->variable, k_settings[j].variable));
        }
    }
    return 0;
}

// A setting the renderer cannot do keeps its value and shows what the game does without it.
static int check_unavailable(void)
{
    int count, graphics = 1, aa = -1;
    const port_settings_category *categories = port_settings_categories(&count);
    for (int r = 0; r < categories[graphics].row_count; ++r)
        if (categories[graphics].rows[r].setting == PORT_SETTING_ANTIALIASING)
            aa = r;
    port_settings_row row;
    CHECK(aa >= 0 && port_config_set(PORT_SETTING_ANTIALIASING, "smaa") == 1);
    port_config_set_unavailable(PORT_SETTING_ANTIALIASING, "Needs another renderer.");
    CHECK(port_settings_read(graphics, aa, 0, 0, 0, &row) && !row.enabled);
    CHECK(!strcmp(row.detail, "Off (Original)") && !strcmp(row.hint, "Needs another renderer."));
    CHECK(!port_settings_change(graphics, aa, 1));
    port_config_set_unavailable(PORT_SETTING_ANTIALIASING, 0);
    CHECK(port_settings_read(graphics, aa, 0, 0, 0, &row) && row.enabled && !strcmp(row.detail, "SMAA"));
    CHECK(port_config_set(PORT_SETTING_ANTIALIASING, "off") == 1);
    return 0;
}

static int check_expanded_saves(void)
{
    int count;
    const port_settings_category *categories = port_settings_categories(&count);
    CHECK(!port_config_expanded_saves() && !port_config_live(PORT_SETTING_EXPANDED_SAVES));
    for (int c = 0; c < count; ++c) {
        for (int r = 0; r < categories[c].row_count; ++r) {
            if (categories[c].rows[r].setting != PORT_SETTING_EXPANDED_SAVES)
                continue;
            CHECK(!strcmp(categories[c].title, "Gameplay / HUD"));
            CHECK(port_settings_change(c, r, 1) && !port_config_expanded_saves());
            CHECK(port_config_restart_pending(PORT_SETTING_EXPANDED_SAVES));
            memset(&g_config, 0, sizeof(g_config));
            port_config_init();
            CHECK(port_config_expanded_saves());
            CHECK(port_settings_change(c, r, -1) && port_config_expanded_saves());
            memset(&g_config, 0, sizeof(g_config));
            port_config_init();
            CHECK(!port_config_expanded_saves());
            return 0;
        }
    }
    return 1;
}

static int check_main_menu_scene(void)
{
    const int display = PORT_DISPLAY_CATEGORY, scene = find_row(PORT_SETTING_MAIN_MENU_SCENE);
    port_settings_row row;
    CHECK(scene >= 0 && !port_config_mythic_menu());
    CHECK(port_settings_read(display, scene, 0, 0, 0, &row) && !row.enabled);
    CHECK(!strcmp(row.detail, "Classic") && strstr(row.hint, "Disc 2"));
    CHECK(!port_settings_change(display, scene, 1));
    menu_installed = 1;
    port_settings_prepare(display);
    CHECK(port_settings_change(display, scene, 1) && !port_config_mythic_menu());
    CHECK(port_settings_read(display, scene, 0, 0, 0, &row) && row.enabled);
    CHECK(!strcmp(row.detail, "Mythic") && strstr(row.hint, "Restart"));
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_config_mythic_menu() && !port_config_restart_pending(PORT_SETTING_MAIN_MENU_SCENE));
    CHECK(port_settings_change(display, scene, -1) && port_config_mythic_menu());
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(!port_config_mythic_menu());
    return 0;
}

static int check_display_presets(void)
{
    const int display = PORT_DISPLAY_CATEGORY;
    const int resolution = find_row(PORT_SETTING_RESOLUTION), aspect = find_row(PORT_SETTING_ASPECT_RATIO);
    CHECK(resolution >= 0 && aspect >= 0);
    port_settings_row row;
    fixture_display = (port_display_mode){3024, 1964, 120};
    port_settings_prepare(display);
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "Original (1152x640)"));
    CHECK(port_settings_change(display, resolution, 2));
#ifdef __APPLE__
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "720p (1280x720)"));
#else
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "720p (1108x720)"));
#endif
    CHECK(port_settings_change(display, resolution, 2));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row));
#ifdef __APPLE__
    CHECK(!strcmp(row.detail, "1080p (1920x1080)"));
#else
    CHECK(!strcmp(row.detail, "1080p (1662x1080)"));
#endif
    char automatic[sizeof(row.detail)];
    strcpy(automatic, row.detail);
    CHECK(port_settings_change(display, aspect, 1));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "1080p (1920x1080)"));
    CHECK(port_settings_change(display, aspect, 1));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "1080p (1728x1080)"));
    CHECK(port_settings_change(display, aspect, 1));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "1080p (2560x1080)"));
    CHECK(port_settings_change(display, aspect, 1));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, automatic));
    CHECK(port_settings_change(display, resolution, 3));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "Native Display (3024x1964)"));
    CHECK(port_config_set(PORT_SETTING_RESOLUTION, "1662x1080") > 0);
    port_settings_prepare(display);
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && strstr(row.detail, "1662x1080"));
    fixture_display = (port_display_mode){3440, 1440, 100};
    CHECK(port_config_set(PORT_SETTING_RESOLUTION, "native") > 0);
    port_settings_prepare(display);
    CHECK(port_settings_change(display, resolution, 4));
    CHECK(port_settings_read(display, resolution, 0, 0, 0, &row) && !strcmp(row.detail, "1080p (2580x1080)"));
    fixture_display = (port_display_mode){0};
    CHECK(port_config_set(PORT_SETTING_RESOLUTION, "native") > 0);
    port_settings_prepare(display);
    return 0;
}

#if !defined(__ANDROID__)
static int check_renderer(void)
{
    const int display = PORT_DISPLAY_CATEGORY, index = find_row(PORT_SETTING_RENDERER);
    port_settings_row row;
    CHECK(index >= 0);
    launch_name = "HALO3_RENDERER";
    launch_value = launcher_renderer = "auto";
    copy_string(ini, sizeof(ini), "[display]\nrenderer = auto\n");
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    port_config_report_renderer("Vulkan", 0);
    CHECK(port_settings_read(display, index, 1, 0, 0, &row) && row.enabled);
    CHECK(!strcmp(row.detail, "Auto (Vulkan active)"));
    CHECK(port_settings_change(display, index, 1));
    CHECK(port_config_restart_pending(PORT_SETTING_RENDERER));
    CHECK(port_settings_read(display, index, 1, 0, 0, &row) && strstr(row.hint, "Restart"));
    CHECK(!strcmp(row.detail, "Vulkan"));
#if defined(_WIN32)
    CHECK(port_settings_change(display, index, 1));
    CHECK(strstr(ini, "d3d12") && !strcmp(port_config_active_renderer(), "Vulkan"));
    launch_value = launcher_renderer = "d3d12";
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    port_config_report_renderer("Vulkan", "Direct3D 12 shaders are missing.");
    CHECK(!port_config_restart_pending(PORT_SETTING_RENDERER));
    CHECK(port_settings_read(display, index, 1, 0, 0, &row) && row.enabled);
    CHECK(!strcmp(row.detail, "Direct3D 12 (Vulkan active)") && strstr(row.hint, "shaders"));
    CHECK(port_settings_change(display, index, -1));
    CHECK(strstr(ini, "vulkan") && !strstr(ini, "d3d12"));
#endif
    // --renderer and the user's own environment still override the file.
    launcher_renderer = 0;
    launch_value = "auto";
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    port_config_report_renderer("Vulkan", 0);
    CHECK(port_settings_read(display, index, 1, 0, 0, &row) && !row.enabled);
    CHECK(!port_settings_change(display, index, 1));
    launch_name = launch_value = 0;
    memset(&g_config, 0, sizeof(g_config));
    port_config_init();
    CHECK(port_settings_read(display, index, 1, 0, 0, &row) && !strcmp(row.detail, "Vulkan"));
    CHECK(port_settings_change(display, index, -1));
    CHECK(port_settings_read(display, index, 1, 0, 0, &row) && !strcmp(row.detail, "Auto (Vulkan active)"));
    return 0;
}
#endif

int main(void)
{
    copy_string(ini, sizeof(ini), "[display]\nresolution = native\nres_scale = 2\n");
    port_config_init();
    const int display = PORT_DISPLAY_CATEGORY;
    port_settings_prepare(display);
    CHECK(!check_display_presets());
    CHECK(!check_every_setting());
    CHECK(!check_unavailable());
    CHECK(!check_main_menu_scene());
    CHECK(!check_expanded_saves());
    const int light = find_row(PORT_DISPLAY_BRIGHTNESS), subs = find_row(PORT_DISPLAY_SUBTITLES);
    const int resolution = find_row(PORT_SETTING_RESOLUTION), scale = find_row(PORT_SETTING_RES_SCALE);
    CHECK(light >= 0 && subs >= 0 && resolution >= 0 && scale == resolution + 1);
    port_settings_row row;
    writes = 0;
    CHECK(port_settings_read(display, light, 0, 0, 0, &row) && !strcmp(row.detail, "Default"));
    CHECK(port_settings_read(display, subs, 0, 0, 0, &row) && !strcmp(row.detail, "Auto"));
    for (int i = 0; i < 6; ++i) {
        CHECK(port_settings_change(display, light, 1));
        CHECK(brightness == (3 + i) % 5);
        CHECK(port_settings_change(display, subs, -1));
        CHECK(subtitles == 2 - i % 3);
    }
    CHECK(port_settings_change(display, subs, 1));
    CHECK(port_settings_read(display, subs, 0, 0, 0, &row) && !strcmp(row.detail, "On"));
    CHECK(writes == 0);
    const int perf = find_row(PORT_SETTING_PERFORMANCE_OVERLAY);
    const int profiling = find_row(PORT_SETTING_PERFORMANCE_PROFILING);
    CHECK(profiling >= 0 && port_config_live(PORT_SETTING_PERFORMANCE_PROFILING));
    CHECK(!port_config_performance_profiling() && !exported(PORT_SETTING_PERFORMANCE_PROFILING));
    CHECK(port_settings_change(display, profiling, 1) && port_config_performance_profiling());
    CHECK(strstr(ini, "performance_profiling = 1") && !port_config_performance_overlay());
    CHECK(port_settings_change(display, profiling, -1) && !port_config_performance_profiling());
    CHECK(perf >= 0 && port_config_live(PORT_SETTING_PERFORMANCE_OVERLAY));
    CHECK(!port_config_performance_overlay() && !exported(PORT_SETTING_PERFORMANCE_OVERLAY));
    for (int i = PORT_PERF_FPS; i <= PORT_PERF_DETAILED; ++i) {
        CHECK(port_settings_change(display, perf, 1));
        CHECK(port_config_performance_overlay() == i);
    }
    CHECK(strstr(ini, "performance_overlay = detailed"));
    CHECK(port_settings_change(display, perf, 1) && !port_config_performance_overlay());
    const int copy_report = port_settings_row_count(display) - 2;
    CHECK(copy_report == perf + 3);
    CHECK(port_settings_read(display, copy_report - 2, 1, 0, 0, &row) && row.id == PORT_ROW_MATCH_COPY);
    CHECK(row.enabled && !strcmp(row.text, "Copy Last Match Summary"));
    CHECK(port_settings_read(display, copy_report - 1, 1, 0, 0, &row) && row.id == PORT_ROW_MATCH_SAVE);
    CHECK(row.enabled && !strcmp(row.text, "Save Last Match Report"));
    CHECK(!port_settings_change(display, copy_report - 2, 1) && !port_settings_change(display, copy_report - 1, -1));
    CHECK(port_settings_read(display, copy_report, 1, 0, 0, &row) && row.id == PORT_ROW_PERF_COPY);
    CHECK(row.enabled && !strcmp(row.text, "Copy Last 30 Seconds"));
    CHECK(port_settings_read(display, copy_report + 1, 1, 0, 0, &row) && row.id == PORT_ROW_PERF_SAVE);
    CHECK(row.enabled && !strcmp(row.text, "Save Last 30 Seconds"));
    CHECK(!port_settings_change(display, copy_report, -1) && !port_settings_change(display, copy_report + 1, 1));
    const int motion = find_row(PORT_SETTING_MULTIPLAYER_MOTION);
    CHECK(motion >= 0 && port_config_live(PORT_SETTING_MULTIPLAYER_MOTION));
    CHECK(!port_config_current_multiplayer_motion());
    CHECK(port_settings_read(display, motion, 0, 0, 0, &row) && !strcmp(row.detail, "Smooth"));
    CHECK(port_settings_change(display, motion, 1) && port_config_current_multiplayer_motion());
    CHECK(port_settings_read(display, motion, 0, 0, 0, &row) && !strcmp(row.detail, "Current Tick"));
    CHECK(port_settings_change(display, motion, -1) && !port_config_current_multiplayer_motion());
    CHECK(port_settings_change(display, motion, 1) && port_config_current_multiplayer_motion());
    // Variable refresh is off until asked for, and applies at once.
    const int variable = find_row(PORT_SETTING_VARIABLE_REFRESH);
    CHECK(variable == find_row(PORT_SETTING_VSYNC) + 1 && port_config_live(PORT_SETTING_VARIABLE_REFRESH));
    CHECK(!port_config_variable_refresh());
    CHECK(port_settings_read(display, variable, 0, 0, 0, &row) && !strcmp(row.detail, "Off"));
    CHECK(port_settings_change(display, variable, 1) && port_config_variable_refresh() == 1);
    CHECK(port_settings_read(display, variable, 0, 0, 0, &row) && !strcmp(row.detail, "On"));
    CHECK(port_config_fps_cap() == 60 && port_config_vsync() == -1);
    CHECK(port_config_save() == 0 && strstr(ini, "variable_refresh = 1"));
    CHECK(port_settings_read(display, scale, 0, 0, 0, &row) && row.enabled && !strcmp(row.detail, "2x"));
    CHECK(port_config_set(PORT_SETTING_RESOLUTION, "1920x1080") > 0);
    CHECK(port_settings_read(display, scale, 0, 0, 0, &row) && !row.enabled && strstr(row.hint, "Original"));
    CHECK(!port_settings_change(display, scale, 1));
    CHECK(port_config_set(PORT_SETTING_RESOLUTION, "native") > 0);
    CHECK(port_settings_read(display, scale, 0, 0, 0, &row) && row.enabled && !strcmp(row.detail, "2x"));
    port_settings_reset_defaults();
    CHECK(brightness == 3 && subtitles == 1);
    CHECK(!port_config_current_multiplayer_motion() && !port_config_variable_refresh());
    CHECK(port_settings_read(display, scale, 0, 0, 0, &row) && !strcmp(row.detail, "1x (Original)"));
    CHECK(!check_graphics_quality_settings());
    CHECK(!check_splitscreen_settings());
    CHECK(!check_binding_edits());
    CHECK(!check_sharing_defaults());
#if !defined(__ANDROID__)
    CHECK(!check_renderer());
#endif
    return check_context_settings();
}
