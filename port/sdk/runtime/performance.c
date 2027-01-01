// A rolling frame history and one local multiplayer report. Sharing is manual.
#include "performance.h"
#include "port_config.h"
#include "diagnostics.h"
#include "../d3d/gpu_crt.h"
#include "../d3d/gpu_host.h"
#include "../kernel/storage.h"
#include "../online/lan_host.h"
#include "../xam/clipboard.h"

#ifdef _WIN32
#include "../kernel/win32_host.h"
PORT_HOST_IMPORT(void *, GetCurrentThread, 0, (void));
PORT_HOST_IMPORT(int, GetThreadTimes, 20, (void *, unsigned long long *, unsigned long long *,
                                          unsigned long long *, unsigned long long *));
#endif

enum { capacity = 32768, history_us = 30000000, graph_us = 5000000 };
typedef struct {
    unsigned long long end;
    unsigned serial, interval, begin, draw, submit, pipeline;
    int gpu, map, mode;
    unsigned cpu, cpu_frames; // one total per half-second window, including on Windows
    unsigned process, window; // CPU time across all game threads and matching wall time, in us
    unsigned cap;
    const char *pass;
    unsigned pass_us, pass_draws;
} sample;

typedef struct {
    unsigned next, count, width, height, cap, cores;
    char api[32], gpu[128];
    port_perf_view view;
    sample frames[capacity];
} history;

static history live;
static unsigned char busy;
static unsigned long long map_mode = ~0ull;
static unsigned long long last_end, cpu_start, last_view;
static unsigned last_serial, cpu_frames;
static double cpu_base, process_base;
static void clear_scene(void);

PORT_MS_ABI void port_perf_map(int map, int mode)
{
    const unsigned long long pair = ((unsigned long long)(unsigned)mode << 32) | (unsigned)map;
    __atomic_store_n(&map_mode, pair, __ATOMIC_RELAXED);
    clear_scene();
}

int port_perf_enabled(void)
{
    return port_config_performance_overlay() != PORT_PERF_OFF || port_diag_enabled() || port_config_performance_profiling();
}

// Never block the graphics thread on a report, clipboard owner or filesystem.
static int enter(void) { return !__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE); }
static void leave(void) { __atomic_clear(&busy, __ATOMIC_RELEASE); }

static void match_interrupt(int discard);
static void switch_profiler(int on);

static double thread_ms(void)
{
#ifdef _WIN32
    // Windows accounts in scheduler quanta. Only use differences over many frames.
    unsigned long long creation, exit_time, kernel, user;
    if (!host_GetThreadTimes(host_GetCurrentThread(), &creation, &exit_time, &kernel, &user)) return -1;
    return (double)(kernel + user) / 10000.0;
#else
    return port_gpu_thread_cpu_ms();
#endif
}

static sample *recent(history *h, unsigned age)
{
    return &h->frames[(h->next - 1u - age) % capacity];
}

static void clear_history(void)
{
    live.count = live.next = 0;
    live.api[0] = live.gpu[0] = 0;
    last_end = last_view = 0;
    memset(&live.view, 0, sizeof(live.view));
}

void port_perf_reset(void)
{
    if (enter()) {
        switch_profiler(0);
        match_interrupt(1);
        clear_history();
        leave();
    } else {
        // One writer. The next present starts a new history after the reader finishes.
        switch_profiler(-1);
        last_end = 0;
    }
}

typedef struct {
    unsigned frames, elapsed, peak, gpu_count, cpu_count;
    unsigned long long gpu, cpu, process, window;
    const sample *slowest;
} totals;

static void add(totals *t, const sample *s)
{
    ++t->frames;
    t->elapsed += s->interval;
    if (!t->slowest || s->interval > t->peak) {
        t->peak = s->interval;
        t->slowest = s;
    }
    if (s->gpu >= 0) {
        ++t->gpu_count;
        t->gpu += (unsigned)s->gpu;
    }
    t->cpu_count += s->cpu_frames;
    t->cpu += s->cpu;
    t->process += s->process;
    t->window += s->window;
}

static void average(char out[24], unsigned long long sum, unsigned count)
{
    if (count) snprintf(out, 24, "%.1f ms", (double)sum / count / 1000.0);
    else memcpy(out, "n/a", 4);
}

static void cpu_percent(char out[24], unsigned long long process, unsigned long long window, unsigned cores)
{
    if (window && cores) snprintf(out, 24, "%.1f%%", 100.0 * process / window / cores);
    else memcpy(out, "n/a", 4);
}

static const char *platform(void)
{
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#else
    return "Linux";
#endif
}

static const char *saved_notice(const char *name)
{
    static char notice[256];
    char path[PORT_STORAGE_PATH];
    if (port_storage_data_file(name, path) && strlen(path) <= 200)
        snprintf(notice, sizeof(notice), "Saved %s", path);
    else
        snprintf(notice, sizeof(notice), "Saved %s in your game data folder.", name);
    return notice;
}

#include "performance_profile.inl"
#include "performance_match.inl"

void port_profile_gpu(unsigned serial, const port_profile_pass *passes, unsigned n, int truncated)
{
    if (!serial || !n || !port_profile_enabled() || !enter()) return;
    // A synchronous readback can retire the first command buffer before
    // the frame presents. Later buffers retire against the saved range.
    if (serial > last_serial) attach_passes(&submitting, serial, passes, n, truncated);
    else retire_passes(serial, passes, n, truncated);
    if (match.active)
        for (unsigned i = 0; i < pp_hitches; ++i)
            attach_passes(&deep.worst[i], serial, passes, n, truncated);
    for (unsigned i = 0; i < pp_recent; ++i)
        attach_passes(&recent_profile.seconds[i].worst, serial, passes, n, truncated);
    leave();
}

static void refresh_view(unsigned long long now, int mode)
{
    port_perf_view *v = &live.view;
    memset(v, 0, sizeof(*v));
    totals t = {0};
    unsigned peak = 0;
    for (unsigned i = 0; i < live.count; ++i) {
        const sample *s = recent(&live, i);
        const unsigned long long age = now - s->end;
        if (age >= graph_us || (mode == PORT_PERF_FPS && age >= 500000)) break;
        const unsigned bin = PORT_PERF_BINS - 1 - (unsigned)(age * PORT_PERF_BINS / graph_us);
        if (s->interval > v->peaks[bin]) v->peaks[bin] = s->interval;
        if (s->interval > peak) peak = s->interval;
        if (age < 500000) add(&t, s);
        else if (!t.window && !t.cpu_count && (s->cpu_frames || s->window) && age < 1000000) {
            t.cpu = s->cpu;
            t.cpu_count = s->cpu_frames;
            t.process = s->process;
            t.window = s->window;
        }
    }
    if (!t.elapsed) return;
    const unsigned fps = (unsigned)(1000000.0 * t.frames / t.elapsed + 0.5);
    if (mode == PORT_PERF_FPS) {
        snprintf(v->headline, sizeof(v->headline), "%u FPS", fps);
        return;
    }
    const unsigned mean = t.elapsed / t.frames;
    v->target_us = live.cap ? 1000000 / live.cap : 0;
    const unsigned base = v->target_us ? v->target_us : mean;
    v->ceiling_us = peak > base * 2 ? peak : base * 2;
    snprintf(v->headline, sizeof(v->headline), "%u FPS    %.1f ms    Peak %.1f ms", fps, mean / 1000.0, peak / 1000.0);
    char cpu[24], gpu[24], process[24];
    cpu_percent(process, t.process, t.window, live.cores);
    average(cpu, t.cpu, t.cpu_count);
    average(gpu, t.gpu, t.gpu_count);
    snprintf(v->detail, sizeof(v->detail), "CPU %s   Draw %s   GPU %s", process, cpu, gpu);
}

// The renderer is the sole producer. Use the original submission serial, never
// the current frame, for a GPU query that completed several frames later.
void port_perf_present(const port_perf_frame *f)
{
    if (!enter()) return;
    switch_profiler(port_config_performance_profiling());
    const unsigned long long now = f->ended;
    if (!last_end || now <= last_end || now - last_end > history_us || f->serial <= last_serial) {
        match_interrupt(!last_end);
        clear_history();
        if (port_profile_enabled()) {
            clear_probes();
            submitting.count = submitting.retired = submitting.last_retired = submitting.truncated = 0;
            clear_recent_profile();
        }
        cpu_start = last_end = now;
        last_serial = f->serial;
        cpu_base = thread_ms();
        process_base = port_gpu_process_cpu_ms();
        live.cores = port_gpu_cpu_count();
        cpu_frames = 0;
        snprintf(live.api, sizeof(live.api), "%s", f->api);
        snprintf(live.gpu, sizeof(live.gpu), "%s", f->gpu);
        match_baseline(now);
        leave();
        return;
    }
    if (f->timed_serial && f->gpu_ms >= 0 && f->gpu_ms < 30000) {
        for (unsigned i = 0; i < live.count && i < 16; ++i) {
            sample *old = recent(&live, i);
            if (old->serial == f->timed_serial && old->gpu < 0) {
                old->gpu = (int)(f->gpu_ms * 1000.0f + 0.5f);
                if (f->pass) {
                    old->pass = f->pass;
                    old->pass_us = f->pass_us;
                    old->pass_draws = f->pass_draws;
                }
                match_gpu(old);
                break;
            }
        }
    }
    sample *s = &live.frames[live.next];
    const unsigned long long pair = __atomic_load_n(&map_mode, __ATOMIC_RELAXED);
    // Multiple command buffers can feed one present. A single timestamp pair
    // would cover only its tail, so leave that GPU measurement unavailable.
    *s = (sample){.end = now, .serial = f->serial == last_serial + 1 ? f->serial : 0,
        .interval = (unsigned)(now - last_end), .gpu = -1,
        .begin = f->begin_us, .pipeline = f->pipeline_us,
        .draw = f->begun && f->submit >= f->begun ? (unsigned)(f->submit - f->begun) : 0,
        .submit = (unsigned)(now - f->submit),
        .mode = (int)(pair >> 32), .map = (int)pair, .cap = f->cap};
    ++cpu_frames;
    if (now - cpu_start >= 500000) {
        const double cpu = thread_ms();
        const double process = port_gpu_process_cpu_ms();
        if (process_base >= 0 && process >= process_base && process - process_base < 4294967.0) {
            s->process = (unsigned)((process - process_base) * 1000.0);
            s->window = (unsigned)(now - cpu_start);
        }
        if (cpu_base >= 0 && cpu >= cpu_base && cpu - cpu_base < 60000) {
            s->cpu = (unsigned)((cpu - cpu_base) * 1000.0);
            s->cpu_frames = cpu_frames;
        }
        cpu_start = now;
        cpu_base = cpu;
        process_base = process;
        cpu_frames = 0;
    }
    live.next = (live.next + 1) % capacity;
    if (live.count < capacity) ++live.count;
    while (live.count && now - recent(&live, live.count - 1)->end >= history_us) --live.count;
    last_end = now;
    const unsigned first_serial = last_serial + 1;
    last_serial = f->serial;
    live.cap = f->cap;
    live.width = f->width;
    live.height = f->height;
    collect_profile(s, match.active && !match.stopped && match.baseline, match.start, first_serial, f);
    match_frame(s);
    const int mode = port_config_performance_overlay();
    if (mode && now - last_view >= 200000) {
        refresh_view(now, mode);
        last_view = now;
    }
    leave();
}

PORT_MS_ABI int port_perf_read(port_perf_view *out)
{
    const int mode = port_config_performance_overlay();
    if (!mode || !enter()) return 0;
    *out = live.view;
    leave();
    return out->headline[0] ? mode : 0;
}

// Export only these values. Keep profile data, network identifiers, machine
// paths, launch arguments and the rest of the log out of the shared text.
static void summary(char *out, size_t size, history *h)
{
    totals t = {0};
    unsigned over_50ms = 0, sampled = 0;
    const sample *heaviest = NULL;
    for (unsigned i = 0; i < h->count; ++i) {
        const sample *s = recent(h, i);
        add(&t, s);
        if (s->interval > 50000) ++over_50ms;
        if (s->pass) {
            ++sampled;
            if (!heaviest || s->pass_us > heaviest->pass_us) heaviest = s;
        }
    }
    const sample *peak = t.slowest;
    char cpu[24], gpu[24], peak_gpu[24], process[24];
    cpu_percent(process, t.process, t.window, h->cores);
    average(cpu, t.cpu, t.cpu_count);
    average(gpu, t.gpu, t.gpu_count);
    average(peak_gpu, peak->gpu < 0 ? 0u : (unsigned)peak->gpu, peak->gpu >= 0);
    char pass[192] = {0};
    if (heaviest)
        snprintf(pass, sizeof(pass), "Longest sampled GPU pass (across %u frames): %.48s %.2f ms, %u draws, %.2f s ago\n",
            sampled, heaviest->pass, heaviest->pass_us / 1000.0, heaviest->pass_draws,
            (recent(h, 0)->end - heaviest->end) / 1e6);
    const char *version = port_config_release_version();
    snprintf(out, size,
        "Halo 3 Reloaded %s | %s | %s | %s | %u logical CPUs\n"
        "Latest: %ux%u, cap %u (0 = uncapped), VSync %d (-1 = auto), interpolation %d\n"
        "%.2f s, %u frames, %.1f FPS, %u over 50 ms | Game CPU %s, draw CPU %s, GPU %s (%u samples)\n"
        "Worst frame %.1f ms, %.2f s ago | map ID %d, mode %d | GPU %s\n"
        "On that frame: draw span %.1f ms, frame begin %.1f ms, pipeline %.1f ms, submit/present %.1f ms\n"
        "%sDraw distance %.0fx, AF %ux, AA %u, sharpening %u, shadows %u/%u, AO %u, reflections %u",
        *version ? version : "(unversioned)", platform(), h->api, h->gpu, h->cores,
        h->width, h->height, h->cap, port_config_vsync(), port_config_frame_interpolation(),
        t.elapsed / 1e6, t.frames, 1e6 * t.frames / t.elapsed, over_50ms, process, cpu, gpu, t.gpu_count,
        t.peak / 1000.0, (recent(h, 0)->end - peak->end) / 1e6, peak->map, peak->mode, peak_gpu,
        peak->draw / 1000.0, peak->begin / 1000.0, peak->pipeline / 1000.0, peak->submit / 1000.0,
        pass, (double)port_config_draw_distance(), port_config_anisotropy(), port_config_antialiasing(),
        port_config_sharpening(), port_config_shadow_resolution(), port_config_shadow_quality(),
        port_config_ambient_occlusion(), port_config_reflections());
}

static const char *save(history *h, const char *head, const profile_snapshot *profile)
{
    const size_t capacity_bytes = 2048 + h->count * 224u + (profile ? pp_report_bytes + profile->count * 352u : 0);
    char *file = (char *)malloc(capacity_bytes);
    if (!file) return "Not enough memory to save. Try Copy Last 30 Seconds.";
    size_t len = (size_t)snprintf(file, capacity_bytes,
        "%s\n\nFrame times in microseconds, oldest first. Relative to the last present.\n"
        "Draw span is elapsed time including frame begin and waits. Pipeline work can overlap it.\n"
        "GPU -1 means unavailable, pending or split submission. CPU totals cover the preceding CPU frame count.\n"
        "The longest GPU pass is shown only on frames with pass sampling. Blank means no sample.\n"
        "cpu_total_us covers the draw thread. Game CPU covers all game threads over cpu_window_us. A zero window means no sample.\n"
        "age_us,map_id,mode,frame_us,draw_span_us,begin_us,pipeline_us,submit_present_us,gpu_us,cpu_total_us,cpu_frames,top_pass,pass_us,pass_draws,game_cpu_us,cpu_window_us\n", head);
    for (unsigned i = h->count; i > 0; --i) {
        const sample *s = recent(h, i - 1);
        len += (size_t)snprintf(file + len, capacity_bytes - len,
            "%u,%d,%d,%u,%u,%u,%u,%u,%d,%u,%u,%.48s,%u,%u,%u,%u\n", (unsigned)(recent(h, 0)->end - s->end),
            s->map, s->mode, s->interval, s->draw, s->begin, s->pipeline, s->submit, s->gpu, s->cpu, s->cpu_frames,
            s->pass ? s->pass : "", s->pass_us, s->pass_draws, s->process, s->window);
    }
    if (profile && (!append_rows(file, capacity_bytes, &len, h, profile) ||
                    !append_recent(file, capacity_bytes, &len, &profile->log, recent(h, h->count - 1)->end, recent(h, 0)->end))) {
        free(file);
        return "Could not prepare the profiling report.";
    }
    const unsigned result = port_storage_data_write("performance.txt", file, (unsigned)len);
    free(file);
    if (result) return "Could not save performance.txt. Check free space or try Copy Last 30 Seconds.";
    return saved_notice("performance.txt");
}

PORT_MS_ABI const char *port_perf_export(int save_file)
{
    if (!port_perf_enabled()) return "Turn on Performance Profiling or the overlay, play for a few seconds, then try again.";
    const int snapshot = save_file && port_profile_enabled();
    history *h = (history *)malloc(sizeof(history) + (snapshot ? sizeof(profile_snapshot) + capacity * sizeof(profile_row) : 0));
    if (!h) return "Not enough memory for a performance report.";
    profile_snapshot *profile = snapshot ? (profile_snapshot *)(h + 1) : NULL;
    if (!enter()) {
        free(h);
        return "Performance data is busy. Try again.";
    }
    // Copy just the occupied parts of the ring while the producer is excluded.
    memcpy(h, &live, __builtin_offsetof(history, frames));
    const unsigned first = h->count < h->next ? h->next - h->count : 0;
    memcpy(h->frames + first, live.frames + first, (h->next - first) * sizeof(sample));
    if (h->count > h->next) {
        const unsigned tail = h->count - h->next;
        memcpy(h->frames + capacity - tail, live.frames + capacity - tail, tail * sizeof(sample));
    }
    const unsigned long long now = lan_host_microseconds();
    while (h->count && now - recent(h, h->count - 1)->end >= history_us) --h->count;
    const int complete = !profile || snapshot_recent(profile, h);
    leave();
    if (!complete) {
        free(h);
        return "Not enough memory for an accurate rolling profile. Try Copy Last 30 Seconds.";
    }
    const char *message = "No recent frames. Play for a few seconds and try again.";
    if (h->count) {
        char text[PORT_CLIPBOARD_MAX];
        summary(text, sizeof(text), h);
        message = save_file ? save(h, text, profile) : port_clipboard_set(text)
            ? "Performance summary copied. Paste it into your bug report."
            : "System clipboard unavailable. Use Save Last 30 Seconds instead.";
    }
    free(h);
    return message;
}
