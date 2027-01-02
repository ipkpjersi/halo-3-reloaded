// Detailed profiling stays local. No sensor, thread snapshot
// or file access on the renderer. Producers publish short completed spans.
#include "profile_host.h"
typedef unsigned long long prof_time;
enum { pp_windows = 900, pp_recent = 31, pp_hitches = 5, pp_report_bytes = 1536 * 1024 };
static const char *const zone_name[pp_count] = {
    "none", "simulation", "ai", "objects", "physics", "effects", "network", "game_audio",
    "render", "commands", "bots", "render_wait", "command_wait", "gpu_fence", "acquire",
    "frame_pacing", "lock", "audio_mixer", "textures", "pipeline_wait", "interpolation",
    "visibility", "submit_visibility", "view_draw"
};

typedef struct {
    prof_time wall, cpu, cycles, thread;
    unsigned calls, missing;
} zone_sum;
typedef struct {
    int tick, objects, actors, bodies, particles;
    prof_time observed, particles_observed;
} scene_load;
typedef struct {
    zone_sum zones[pp_count];
    scene_load scene;
    unsigned draws, pipeline_events;
    prof_time vertices, indices;
} profile_work;
typedef struct {
    prof_time id, birth;
    unsigned alias, us;
} thread_delta;
typedef struct {
    prof_time end, duration;
    int game_tenths;
    int cpu_busy, gpu_busy, cpu_mhz, gpu_mhz, cpu_c, gpu_c, thermal, cpu_limit, gpu_limit;
} profile_gauges;
typedef struct {
    profile_gauges data;
    unsigned count, truncated;
    thread_delta threads[profile_thread_limit];
} profile_reading;
typedef struct {
    prof_time end, duration;
    unsigned frames, max_frame;
    profile_work work;
    profile_gauges system;
    unsigned top_alias, top_us;
} profile_period;
typedef struct {
    prof_time end;
    unsigned first, serial, interval, count, retired, last_retired;
    int truncated;
    profile_work work;
    unsigned submission[PORT_PROFILE_PASSES];
    port_profile_pass passes[PORT_PROFILE_PASSES];
} profile_hitch;
typedef struct {
    prof_time cpu, duration;
    unsigned alias, roles, peak;
} profile_total;
typedef struct {
    unsigned count, step, nthreads, overflow, sensor_samples, frames;
    prof_time last_sensor;
    profile_total threads[profile_thread_limit];
    profile_hitch worst[pp_hitches];
    profile_period periods[pp_windows];
} profile_match_log;
typedef struct {
    profile_period period;
    profile_reading reading;
    profile_hitch worst;
} profile_second;
typedef struct {
    profile_second seconds[pp_recent];
} profile_recent_log;

static profile_work pending_work;
static unsigned char work_busy, sensor_busy;
static unsigned profiling, generation, sensor_stop;
static void *sensor_worker;
static s_port_gpu_monitor *sensor_monitor;
static profile_reading latest;
static profile_match_log deep;
static profile_recent_log recent_profile;
static profile_hitch submitting;

// A save can cut through any second. Keep only the per-frame work needed
// to rebuild that boundary, aligned by age with the rolling frame history.
enum { work_page = 256 };
// Per-present summaries live only in the opt-in paged ring. Keep the original
// submission range even when one present needs more than one command buffer.
typedef struct {
    unsigned first, last, retired, last_retired, truncated;
    unsigned count, dispatches, render, depth, dispatch, copy, other;
} pass_totals;
typedef struct {
    profile_work work;
    pass_totals passes;
} recorded_work;
typedef struct {
    pass_totals passes;
    unsigned draws, pipelines, fence, acquire, pacing, record_wait, textures;
    unsigned pipeline_wait, interpolation, visibility, submit_visibility, view_draw;
    int tick, objects, actors, bodies, particles;
} profile_row;
typedef struct {
    profile_recent_log log;
    unsigned count;
    profile_row rows[];
} profile_snapshot;

static recorded_work *rolling_pages[capacity / work_page];
static unsigned rolling_size, rolling_next, rolling_count;

static recorded_work *rolling_work(unsigned index)
{
    return &rolling_pages[index / work_page][index % work_page];
}

static void clear_recent_profile(void)
{
    rolling_next = rolling_count = 0;
    memset(&recent_profile, 0, sizeof(recent_profile));
}

static void release_rolling_work(void)
{
    for (unsigned i = 0; i < rolling_size / work_page; ++i) free(rolling_pages[i]);
    rolling_next = rolling_count = rolling_size = 0;
}

static recorded_work *work_at_age(unsigned age)
{
    return rolling_work((rolling_next + rolling_size - 1 - age) % rolling_size);
}

static void sum_passes(pass_totals *t, const port_profile_pass *passes, unsigned count)
{
    t->count += count;
    for (unsigned i = 0; i < count; ++i) {
        const char *kind = passes[i].kind ? passes[i].kind : "";
        const unsigned us = passes[i].us;
        if (!strcmp(kind, "render_pass") || !strcmp(kind, "render_target")) t->render += us;
        else if (!strcmp(kind, "depth_pass")) t->depth += us;
        else if (!strcmp(kind, "dispatch")) {
            t->dispatch += us;
            ++t->dispatches;
        } else if (!strcmp(kind, "copy_image") || !strcmp(kind, "blit_image") || !strcmp(kind, "copy_depth") ||
                   !strcmp(kind, "copy_buffer") || !strcmp(kind, "copy_buf_to_img") || !strcmp(kind, "copy_rects") ||
                   !strcmp(kind, "draw_depth_copy") || !strcmp(kind, "gather_depth")) t->copy += us;
        else t->other += us;
    }
}

static void retire_passes(unsigned serial, const port_profile_pass *passes, unsigned count, int truncated)
{
    // The backend recycles slots in order. A gap is a missing sample, never
    // a licence to charge a late query to the current frame.
    for (unsigned age = 0; age < rolling_count; ++age) {
        pass_totals *t = &work_at_age(age)->passes;
        if (serial < t->first) continue;
        if (serial > t->last || serial <= t->last_retired) return;
        t->last_retired = serial;
        ++t->retired;
        t->truncated |= truncated != 0 || count > PORT_PROFILE_PASSES;
        sum_passes(t, passes, count > PORT_PROFILE_PASSES ? PORT_PROFILE_PASSES : count);
        return;
    }
}

static void remember_work(const profile_work *work)
{
    if (rolling_count >= live.count) rolling_count = live.count - 1;
    // Grow at a page boundary without copying seconds of samples on the renderer.
    if (!(rolling_next % work_page) && rolling_size < capacity && rolling_size - rolling_count < work_page) {
        recorded_work *page = (recorded_work *)malloc(work_page * sizeof(*page));
        if (page) {
            unsigned at = rolling_next / work_page;
            for (unsigned i = rolling_size / work_page; i > at; --i) rolling_pages[i] = rolling_pages[i - 1];
            rolling_pages[at] = page;
            rolling_size += work_page;
        } else if (!rolling_size) return;
    }
    recorded_work *entry = rolling_work(rolling_next);
    entry->work = *work;
    // A readback can retire part of this present before collect_profile runs.
    entry->passes = (pass_totals){.first = submitting.first, .last = submitting.serial,
        .retired = submitting.retired, .last_retired = submitting.last_retired, .truncated = submitting.truncated};
    sum_passes(&entry->passes, submitting.passes, submitting.count);
    rolling_next = (rolling_next + 1) % rolling_size;
    if (rolling_count < rolling_size) ++rolling_count;
}

static void pp_lock_data(unsigned char *lock)
{
    while (__atomic_test_and_set(lock, __ATOMIC_ACQUIRE)) port_spin_wait_hint();
}
static void pp_unlock_data(unsigned char *lock) { __atomic_clear(lock, __ATOMIC_RELEASE); }
PORT_MS_ABI int port_profile_enabled(void) { return (int)__atomic_load_n(&profiling, __ATOMIC_ACQUIRE); }

static void clear_scene(void)
{
    if (!port_profile_enabled()) return;
    pp_lock_data(&work_busy);
    pending_work.scene = (scene_load){0};
    pp_unlock_data(&work_busy);
}

PORT_MS_ABI void port_profile_step(port_profile_probe *p, unsigned zone)
{
    if (!port_profile_enabled()) { p->zone = 0; return; }
    const unsigned epoch = __atomic_load_n(&generation, __ATOMIC_RELAXED);
    const prof_time wall = lan_host_microseconds();
    prof_time cycles = 0;
    const prof_time cpu = port_profile_thread_cpu(&cycles);
    const prof_time tid = port_profile_thread_id();
    if (p->zone && p->zone < pp_count && p->generation == epoch && wall >= p->wall && p->thread == tid) {
        pp_lock_data(&work_busy);
        if (epoch == __atomic_load_n(&generation, __ATOMIC_RELAXED)) {
            zone_sum *s = &pending_work.zones[p->zone];
            ++s->calls;
            s->thread = tid;
            s->wall += wall - p->wall;
            if (cpu != ~0ull && cpu >= p->cpu) s->cpu += cpu - p->cpu;
            else ++s->missing;
            if (p->cycles && cycles >= p->cycles) s->cycles += cycles - p->cycles;
        }
        pp_unlock_data(&work_busy);
    }
    *p = (port_profile_probe){wall, cpu, cycles, tid, zone, epoch};
}

PORT_MS_ABI void port_profile_world(int tick, int objects, int actors, int bodies)
{
    if (!port_profile_enabled()) return;
    const prof_time now = lan_host_microseconds();
    pp_lock_data(&work_busy);
    scene_load *scene = &pending_work.scene;
    scene->tick = tick;
    scene->objects = objects;
    scene->actors = actors;
    scene->bodies = bodies;
    scene->observed = now;
    pp_unlock_data(&work_busy);
}

PORT_MS_ABI void port_profile_particles(int count)
{
    if (!port_profile_enabled()) return;
    const prof_time now = lan_host_microseconds();
    pp_lock_data(&work_busy);
    pending_work.scene.particles = count;
    pending_work.scene.particles_observed = now;
    pp_unlock_data(&work_busy);
}

static void clear_probes(void)
{
    pp_lock_data(&work_busy);
    __atomic_add_fetch(&generation, 1u, __ATOMIC_RELAXED);
    memset(pending_work.zones, 0, sizeof(pending_work.zones));
    pending_work.scene = (scene_load){0};
    pp_unlock_data(&work_busy);
}

static void read_sensors(profile_host *h)
{
    memset(h, 0, sizeof(*h));
    h->cpu_mhz = h->gpu_mhz = h->cpu_c = h->gpu_c = h->thermal = h->cpu_limit = h->gpu_limit = h->gpu_busy = -1;
    port_profile_host_read(h);
    h->process_ms = port_gpu_process_cpu_ms();
}

// Match both TID and birth to avoid attributing a recycled thread ID to the
// old owner. Publish aliases only. A missing baseline is not zero activity.
static void publish_sensors(const profile_host *a, const profile_host *b, prof_time begin, prof_time end,
                            unsigned *aliases, unsigned *next_alias)
{
    if (end <= begin) return;
    profile_reading r = {.data = {.end = end, .duration = end - begin, .game_tenths = -1,
        .cpu_busy = -1, .gpu_busy = b->gpu_busy,
        .cpu_mhz = b->cpu_mhz, .gpu_mhz = b->gpu_mhz, .cpu_c = b->cpu_c, .gpu_c = b->gpu_c,
        .thermal = b->thermal, .cpu_limit = b->cpu_limit, .gpu_limit = b->gpu_limit},
        .truncated = a->truncated || b->truncated};
    const unsigned cores = port_gpu_cpu_count();
    if (cores && a->process_ms >= 0 && b->process_ms >= a->process_ms)
        r.data.game_tenths = (int)((b->process_ms - a->process_ms) * 1e6 / (end - begin) / cores + 0.5);
    if (a->system_total && b->system_total > a->system_total && b->system_busy >= a->system_busy) {
        const prof_time total = b->system_total - a->system_total, used = b->system_busy - a->system_busy;
        if (used <= total) r.data.cpu_busy = (int)(100.0 * used / total + 0.5);
    }
    unsigned new_aliases[profile_thread_limit] = {0};
    for (unsigned i = 0; i < b->count; ++i) {
        const profile_thread *t = &b->threads[i];
        for (unsigned j = 0; j < a->count; ++j) {
            const profile_thread *old = &a->threads[j];
            if (t->id != old->id || t->birth != old->birth || t->cpu_us < old->cpu_us) continue;
            if (!aliases[j]) aliases[j] = ++*next_alias;
            new_aliases[i] = aliases[j];
            r.threads[r.count++] = (thread_delta){t->id, t->birth, aliases[j], (unsigned)(t->cpu_us - old->cpu_us)};
            break;
        }
    }
    memcpy(aliases, new_aliases, sizeof(new_aliases));
    pp_lock_data(&sensor_busy);
    latest = r;
    pp_unlock_data(&sensor_busy);
}

void port_profile_sample(void)
{
    static profile_host a;
    static unsigned aliases[profile_thread_limit], next_alias, epoch;
    static prof_time begin;
    unsigned current = __atomic_load_n(&generation, __ATOMIC_RELAXED);
    if (!port_profile_enabled()) {
        if (begin) {
            port_profile_host_close();
            begin = 0;
        }
        return;
    }
    if (begin && current == epoch && lan_host_microseconds() - begin < 1000000) return;
    profile_host b;
    read_sensors(&b);
    const prof_time end = lan_host_microseconds();
    if (begin && current == epoch && current == __atomic_load_n(&generation, __ATOMIC_RELAXED))
        publish_sensors(&a, &b, begin, end, aliases, &next_alias);
    else memset(aliases, 0, sizeof(aliases));
    a = b;
    begin = end;
    epoch = current;
}

static void profile_worker(void *unused)
{
    (void)unused;
    port_gpu_thread_set_low_priority();
    while (!__atomic_load_n(&sensor_stop, __ATOMIC_ACQUIRE)) {
        port_profile_sample();
        if (!port_profile_enabled()) {
            port_profile_sample(); // close any drivers opened before a concurrent opt-out
            port_gpu_monitor_lock(sensor_monitor);
            while (!port_profile_enabled() && !__atomic_load_n(&sensor_stop, __ATOMIC_ACQUIRE))
                port_gpu_monitor_wait(sensor_monitor);
            port_gpu_monitor_unlock(sensor_monitor);
        }
        port_profile_host_pause();
    }
    port_profile_sample();
}

static void wake_sampler(void)
{
    if (!sensor_monitor) return;
    port_gpu_monitor_lock(sensor_monitor);
    port_gpu_monitor_broadcast(sensor_monitor);
    port_gpu_monitor_unlock(sensor_monitor);
}

static void switch_profiler(int on)
{
    // If a reader is copying the recent ring, clear it on the next activation.
    if (on < 0) {
        __atomic_store_n(&profiling, 0u, __ATOMIC_RELEASE);
        return;
    }
    if (port_profile_enabled() == on) return;
    __atomic_store_n(&profiling, 0u, __ATOMIC_RELEASE);
    clear_probes();
    pp_lock_data(&sensor_busy);
    latest.data.end = 0;
    submitting.count = submitting.retired = submitting.last_retired = submitting.truncated = 0;
    pp_unlock_data(&sensor_busy);
    clear_recent_profile();
    if (!on) release_rolling_work();
    if (on) {
        __atomic_store_n(&profiling, 1u, __ATOMIC_RELEASE);
        if (!sensor_monitor) sensor_monitor = port_gpu_monitor_create();
        if (!sensor_worker && sensor_monitor) sensor_worker = port_gpu_thread_start(profile_worker, NULL);
        else wake_sampler();
    }
}

void port_profile_shutdown(void)
{
    while (!enter()) port_spin_wait_hint();
    __atomic_store_n(&profiling, 0u, __ATOMIC_RELEASE);
    release_rolling_work();
    leave();
    __atomic_store_n(&sensor_stop, 1u, __ATOMIC_RELEASE);
    wake_sampler();
    if (sensor_worker) port_gpu_thread_join(sensor_worker);
    if (sensor_monitor) port_gpu_monitor_destroy(sensor_monitor);
    sensor_monitor = NULL;
    sensor_worker = NULL;
    __atomic_store_n(&sensor_stop, 0u, __ATOMIC_RELEASE);
}

static void merge_work(profile_work *a, const profile_work *b)
{
    for (unsigned i = 1; i < pp_count; ++i) {
        zone_sum *to = &a->zones[i];
        const zone_sum *from = &b->zones[i];
        to->wall += from->wall;
        to->cpu += from->cpu;
        to->cycles += from->cycles;
        to->calls += from->calls;
        to->missing += from->missing;
        if (from->thread) to->thread = from->thread;
    }
    a->draws += b->draws;
    a->vertices += b->vertices;
    a->indices += b->indices;
    a->pipeline_events += b->pipeline_events;
}

static void add_reading(profile_match_log *log, profile_period *period, const profile_reading *r)
{
    if (!r->data.end || r->data.end <= log->last_sensor) return;
    log->last_sensor = r->data.end;
    log->overflow |= r->truncated;
    log->sensor_samples++;
    period->system = r->data;
    period->top_alias = period->top_us = 0;
    for (unsigned i = 0; i < r->count; ++i) {
        const thread_delta *t = &r->threads[i];
        unsigned j = 0;
        while (j < log->nthreads && log->threads[j].alias != t->alias) ++j;
        if (j == profile_thread_limit) { log->overflow = 1; continue; }
        if (j == log->nthreads) log->threads[log->nthreads++].alias = t->alias;
        profile_total *total = &log->threads[j];
        total->duration += r->data.duration;
        total->cpu += t->us;
        unsigned pct = (unsigned)(100.0 * t->us / r->data.duration + 0.5);
        if (pct > total->peak) total->peak = pct;
        for (unsigned z = 1; z < pp_count; ++z)
            if (period->work.zones[z].thread == t->id) total->roles |= 1u << z;
        if (t->us > period->top_us) {
            period->top_us = t->us;
            period->top_alias = t->alias;
        }
    }
}

static void add_period(profile_period *a, const profile_period *b)
{
    a->duration += b->duration;
    a->end = b->end;
    a->frames += b->frames;
    merge_work(&a->work, &b->work);
    if (b->max_frame > a->max_frame) {
        a->max_frame = b->max_frame;
        a->work.scene = b->work.scene;
    }
    if (b->system.end) {
        a->system = b->system;
        a->top_alias = b->top_alias;
        a->top_us = b->top_us;
    }
}

static void store_hitch(profile_hitch *list, unsigned capacity, const sample *s, const profile_work *work)
{
    profile_hitch *slot = list;
    for (unsigned i = 0; i < capacity; ++i) {
        if (list[i].interval && list[i].end / 1000000 == s->end / 1000000) { slot = &list[i]; break; }
        if (list[i].interval < slot->interval) slot = &list[i];
    }
    if (slot->interval >= s->interval) return;
    slot->interval = s->interval;
    slot->first = submitting.first;
    slot->serial = submitting.serial;
    slot->end = s->end;
    slot->count = submitting.count;
    slot->truncated = submitting.truncated;
    slot->retired = submitting.retired;
    slot->last_retired = submitting.last_retired;
    if (slot->count) {
        memcpy(slot->passes, submitting.passes, slot->count * sizeof(*slot->passes));
        memcpy(slot->submission, submitting.submission, slot->count * sizeof(*slot->submission));
    }
    slot->work = *work;
}

static void reset_deep(prof_time now)
{
    memset(&deep, 0, __builtin_offsetof(profile_match_log, worst));
    deep.step = 1000000;
    deep.last_sensor = now;
    for (unsigned i = 0; i < pp_hitches; ++i) deep.worst[i].interval = 0;
    if (port_profile_enabled()) clear_probes();
}

static void add_profile_frame(profile_period *p, const sample *s, const profile_work *work)
{
    p->duration += s->interval;
    p->end = s->end;
    ++p->frames;
    if (s->interval > p->max_frame) {
        p->max_frame = s->interval;
        p->work.scene = work->scene;
    }
    merge_work(&p->work, work);
}

static void collect_profile(const sample *s, int playing, prof_time match_start, unsigned first, const port_perf_frame *f)
{
    if (!port_profile_enabled()) return;
    submitting.first = first;
    submitting.serial = f->serial;
    profile_work work;
    pp_lock_data(&work_busy);
    memcpy(work.zones, pending_work.zones, sizeof(work.zones));
    work.scene = pending_work.scene;
    if (work.scene.observed > s->end) work.scene.observed = 0;
    if (!work.scene.particles_observed || work.scene.particles_observed > s->end) work.scene.particles = -1;
    memset(pending_work.zones, 0, sizeof(pending_work.zones));
    pp_unlock_data(&work_busy);
    work.draws = f->draws;
    work.indices = f->indices;
    work.vertices = f->vertices;
    work.pipeline_events = f->pipeline_events;
    remember_work(&work);
    prof_time second = s->end / 1000000;
    profile_second *recent = &recent_profile.seconds[second % pp_recent];
    if (recent->period.end / 1000000 != second) {
        memset(&recent->period, 0, sizeof(recent->period));
        recent->reading.data.end = 0;
        recent->worst.interval = 0;
    }
    add_profile_frame(&recent->period, s, &work);
    store_hitch(&recent->worst, 1, s, &work);
    profile_period *p = NULL;
    if (playing) {
        if (!deep.count || deep.periods[deep.count-1].duration >= deep.step) {
            if (deep.count == pp_windows) {
                for (unsigned i = 0; i < pp_windows / 2; ++i) {
                    deep.periods[i] = deep.periods[2*i];
                    add_period(&deep.periods[i], &deep.periods[2*i+1]);
                }
                deep.count /= 2;
                deep.step *= 2;
            }
            memset(&deep.periods[deep.count++], 0, sizeof(profile_period));
        }
        p = &deep.periods[deep.count-1];
        ++deep.frames;
        add_profile_frame(p, s, &work);
        store_hitch(deep.worst, pp_hitches, s, &work);
    }
    submitting.count = submitting.retired = submitting.last_retired = submitting.truncated = 0;
    if (!__atomic_test_and_set(&sensor_busy, __ATOMIC_ACQUIRE)) {
        if (latest.data.end && latest.data.end <= s->end && latest.data.end > recent->reading.data.end &&
            s->end - latest.data.end < 2000000) {
            recent->reading = latest;
            pp_unlock_data(&sensor_busy);
            if (p && recent->reading.data.end - recent->reading.data.duration >= match_start)
                add_reading(&deep, p, &recent->reading);
        } else pp_unlock_data(&sensor_busy);
    }
}

static void attach_passes(profile_hitch *h, unsigned serial, const port_profile_pass *passes, unsigned n, int truncated)
{
    if (h != &submitting && (!h->interval || serial < h->first || serial > h->serial)) return;
    if (serial <= h->last_retired) return;
    h->last_retired = serial;
    ++h->retired;
    h->truncated |= truncated || n > PORT_PROFILE_PASSES - h->count;
    if (n > PORT_PROFILE_PASSES - h->count) n = PORT_PROFILE_PASSES - h->count;
    memcpy(h->passes + h->count, passes, n * sizeof(*passes));
    for (unsigned i = 0; i < n; ++i) h->submission[h->count++] = serial;
}

// A short hint for clipboard users. Never call a large elapsed span CPU cost.
static void profile_summary(char *report, size_t *len, const profile_match_log *log)
{
    if (!log->frames) return;
    profile_work total = {0};
    for (unsigned i = 0; i < log->count; ++i) merge_work(&total, &log->periods[i].work);
    unsigned cpu = 0, wait = 0;
    for (unsigned i = 1; i < pp_count; ++i) {
        if ((i >= pp_wait_render && i <= pp_lock) || i == pp_pipeline_wait) {
            if (total.zones[i].wall > total.zones[wait].wall) wait = i;
        } else if (total.zones[i].cpu > total.zones[cpu].cpu) cpu = i;
    }
    char text[230], busy[54] = "n/a", waiting[54] = "n/a";
    if (cpu) snprintf(busy, sizeof(busy), "%s %.1f ms", zone_name[cpu], total.zones[cpu].cpu / 1000.0);
    if (wait) snprintf(waiting, sizeof(waiting), "%s %.1f ms", zone_name[wait], total.zones[wait].wall / 1000.0);
    int n = snprintf(text, sizeof(text), "\nProfiled %u frames | Largest measured CPU total %s | Largest wait total %s | %u thread samples",
                     log->frames, busy, waiting, log->sensor_samples);
    if (n > 0 && (size_t)n < sizeof(text) && *len + (size_t)n < PORT_CLIPBOARD_MAX - 1) {
        memcpy(report + *len, text, (size_t)n + 1);
        *len += (size_t)n;
    }
}

// Serialize into the existing manual report. All sections use relative times
// and anonymous thread aliases. There is no connection to automatic uploads.
static int append_profile(char *report, size_t bytes, size_t *length, const profile_match_log *log, prof_time start)
{
    if (!log->frames) return 1;
    size_t len = *length;
#define PP_WRITE(...) do { \
    if (len + 1 >= bytes) return 0; \
    int n_ = snprintf(report + len, bytes - len, __VA_ARGS__); \
    if (n_ < 0 || (size_t)n_ >= bytes - len - 1) return 0; \
    len += (size_t)n_; \
} while (0)
    PP_WRITE("\nProfiled frames %u, system samples %u, thread capacity exceeded %d\n"
        "CPU and elapsed times are distinct. Calls are charged when they finish. Nested waits and bot decisions overlap their caller.\n"
        "Visibility, visibility submission and view drawing are inside render. Interpolation runs before render.\n"
        "Game audio covers main-loop work. Commands cover renderer work. Windows thread times are coarse. Cycles are optional.\n"
        "Missing CPU reads are counted. A blank is unavailable. Unmeasured work includes other threads and driver work.\n"
        "stage,calls,wall_ms,cpu_ms,cycles,missing_cpu_reads\n", log->frames, log->sensor_samples, log->overflow);
    profile_work total = {0};
    for (unsigned i = 0; i < log->count; ++i) merge_work(&total, &log->periods[i].work);
    for (unsigned i = 1; i < pp_count; ++i) {
        const zone_sum *z = &total.zones[i];
        PP_WRITE("%s,%u,%.3f,", zone_name[i], z->calls, z->wall / 1000.0);
        if (z->calls > z->missing) PP_WRITE("%.3f", z->cpu / 1000.0);
        PP_WRITE(",");
        if (z->cycles) PP_WRITE("%.0f", (double)z->cycles);
        PP_WRITE(",%u\n", z->missing);
    }
    PP_WRITE("\nGame threads sampled about once per second. 100 percent is one logical CPU. Short-lived threads can be missed.\n"
        "thread,coverage_s,cpu_ms,mean_pct_one_core,peak_pct_one_core,observed_roles\n");
    for (unsigned i = 0; i < log->nthreads; ++i) {
        const profile_total *t = &log->threads[i];
        PP_WRITE("T%u,%.3f,%.3f,%.2f,%u,", t->alias, t->duration / 1e6, t->cpu / 1000.0,
                 100.0 * t->cpu / t->duration, t->peak);
        for (unsigned z = 1; z < pp_count; ++z) if (t->roles & (1u << z)) PP_WRITE("%s ", zone_name[z]);
        PP_WRITE("\n");
    }
    PP_WRITE("\nTimeline in milliseconds. Latest sensor sample per window. -1 means unavailable. System GPU is a device or busiest-engine reading and can differ from the game adapter.\n"
        "Windows CPU MHz is a processor average and CPU limit is an OS frequency cap. Linux uses CPU0 and package throttle counter changes.\n"
        "Thermal state on macOS is 0 nominal through 3 critical. GPU limit is a thermal slowdown or critical alarm where supported.\n"
        "Scene counts at the slowest frame use the latest simulation tick and render-thread particle system counts. Draw requests, elements and pipeline events are window totals.\n"
        "end_ms,frames,peak_ms,draws,vertices,indices,pipeline_events,tick,objects,actors,active_bodies,particles,sensor_end_ms,sensor_window_ms,game_cpu_pct,system_cpu_pct,system_gpu_pct,cpu_mhz,gpu_mhz,cpu_c,gpu_c,thermal_state,cpu_limit,gpu_limit,hottest_thread,one_core_pct");
    for (unsigned z = 1; z < pp_count; ++z) PP_WRITE(",%s_cpu_ms,%s_wall_ms", zone_name[z], zone_name[z]);
    PP_WRITE("\n");
    for (unsigned i = 0; i < log->count; ++i) {
        const profile_period *p = &log->periods[i];
        scene_load c = p->work.scene;
        if (!c.observed) c.tick = c.objects = c.actors = c.bodies = -1;
        PP_WRITE("%.1f,%u,%.3f,%u,%.0f,%.0f,%u,%d,%d,%d,%d,%d,", (p->end - start) / 1000.0, p->frames, p->max_frame / 1000.0,
                 p->work.draws, (double)p->work.vertices, (double)p->work.indices, p->work.pipeline_events,
                 c.tick, c.objects, c.actors, c.bodies, c.particles);
        const profile_gauges *r = &p->system;
        if (r->end && r->end >= start) {
            PP_WRITE("%.1f,%.1f,%.1f,%d,%d,%d,%d,%d,%d,%d,%d,%d,", (r->end - start) / 1000.0,
                     r->duration / 1000.0, r->game_tenths < 0 ? -1.0 : r->game_tenths / 10.0,
                     r->cpu_busy, r->gpu_busy, r->cpu_mhz, r->gpu_mhz, r->cpu_c, r->gpu_c, r->thermal, r->cpu_limit, r->gpu_limit);
            if (p->top_alias) PP_WRITE("T%u,%.2f", p->top_alias, 100.0 * p->top_us / r->duration);
            else PP_WRITE(",");
        } else PP_WRITE(",,,,,,,,,,,,,");
        for (unsigned z = 1; z < pp_count; ++z) {
            const zone_sum *work = &p->work.zones[z];
            if (!work->calls) PP_WRITE(",,");
            else if (work->missing == work->calls) PP_WRITE(",,%.3f", work->wall / 1000.0);
            else PP_WRITE(",%.3f,%.3f", work->cpu / 1000.0, work->wall / 1000.0);
        }
        PP_WRITE("\n");
    }
    PP_WRITE("\nSlowest frames from up to five distinct seconds. Passes can overlap. Pending or unsupported submissions may be missing.\n");
    for (unsigned i = 0; i < pp_hitches; ++i) {
        const profile_hitch *h = &log->worst[i];
        if (!h->interval || h->end < start) continue;
        const scene_load *c = &h->work.scene;
        PP_WRITE("Frame %.3f ms ending %.3f ms, draws %u, ", h->interval / 1000.0, (h->end-start) / 1000.0, h->work.draws);
        if (c->observed && c->observed <= h->end)
            PP_WRITE("tick %d (%.2f ms old), objects %d, actors %d, active bodies %d, particles %d\n",
                c->tick, (h->end - c->observed) / 1000.0, c->objects, c->actors, c->bodies, c->particles);
        else PP_WRITE("simulation n/a, particles %d\n", c->particles);
        PP_WRITE("Vertices %.0f, indices %.0f, pipeline events %u\n", (double)h->work.vertices,
                 (double)h->work.indices, h->work.pipeline_events);
        PP_WRITE("stage,wall_us,cpu_us,cycles\n");
        for (unsigned j = 1; j < pp_count; ++j) {
            const zone_sum *z = &h->work.zones[j];
            if (!z->calls) continue;
            PP_WRITE("%s,%.0f,", zone_name[j], (double)z->wall);
            if (z->calls > z->missing) PP_WRITE("%.0f", (double)z->cpu);
            PP_WRITE(",");
            if (z->cycles) PP_WRITE("%.0f", (double)z->cycles);
            PP_WRITE("\n");
        }
        const unsigned expected = h->serial - h->first + 1;
        PP_WRITE("GPU passes %u%s, submissions %u/%u\n", h->count, h->truncated ? " (truncated)" :
                 !h->count ? " (unavailable)" : h->retired != expected ? " (partial)" : "", h->retired, expected);
        if (h->count) PP_WRITE("index,kind,width,height,format,draws,gpu_us,submission\n");
        for (unsigned j = 0; j < h->count; ++j) {
            const port_profile_pass *v = &h->passes[j];
            PP_WRITE("%u,%.48s,%u,%u,%u,%u,%u,%u\n", j, v->kind ? v->kind : "unknown", v->width, v->height, v->format, v->draws, v->us,
                     h->submission[j] - h->first + 1);
        }
    }
#undef PP_WRITE
    *length = len;
    return 1;
}

// Called under the same short lock as the frame copy. Later seconds are
// already complete. Never prorate a spike across the surviving frames.
static int snapshot_recent(profile_snapshot *snapshot, history *h)
{
    profile_recent_log *out = &snapshot->log;
    memcpy(out, &recent_profile, sizeof(*out));
    snapshot->count = rolling_count < h->count ? rolling_count : h->count;
    for (unsigned age = 0; age < snapshot->count; ++age) {
        const recorded_work *entry = work_at_age(age);
        const profile_work *w = &entry->work;
        const scene_load *scene = &w->scene;
        snapshot->rows[age] = (profile_row){entry->passes, w->draws, w->pipeline_events,
            (unsigned)w->zones[pp_wait_gpu].wall, (unsigned)w->zones[pp_acquire].wall,
            (unsigned)w->zones[pp_pacing].wall, (unsigned)w->zones[pp_wait_record].wall, (unsigned)w->zones[pp_textures].wall,
            (unsigned)w->zones[pp_pipeline_wait].wall, (unsigned)w->zones[pp_interpolation].wall,
            (unsigned)w->zones[pp_visibility].wall, (unsigned)w->zones[pp_submit_visibility].wall, (unsigned)w->zones[pp_view_draw].wall,
            scene->observed ? scene->tick : -1, scene->observed ? scene->objects : -1,
            scene->observed ? scene->actors : -1, scene->observed ? scene->bodies : -1, scene->particles};
    }
    if (!h->count) return 1;
    const prof_time first = recent(h, h->count - 1)->end / 1000000;
    profile_period *p = &out->seconds[first % pp_recent].period;
    if (!p->frames || p->end / 1000000 != first) return 1;
    unsigned kept = 0;
    while (kept < h->count && recent(h, h->count - 1 - kept)->end / 1000000 == first) ++kept;
    if (p->frames <= kept) return 1;
    if (rolling_count < h->count) return 0;
    memset(p, 0, sizeof(*p));
    for (unsigned i = 0; i < kept; ++i) {
        unsigned age = h->count - 1 - i;
        add_profile_frame(p, recent(h, age), &work_at_age(age)->work);
    }
    return 1;
}

static int append_rows(char *report, size_t bytes, size_t *len, history *h, const profile_snapshot *profile)
{
    int n = snprintf(report + *len, bytes - *len,
        "\nProfiled presents in microseconds. Join to frame times by age_us. Waits can overlap other CPU spans.\n"
        "GPU columns sum sampled passes by kind. Passes can overlap or exclude uploads. Use gpu_us for total frame time.\n"
        "Direct3D 11 per-pass queries require explicitly enabling Performance Profiling. Automatic profiling keeps frame times.\n"
        "Missing or pending submissions and truncated samples leave partial sums. A zero then does not prove zero cost.\n"
        "age_us,first_serial,last_serial,draws,pipeline_events,gpu_fence_us,acquire_us,pacing_us,command_wait_us,textures_us,"
        "sampled_submissions,submissions,truncated,passes,dispatches,gpu_render_us,gpu_depth_us,gpu_dispatch_us,gpu_copy_us,gpu_other_us,"
        "pipeline_wait_us,interpolation_us,visibility_us,submit_visibility_us,view_draw_us,tick,objects,actors,active_bodies,particles,cap_fps\n");
    if (n < 0 || (size_t)n >= bytes - *len) return 0;
    *len += (size_t)n;
    for (unsigned i = profile->count; i; --i) {
        const profile_row *r = &profile->rows[i - 1];
        const pass_totals *t = &r->passes;
        n = snprintf(report + *len, bytes - *len,
            "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d,%u\n",
            (unsigned)(recent(h, 0)->end - recent(h, i - 1)->end), t->first, t->last, r->draws, r->pipelines,
            r->fence, r->acquire, r->pacing, r->record_wait, r->textures, t->retired, t->last - t->first + 1,
            t->truncated, t->count, t->dispatches, t->render, t->depth, t->dispatch, t->copy, t->other,
            r->pipeline_wait, r->interpolation, r->visibility, r->submit_visibility, r->view_draw,
            r->tick, r->objects, r->actors, r->bodies, r->particles, recent(h, i - 1)->cap);
        if (n < 0 || (size_t)n >= bytes - *len) return 0;
        *len += (size_t)n;
    }
    return 1;
}

static int append_recent(char *report, size_t bytes, size_t *len, const profile_recent_log *recent_log,
                         prof_time begin, prof_time end)
{
    profile_match_log *log = (profile_match_log *)malloc(sizeof(*log));
    if (!log) return 0;
    memset(log, 0, __builtin_offsetof(profile_match_log, periods));
    for (prof_time t = begin / 1000000; t <= end / 1000000; ++t) {
        const profile_second *sec = &recent_log->seconds[t % pp_recent];
        if (!sec->period.frames || sec->period.end / 1000000 != t) continue;
        profile_period *p = &log->periods[log->count++];
        *p = sec->period;
        log->frames += p->frames;
        if (sec->reading.data.end >= begin) add_reading(log, p, &sec->reading);
        profile_hitch *min = log->worst;
        for (unsigned i = 1; i < pp_hitches; ++i)
            if (log->worst[i].interval < min->interval) min = &log->worst[i];
        if (sec->worst.end >= begin && sec->worst.interval > min->interval) *min = sec->worst;
    }
    int ok = append_profile(report, bytes, len, log, begin);
    free(log);
    return ok;
}
