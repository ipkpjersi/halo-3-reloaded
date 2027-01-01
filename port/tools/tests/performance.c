// CPU-only frame recorder test. No GPU, real profiles, disk writes or system clipboard.
#include "settings_fixture.h"
#include "../../sdk/runtime/performance.h"
#include "../../sdk/runtime/profile_host.h"
#include "../../sdk/d3d/gpu_host.h"
#include "../../sdk/xam/clipboard.h"

static unsigned long long now = 1000000;
static char clipboard[PORT_CLIPBOARD_MAX], file[512000];
static char recorded[2048000], exported_match[2048000];
static unsigned recordings, reads;
static int process_available = 1;
static unsigned sensor_reads;
static unsigned long long thread_us;
unsigned long long port_profile_thread_id(void) { return 87654321; }
unsigned long long port_profile_thread_cpu(unsigned long long *cycles)
{
    *cycles = thread_us * 2000;
    return thread_us;
}
void *port_gpu_thread_start(void (*entry)(void *), void *param) { (void)entry; (void)param; return 0; }
void port_gpu_thread_join(void *thread) { (void)thread; }
void port_gpu_thread_set_low_priority(void) {}
s_port_gpu_monitor *port_gpu_monitor_create(void) { return NULL; }
void port_gpu_monitor_destroy(s_port_gpu_monitor *m) { (void)m; }
void port_gpu_monitor_lock(s_port_gpu_monitor *m) { (void)m; }
void port_gpu_monitor_unlock(s_port_gpu_monitor *m) { (void)m; }
void port_gpu_monitor_wait(s_port_gpu_monitor *m) { (void)m; }
void port_gpu_monitor_broadcast(s_port_gpu_monitor *m) { (void)m; }
void port_profile_host_pause(void) {}
void port_profile_host_close(void) {}
void port_profile_host_read(profile_host *h)
{
    ++sensor_reads;
    h->system_busy = now * 3;
    h->system_total = now * 4;
    h->gpu_busy = 62;
    h->cpu_mhz = 3690;
    h->gpu_mhz = 1250;
    h->gpu_c = 59;
    h->gpu_limit = 0;
    h->threads[0] = (profile_thread){87654321, 100, now / 2};
    h->threads[1] = (profile_thread){65432187, sensor_reads > 2 ? 200 : 100, now / 4};
    h->count = 2;
}
static double process_extra_ms;
static unsigned copies, saves;
static int clipboard_ok = 1, disk_error;

#ifdef PORT_GAME_DIAGNOSTICS
static int diagnostics;
int PORT_MS_ABI port_diag_enabled(void) { return diagnostics; }
void PORT_MS_ABI port_diag_revoke(void) { diagnostics = 0; }
void PORT_MS_ABI port_diag_event(unsigned code, int a, int b, int c, int d)
{
    (void)code; (void)a; (void)b; (void)c; (void)d;
}
#endif

unsigned long long lan_host_microseconds(void) { return now; }
unsigned port_gpu_cpu_count(void) { return 8; }
double port_gpu_thread_cpu_ms(void) { return now / 4000.0; }
double port_gpu_process_cpu_ms(void) { return process_available ? now / 500.0 + process_extra_ms : -1.0; }
int port_clipboard_set(const char *text)
{
    ++copies;
    if (strlen(text) >= sizeof(clipboard)) return 0;
    memcpy(clipboard, text, strlen(text) + 1);
    return clipboard_ok;
}
unsigned PORT_MS_ABI port_storage_data_write(const char *name, const void *data, unsigned size)
{
    if (!strcmp(name, "performance-last-match.txt") || !strcmp(name, "performance-match.txt")) {
        if (disk_error || size >= sizeof(recorded)) return 1;
        char *out = !strcmp(name, "performance-last-match.txt") ? recorded : exported_match;
        if (out == recorded) ++recordings;
        memcpy(out, data, size);
        out[size] = 0;
        return 0;
    }
    ++saves;
    if (disk_error || strcmp(name, "performance.txt") || size >= sizeof(file)) return 1;
    memcpy(file, data, size);
    file[size] = 0;
    return 0;
}
unsigned PORT_MS_ABI port_storage_data_read(const char *name, void *data, unsigned capacity, unsigned *size)
{
    ++reads;
    if (strcmp(name, "performance-last-match.txt") || !recorded[0]) return 2;
    *size = (unsigned)strlen(recorded);
    if (*size > capacity) return 1;
    memcpy(data, recorded, *size);
    return 0;
}
int PORT_MS_ABI port_storage_data_file(const char *name, char path[PORT_STORAGE_PATH])
{
    snprintf(path, PORT_STORAGE_PATH, "private-folder/%s", name);
    return 1;
}

static void present(unsigned serial, unsigned interval, unsigned timed_serial, float gpu_ms)
{
    now += interval;
    port_perf_frame frame = {
        .serial = serial, .timed_serial = timed_serial, .gpu_ms = gpu_ms,
        .pass = timed_serial == 19 ? "depth_pass" : 0, .pass_us = 13250, .pass_draws = 37,
        .width = 1280, .height = 800, .cap = 40, .api = "Vulkan", .gpu = "Test GPU",
        .begun = now - 12000, .submit = now - 2000, .ended = now,
        .draws = 2, .vertices = 64, .indices = 124, .pipeline_events = 3,
        .begin_us = 1500, .pipeline_us = interval > 50000 ? 3800 : 0
    };
    port_perf_present(&frame);
}

int main(void)
{
    port_config_init();
    port_perf_view view;
    CHECK(!port_perf_enabled() && !port_perf_read(&view));
    CHECK(strstr(port_perf_export(0), "Turn on") && !copies && !saves);
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "detailed") == 1 && port_perf_enabled());
    CHECK(strstr(port_perf_export(1), "No recent") && !saves);
    port_perf_map(123, 2);
    present(1, 25000, 0, -1);
    for (unsigned i = 2; i <= 80; ++i)
        present(i, i == 20 ? 54000 : 25000, i-2, i == 22 ? 41.5f : 18.0f);
    CHECK(port_perf_read(&view) == PORT_PERF_DETAILED && view.target_us == 25000);
    CHECK(strstr(view.headline, "40 FPS") && strstr(view.headline, "54.0 ms"));
    CHECK(strstr(view.detail, "GPU 18.0 ms") && strstr(view.detail, "CPU 25.0%"));
    unsigned peak = 0;
    for (int i = 0; i < PORT_PERF_BINS; ++i)
        if (view.peaks[i] > peak) peak = view.peaks[i];
    CHECK(peak == 54000 && !copies && !saves);
    CHECK(strstr(port_perf_export(0), "copied") && copies == 1 && !saves);
    CHECK(strstr(clipboard, "Test GPU") && strstr(clipboard, "1280x800"));
    CHECK(strstr(clipboard, "1 over 50 ms"));
    CHECK(strstr(clipboard, "map ID 123, mode 2 | GPU 41.5 ms"));
    CHECK(strstr(clipboard, "depth_pass 13.25 ms, 37 draws"));
    CHECK(strstr(clipboard, "pipeline 3.8 ms") && !strstr(clipboard, "private-folder"));
    CHECK(strstr(port_perf_export(1), "private-folder/performance.txt") && saves == 1);
    CHECK(strstr(file, ",123,2,54000,10000,1500,3800,2000,41500,"));
    CHECK(strstr(file, ",18000,0,0,depth_pass,13250,37,0,0\n"));
    CHECK(strstr(file, "game_cpu_us,cpu_window_us"));
    CHECK(!strstr(file, "first_serial"));
    CHECK(!strstr(file, ",41500,0,0,depth_pass"));
    CHECK(strstr(file, "\n0,123,2,25000,10000,1500,0,2000,-1,"));
    CHECK(!strstr(file, "private-folder"));
    // Two GPU submissions for the hitch. A timestamp for just its tail must not be attributed to it.
    present(82, 80000, 80, 17.0f);
    present(83, 25000, 82, 1.0f);
    CHECK(strstr(port_perf_export(0), "copied") && strstr(clipboard, "GPU n/a"));
    port_perf_map(124, 2);
    for (unsigned i = 84; i <= 1300; ++i)
        present(i, 25000, 0, -1);
    CHECK(strstr(port_perf_export(1), "Saved") && strstr(file, "1200 frames"));
    CHECK(!strstr(file, ",123,") && !strstr(file, "41500,") && strstr(file, "map ID 124"));
    CHECK(!strstr(file, "depth_pass") && !strstr(file, "Longest sampled"));
    CHECK(port_perf_read(&view) && strstr(view.headline, "Peak 25.0 ms") && strstr(view.detail, "GPU n/a"));
    clipboard_ok = 0;
    disk_error = 1;
    CHECK(strstr(port_perf_export(0), "unavailable"));
    CHECK(strstr(port_perf_export(1), "Could not save"));
    now += 31000000;
    CHECK(strstr(port_perf_export(0), "No recent"));
    port_perf_reset();
    CHECK(!port_perf_read(&view));
#ifdef PORT_GAME_DIAGNOSTICS
    // An unexpected stutter can still be reported with the overlay hidden.
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "off") == 1);
    diagnostics = 1;
    clipboard_ok = 1;
    const unsigned before = copies;
    CHECK(port_perf_enabled());
    // Cross the physical end of the ring, then verify both halves of the snapshot.
    for (unsigned i = 1; i <= 32772; ++i)
        present(i, i == 32768 ? 60000 : 25000, 0, -1);
    CHECK(!port_perf_read(&view) && copies == before);
    CHECK(strstr(port_perf_export(0), "copied") && strstr(clipboard, "Worst frame 60.0 ms"));
    CHECK(strstr(clipboard, "0.10 s ago"));
    diagnostics = 0;
    CHECK(!port_perf_enabled() && strstr(port_perf_export(0), "Turn on"));
#endif
    clipboard_ok = 1;
    disk_error = 0;
    port_perf_reset();
    CHECK(strstr(port_perf_match_export(1), "No match") && !recordings);
#ifdef PORT_GAME_DIAGNOSTICS
    diagnostics = 1; // The same test must work without ever displaying the overlay.
#endif
    CHECK(port_perf_enabled());
    present(1, 25000, 0, -1);
    port_perf_map(490, 2);
    port_perf_match_begin(490);
    present(2, 1200000, 0, -1); // map load must not become the match peak
    for (unsigned i = 3; i <= 1602; ++i) {
        if (i == 22) process_extra_ms = 2220; // four additional cores busy during the first CPU sample
        present(i, i == 22 ? 80000 : 25000, i - 2, i == 24 ? 46.5f : 18.0f);
    }
    CHECK(!recordings && strstr(port_perf_match_export(0), "No match"));
    port_perf_match_end();
    port_perf_map(-1, 3);
    for (unsigned i = 1603; i <= 3002; ++i)
        present(i, i == 1603 ? 500000 : 25000, i - 2, 10.0f);
    port_perf_match_flush();
    port_perf_match_flush();
    CHECK(recordings == 1 && strstr(recorded, "Map ID 490 | 40.0") && strstr(recorded, "\n40055.0,"));
    CHECK(strstr(recorded, "1600 frames") && strstr(recorded, "1 over 50 ms"));
    CHECK(strstr(recorded, "Worst frame 80.00 ms at 0.56 s | GPU 46.5 ms"));
    CHECK(strstr(recorded, "Game CPU 25.7%") && strstr(recorded, "Busiest CPU sample 75.0%"));
    CHECK(strstr(recorded, "depth_pass 13.25 ms") && strstr(recorded, "Draw span 10.00 ms"));
    CHECK(strstr(recorded, "1600 samples") && strstr(recorded, "game_cpu_pct"));
    CHECK(!strstr(recorded, "private-folder") && !strstr(recorded, "partial"));
    CHECK(strstr(port_perf_export(1), "Saved") && strstr(file, "map ID -1") && !strstr(file, "490,2,"));
    port_perf_reset();
#ifdef PORT_GAME_DIAGNOSTICS
    diagnostics = 0;
#else
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "off") == 1);
#endif
    const unsigned prior_reads = reads;
    CHECK(!port_perf_enabled() && strstr(port_perf_match_export(0), "copied"));
    CHECK(reads == prior_reads + 1 && strstr(clipboard, "Worst frame 80.00 ms"));
    CHECK(!strstr(clipboard, "end_ms") && !strstr(clipboard, "private-folder"));
    CHECK(strstr(port_perf_match_export(1), "private-folder/performance-match.txt"));
    CHECK(!strcmp(exported_match, recorded) && strstr(file, "map ID -1"));
    port_perf_match_begin(100);
    port_perf_match_flush();
    CHECK(recordings == 1);
    // Enable in the middle, then opt out before the match ends.
    port_perf_match_begin(200);
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "fps") == 1);
    present(1, 25000, 0, -1);
    present(2, 75000, 0, -1);
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "off") == 1);
    port_perf_reset();
    port_perf_match_end();
    port_perf_match_flush();
    CHECK(recordings == 1);
    // A long custom game crosses the timeline capacity. Retain the first
    // hitch, all elapsed time and the final row on leaving.
    port_perf_match_begin(300);
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "graph") == 1);
    process_available = 0;
    present(1, 25000, 0, -1);
    for (unsigned i = 2; i <= 1803; ++i)
        present(i, i == 2 ? 2000000 : 1000000, i - 1, 18.0f);
    CHECK(strstr(port_perf_match_export(0), "copied") && strstr(clipboard, "Map ID 490"));
    port_perf_match_flush();
    CHECK(recordings == 2 && strstr(recorded, "Map ID 300 | partial capture, 1803.00 s, 1802 frames"));
    CHECK(strstr(recorded, "Game CPU n/a") && strstr(recorded, "Worst frame 2000.00 ms at 2.00 s | GPU 18.0 ms"));
    CHECK(strstr(recorded, "\n3000.0,3000.0,2,") && strstr(recorded, "\n1803000.0,2000.0,2,"));
    CHECK(strstr(exported_match, "Map ID 490"));
    clipboard_ok = 0;
    CHECK(strstr(port_perf_match_export(0), "unavailable"));
    clipboard_ok = 1;
    recorded[0] = '?';
    CHECK(strstr(port_perf_match_export(1), "unreadable") && strstr(exported_match, "Map ID 490"));
    recorded[0] = 'H';
    // Postgame export can happen before map disposal. A failed automatic
    // write must not make the player unknowingly share an older match.
    disk_error = 1;
    port_perf_match_begin(400);
    present(1804, 25000, 0, -1);
    present(1805, 55000, 0, -1);
    port_perf_match_end();
    CHECK(strstr(port_perf_match_export(1), "Could not save"));
    CHECK(strstr(port_perf_match_export(0), "copied") && strstr(clipboard, "Map ID 400"));
    CHECK(strstr(clipboard, "GPU n/a") && strstr(recorded, "Map ID 300"));
    disk_error = 0;
    CHECK(strstr(port_perf_match_export(1), "Saved") && strstr(exported_match, "Map ID 400"));
    port_perf_match_flush();
    CHECK(recordings == 3 && !strcmp(recorded, exported_match));
    CHECK(!port_profile_enabled() && !sensor_reads && !strstr(recorded, "Profiled frames"));
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "off") == 1);
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_PROFILING, "1") == 1 && port_perf_enabled());
    port_perf_reset();
    process_available = 1;
    port_perf_match_begin(320);
    present(1, 25000, 0, -1);
    CHECK(port_profile_enabled() && port_config_profiling_explicit() && !port_perf_read(&view));
    port_profile_sample();
    for (unsigned i = 2; i <= 1602; ++i) {
        port_profile_probe p = {0};
        if (i == 403) {
            // A single bot decision on the oldest retained frame.
            port_profile_step(&p, pp_bots);
            thread_us += 100;
            now += 150;
        }
        port_profile_step(&p, pp_ai);
        thread_us += 500;
        now += 1000;
        port_profile_step(&p, pp_wait_record);
        if (i == 5) now += 90000;
        port_profile_step(&p, pp_none);
        if (i == 10) {
            port_profile_step(&p, pp_pipeline_wait);
            now += 150;
            port_profile_step(&p, pp_interpolation);
            now += 50;
            port_profile_step(&p, pp_visibility);
            now += 75;
            port_profile_step(&p, pp_submit_visibility);
            now += 25;
            port_profile_step(&p, pp_view_draw);
            now += 100;
            port_profile_step(&p, pp_none);
        }
        port_profile_particles(236);
        port_profile_world((int)i, 140, 9, 28);
        present(i, 24000, i - 2, 16.0f);
        if (i == 7) {
            const port_profile_pass spans[] = {{"depth_test", 1024, 1024, 8, 18, 3500},
                                                {"light_test", 1280, 800, 2, 36, 4500}};
            port_profile_gpu(5, spans, 2, 0);
        }
        port_profile_sample();
        if (i == 12) {
            // A normal frame, not a hitch. Retired results belong to frame 10 only.
            const port_profile_pass passes[] = {{"render_pass", 10, 10, 2, 4, 710},
                {"depth_pass", 10, 10, 3, 1, 180}, {"dispatch", 1, 1, 1, 0, 60},
                {"dispatch", 1, 1, 1, 0, 55}, {"copy_image", 10, 10, 1, 0, 70}};
            port_profile_gpu(10, passes, 5, 1);
            port_profile_gpu(10, passes, 5, 1);
        }
        if (i == 120) {
            CHECK(strstr(port_perf_export(1), "Saved") && strstr(file, "light_test,1280,800,2,36,4500"));
            CHECK(strstr(file, "system_gpu_pct") && strstr(file, "command_wait,90000,0,"));
            CHECK(strstr(file, "age_us,first_serial,last_serial,draws,pipeline_events"));
            CHECK(strstr(file, "view_draw_us,tick,objects,actors,active_bodies,particles,cap_fps\n"));
            CHECK(strstr(file, "\n2875400,5,5,2,3,0,0,0,90000,0,1,1,0,2,0,0,0,0,0,8000,0,0,0,0,0,5,140,9,28,236,40\n"));
            CHECK(strstr(file, "\n2750000,10,10,2,3,0,0,0,0,0,1,1,1,5,2,710,180,115,70,0,150,50,75,25,100,10,140,9,28,236,40\n"));
            CHECK(strstr(file, "\n0,120,120,2,3,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,120,140,9,28,236,40\n"));
        }
    }
    port_perf_match_end();
    port_perf_match_flush();
    CHECK(sensor_reads > 30 && recordings == 4);
    CHECK(strstr(recorded, "Profiled frames 1601") && strstr(recorded, "Frame 115.000 ms"));
    CHECK(strstr(recorded, "draws 2, tick 5") && strstr(recorded, "objects 140, actors 9, active bodies 28, particles 236"));
    CHECK(strstr(recorded, "Vertices 64, indices 124, pipeline events 3"));
    CHECK(strstr(recorded, "GPU passes 2") && strstr(recorded, "0,depth_test,1024,1024,8,18,3500"));
    CHECK(strstr(recorded, "1,light_test,1280,800,2,36,4500") && strstr(recorded, "ai,1000,500,1000000"));
    CHECK(strstr(recorded, ",75,62,3690,1250,-1,59,-1,-1,0,") && strstr(recorded, ",50.00,50,ai "));
    CHECK(!strstr(recorded, "87654321") && !strstr(recorded, "65432187"));
    CHECK(strstr(port_perf_export(1), "Saved") && !strstr(file, "light_test"));
    CHECK(strstr(file, "1200 frames,") && strstr(file, "Profiled frames 1200,"));
    CHECK(strstr(file, "ai,1200,1200.000,600.000,") && strstr(file, "command_wait,1200,0.000,"));
    CHECK(strstr(file, "bots,1,0.150,0.100,"));
    // Export again without presenting. Part of the oldest second has expired.
    now += 50000;
    CHECK(strstr(port_perf_export(1), "Saved") && strstr(file, "1198 frames,"));
    CHECK(strstr(file, "Profiled frames 1198,") && strstr(file, "ai,1198,1198.000,599.000,"));
    CHECK(strstr(file, "bots,0,0.000,") && !strstr(file, "bots,150,100,"));
    CHECK(strstr(port_perf_match_export(0), "copied") && strstr(clipboard, "Map ID 320"));
    CHECK(strstr(clipboard, "Largest measured CPU total ai") && strstr(clipboard, "Largest wait total command_wait"));
    // The first submission retires before present, the second after it.
    // Keep both lists and reject a duplicate even though a single GPU time
    // for the entire interval cannot be established.
    port_perf_map(340, 2); // old scene counts must not leak into the new map
    port_perf_match_begin(340);
    present(1603, 25000, 0, -1);
    const port_profile_pass first = {"first_buffer", 64, 32, 1, 80, 1440};
    const port_profile_pass second = {"second_buffer", 128, 64, 2, 40, 2300};
    port_profile_gpu(1604, &first, 1, 0);
    present(1605, 200000, 0, -1);
    port_profile_gpu(1605, &second, 1, 0);
    port_profile_gpu(1605, &second, 1, 0);
    present(1606, 20000, 1605, 4.0f);
    CHECK(strstr(port_perf_export(1), "Saved"));
    CHECK(strstr(file, "\n20000,1604,1605,2,3,0,0,0,0,0,2,2,0,2,0,0,0,0,0,3740,0,0,0,0,0,-1,-1,-1,-1,-1,40\n"));
    port_perf_match_flush();
    CHECK(strstr(recorded, "GPU passes 2, submissions 2/2"));
    CHECK(strstr(recorded, "first_buffer,64,32,1,80,1440,1") && strstr(recorded, "second_buffer,128,64,2,40,2300,2"));
    CHECK(!strstr(recorded, "light_test") && strstr(recorded, "GPU n/a"));
    // Long capture, capacity limit on pass lists, unavailable readings.
    port_perf_match_begin(390);
    present(1607, 20000, 0, -1);
    present(1608, 1150000, 0, -1);
    static port_profile_pass overflow[PORT_PROFILE_PASSES + 1];
    for (unsigned i = 0; i <= PORT_PROFILE_PASSES; ++i) overflow[i] = first;
    port_profile_gpu(1608, overflow, PORT_PROFILE_PASSES + 1, 0);
    for (unsigned i = 1609; i <= 3410; ++i) {
        present(i, 1000000, 0, -1);
        port_profile_sample();
    }
    port_perf_match_flush();
    CHECK(strstr(recorded, "Profiled frames 1803") && strstr(recorded, "GPU passes 500 (truncated)"));
    CHECK(strstr(recorded, "499,first_buffer,") && !strstr(recorded, "500,first_buffer,"));
    CHECK(strstr(recorded, "GPU passes 0 (unavailable)") && strstr(recorded, "1803150.0,"));
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_PROFILING, "0") == 1);
    port_perf_reset();
    CHECK(!port_profile_enabled() && !port_perf_enabled() && !port_config_profiling_explicit());
    CHECK(strstr(port_perf_match_export(1), "Saved") && !strcmp(recorded, exported_match));
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_OVERLAY, "fps") == 1);
    port_perf_match_begin(480);
    present(1, 25000, 0, -1);
    present(2, 25000, 0, -1);
    port_perf_match_flush();
    CHECK(strstr(recorded, "Map ID 480") && !strstr(recorded, "Profiled frames") && !strstr(recorded, "first_buffer"));
    // A dev upgrade should capture the next match without a manual save or an overlay.
    port_perf_reset();
    memset(&g_config, 0, sizeof(g_config));
    copy_string(ini, sizeof(ini), "[network]\ndiagnostics = share\nbot_telemetry = full\nsharing_chosen = 1\n");
    launch_name = "HALO3_RELEASE_VERSION";
    launch_value = "dev-1237919a";
    port_config_init();
    CHECK(port_perf_enabled() && !port_config_performance_overlay());
    CHECK(port_config_performance_profiling() && !port_config_profiling_explicit());
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_PROFILING, "1") == 1 && port_config_profiling_explicit());
    CHECK(port_config_set(PORT_SETTING_PERFORMANCE_PROFILING, "auto") == 1 && !port_config_profiling_explicit());
    port_perf_match_begin(520);
    present(1, 25000, 0, -1);
    present(2, 25000, 0, -1);
    port_perf_match_flush();
    CHECK(strstr(recorded, "Map ID 520") && strstr(recorded, "Profiled frames 1,"));
    port_perf_reset();
    memset(&g_config, 0, sizeof(g_config));
    launch_value = "v1.0.0";
    copy_string(ini, sizeof(ini), "[network]\ndiagnostics = auto\nbot_telemetry = auto\n");
    port_config_init();
    CHECK(!port_perf_enabled() && !port_profile_enabled());
    port_profile_shutdown();
    return 0;
}
