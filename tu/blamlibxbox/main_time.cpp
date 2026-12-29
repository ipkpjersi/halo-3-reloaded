// blamlibxbox/main_time.obj: from the records 0x88640 0x88800 0x1421b8 0x1423e8 0x1924c0 0x192768 0x1a81a8 0x1a81b8 0x1a8240 0x1a8248 0x1a8298 0x1a8340 0x1a8358 0x2432f0
// @flags /TP /O2
#include "game/game_save_globals.h"
#include "memory/tls_globals.h"
#include "cseries/crt_xdk.h"
#include "game/game_time_types.h"
#include "game/game_globals_storage.h"
// @address 0x253ea0 ?__tls_set_g_game_save_globals_allocator@@YAXPAX@Z
#include <ppcintrinsics.h>
#include <string.h>
#include "cache/restricted_memory_regions.h"
#include "main/main.h"
// match: 0x1a2330: bind the PIX stub this image links in place of the XDK pix.obj implementation.
// @address 0x1a2330 pix_add_named_counter
#include "main/main_time.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_video_mode_types.h"
#include "rasterizer/rasterizer_globals.h"
#include "multithreading/synchronization.h"

#include "main/main_time_globals.h"
#include "cache/restricted_memory_layout.h"
#include "multithreading/synchronization_types.h"
#include "game/game_state_accessors.h"
#include "cache/restricted_memory_registration.h"
// match: 0x5b5b80: SDK header adoption is blocked by this unit's current types/API arguments: 'DWORD' : redefinition; different basic types.
#include "multithreading/interlocked_slist_push.h"

// @address 0x1201f38 ?g_main_time_globals@@3PAUs_main_time_globals@@A
__declspec(thread) s_main_time_globals *g_main_time_globals;

extern "C" {
// @address 0x8c3f50 g_previous_swap_index
unsigned long g_previous_swap_index;
// @address 0xfa0 k_main_time_input_lag_name
char k_main_time_input_lag_name[] = "halo_input_lag";
// @address 0xfb0 k_main_time_camera_lag_name
char k_main_time_camera_lag_name[] = "halo_camera_lag";
}
struct s_rasterizer_globals;
class c_interlocked_long;
struct s_rasterizer_timing_globals;
struct s_synchronization_globals;
// @address 0x1e6a08 ?restricted_region_free_member@@YAXJJ@Z


#include "multithreading/thread_tls.h"
#include "cache/restricted_memory_regions_inline.h"
#include "main/main_time_allocator.h"
namespace {
static __forceinline __int64 rasterizer_get_vblank_index()
{
    __int64 result = rasterizer_globals.vblank_index.value;
    __lwsync();
    return result;
}
static __forceinline __int64 main_time_get_absolute_milliseconds()
{
    __int64 result = GetTickCount();
    result |= g_main_time_globals->last_milliseconds & 0xffffffff00000000ui64;
    if (result < g_main_time_globals->last_milliseconds)
        result += 1i64 << 32;
    return result;
}
static __forceinline long restricted_region_add_main_time_member(const char *name, const char *type, unsigned int size, long alignment_bits)
{
    long member_index = restricted_memory_register_member(&g_restricted_regions[k_game_state_shared_region], name, type, size, alignment_bits,
        (field_proc_t)__tls_set_g_main_time_globals, 0, main_time_globals_post_copy_update);
    void *address = restricted_region_get_member_address(k_game_state_shared_region, member_index);
    g_main_time_globals = (s_main_time_globals *)address;
    return member_index;
}
}

// @address 0x152228 main_time_mark_publishing_start_time
extern "C" void main_time_mark_publishing_start_time(void)
{
    __int64 milliseconds = GetTickCount();
    milliseconds |= g_main_time_globals->last_milliseconds & 0xffffffff00000000ui64;
    if (milliseconds < g_main_time_globals->last_milliseconds)
        milliseconds += 1i64 << 32;
    g_main_time_globals->last_publish_start_timestamp = milliseconds;
}

// @address 0x1b8158 ?__tls_set_g_main_time_globals@@YAXPAUs_main_time_globals@@@Z
void __tls_set_g_main_time_globals(s_main_time_globals *globals)
{
    g_main_time_globals = globals;
}

bool main_time_is_throttled()
{
    bool result = true;
    if (!game_in_progress_inline())
        result = false;
    else if (g_main_time_globals->temporary_throttle_control)
        result = g_main_time_globals->temporary_throttle;
    return result;
}

void main_time_globals_post_copy_update(void *new_address)
{
    s_main_time_globals *globals = (s_main_time_globals *)new_address;
    globals->last_publish_end_timestamp = GetTickCount();
}

void main_time_reset()
{
    __int64 vblank_index = rasterizer_get_vblank_index();
    g_main_time_globals->last_vblank_index = vblank_index;
    g_main_time_globals->last_initial_vblank_index = vblank_index;
    g_main_time_globals->target_display_vblank_index = vblank_index;
    g_main_time_globals->last_input_timestamp = main_time_get_absolute_milliseconds();
}


// @address 0x1a24c0 rasterizer_lag_timing_mark_render_present
extern "C" void rasterizer_lag_timing_mark_render_present(__int64 target_display_vblank)
{
    s_rasterizer_timing_globals *globals = &g_rasterizer_timing_globals;
    globals->next_time_set.target_vblank_index = target_display_vblank;
    globals->next_time_set.throttle_vblank_overrun = (long)rasterizer_get_vblank_index() - (long)target_display_vblank;
    globals->next_time_set.present_start_time = GetTickCount();
    void *entry = InterlockedPopEntrySList(&globals->present_free_records);
    __lwsync();
    if (entry) {
        __int64 * dst = (__int64 *)entry;
        // match: 0x1a24c0: pointer __restrict qualifier prevents alias reload
        __int64 * __restrict src = (__int64 *)&globals->next_time_set;
        for (long count = 12; count-- > 0; )
            *dst++ = *src++;
        __lwsync();
        InterlockedPushEntrySList(&globals->present_pending_overflow_records, entry);
    }
    long input_collection_milliseconds = (long)globals->last_presented_record.input_collection_time;
    long presented_milliseconds = (long)globals->last_presented_record.present_end_time;
    long input_adjustment_time = (long)globals->last_presented_record.input_adjustment_time;
    long input_lag = presented_milliseconds - input_collection_milliseconds;
    long camera_lag = presented_milliseconds - input_adjustment_time;
    float lag = (float)input_lag;
    pix_add_named_counter(lag, k_main_time_input_lag_name);
    lag = (float)camera_lag;
    pix_add_named_counter(lag, k_main_time_camera_lag_name);
}

// @address 0x1b81f0 ?main_time_restore@@YAXJ@Z
void main_time_restore(long game_state_flags)
{
    main_time_reset();
}

// @address 0x1b81f8 ?main_time_get_vblank_rate@@YAHXZ
int main_time_get_vblank_rate()
{
    int rate = (int)(rasterizer_get_is_widescreen()->RefreshRate + 0.5f);
    if (rate <= 0)
        rate = 60;
    return rate;
}

void __tls_set_g_main_time_globals_allocator(void *object);
template<>
void *t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), &main_time_globals_post_copy_update,
    &__tls_set_g_main_time_globals_allocator>::reserve_memory(
    const char *name, const char *type, unsigned int size, long alignment_bits)
{
    // match: 0x1b8248: caller constant specialization for alignment_bits
    __assume(alignment_bits == 0);
    m_member_index = restricted_region_add_main_time_member(name, type, size, alignment_bits);
    m_thread_id = get_current_thread_index();
    return restricted_region_get_member_address(k_game_state_shared_region, m_member_index);
}

// @address 0x1b82f0 ?allocate@?$t_restricted_allocation_manager@$02$0A@$1?main_time_globals_post_copy_update@@YAXPAX@Z$1?__tls_set_g_main_time_globals_allocator@@YAX0@Z@@UAAPAXIPBD@Z
template<>
void *t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), &main_time_globals_post_copy_update,
    &__tls_set_g_main_time_globals_allocator>::allocate(
    unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}

// @address 0x1b8308 ?deallocate@?$t_restricted_allocation_manager@$02$0A@$1?main_time_globals_post_copy_update@@YAXPAX@Z$1?__tls_set_g_main_time_globals_allocator@@YAX0@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), &main_time_globals_post_copy_update,
    &__tls_set_g_main_time_globals_allocator>::deallocate(void *address)
{
    int value = m_member_index;
    g_main_time_globals = 0;
    restricted_region_free_member(k_game_state_shared_region, value);
}

void __tls_set_g_game_save_globals_allocator(void *new_address)
{
    g_game_save_globals = (s_game_save_globals *)new_address;
}

static __forceinline unsigned long main_time_swap_index_get()
{
    unsigned long result = rasterizer_globals.most_recent_swap_index.value;
    __lwsync();
    return result;
}
static __forceinline void main_time_wait_for_vblank()
{
    s_synchronization_globals *globals = &g_synch_globals;
    if (globals->sync_event[k_event_main_time_throttle_vblank].handle)
        WaitForSingleObjectEx(globals->sync_event[k_event_main_time_throttle_vblank].handle, 0xffffffff, 0);
}

// @address 0x1a2218 ?main_time_throttle@@YAX_J@Z
void main_time_throttle(__int64 target_display_vblank_index)
{
    __int64 limit = target_display_vblank_index ? target_display_vblank_index - 2 : 0;
#if !defined(_XBOX) || defined(__clang__)
    if (port_d3d_uses_wall_clock()) {
        g_previous_swap_index = main_time_swap_index_get();
        rasterizer_lag_timing_mark_render_present(target_display_vblank_index);
        return;
    }
#endif
    if (main_time_is_throttled()) {
        volatile __int64 current = rasterizer_get_vblank_index();
        // At one blank per frame, equal swap and blank counts are normal.
        // The snapshot's target below already specifies the required wait.
#if !defined(_XBOX) || defined(__clang__)
        if (!port_d3d_frames_between_ticks())
#endif
        {
            while (g_previous_swap_index > 0 && current == g_previous_swap_index) {
                main_time_wait_for_vblank();
                current = rasterizer_get_vblank_index();
            }
        }
        g_previous_swap_index = main_time_swap_index_get();
        if (limit > 0 && limit - current <= 8) {
            while (current < limit) {
                main_time_wait_for_vblank();
                current = rasterizer_get_vblank_index();
            }
        }
    }
    rasterizer_lag_timing_mark_render_present(target_display_vblank_index);
}

#if !defined(_XBOX) || defined(__clang__)
// Main thread only. A resource or zone update between polling input and
// main_time_update can reset the game clock to the blank we just waited for.
static __int64 g_waited_vblank;

// Above 30 frames a second, waits here for the blank main_time_update would otherwise wait for once input has been
// read, so a frame uses input read after the wait and not up to a whole frame before it. True if it waited.
bool main_time_wait_for_frame()
{
    g_waited_vblank = 0;
    bool waited = false;
    while (port_d3d_frames_between_ticks() && main_time_is_throttled() &&
        rasterizer_get_vblank_index() == g_main_time_globals->last_vblank_index) {
        publish_waiting_gamestate();
        void *event = g_synch_globals.sync_event[k_event_main_time_update_vblank].handle;
        if (event)
            WaitForSingleObjectEx(event, 0xffffffff, 0);
        waited = true;
    }
    if (waited) {
        const __int64 current = rasterizer_get_vblank_index();
        if (current > 0 && g_main_time_globals->last_vblank_index == current - 1)
            g_waited_vblank = current;
    }
    return waited;
}
#endif

#define MAIN_TIME_MAX(a, b) ((a) > (b) ? (a) : (b))
#define MAIN_TIME_MIN(a, b) ((a) < (b) ? (a) : (b))
// @address 0x98640 ?main_time_update@@YAMXZ
float main_time_update()
{
    unsigned long system_milliseconds = GetTickCount();
    s_main_time_globals *globals = g_main_time_globals;
    __int64 last_milliseconds = globals->last_milliseconds;
    __int64 milliseconds = (last_milliseconds & 0xffffffff00000000ui64) | system_milliseconds;
    if (milliseconds < last_milliseconds)
        milliseconds += 0x100000000ui64;
    __int64 initial_vblank = rasterizer_get_vblank_index();
    __int64 vblank = initial_vblank;
    long game_time = game_in_progress_inline() ? tls_game_time_globals()->time : 0;
    __int64 target_vblank = globals->last_vblank_index + 1;
#if !defined(_XBOX) || defined(__clang__)
    const unsigned long vblank_rate = port_d3d_vertical_blank_rate();
    float elapsed = 0.0f;
    static long long s_counter_frequency = 0;
    static long long s_last_counter = 0;
    static bool s_was_wall_clock = false;
    const bool wall_clock = port_d3d_main_wall_clock();
    // Honour a single pre-input wait once. If loading crossed even one
    // further blank, respect the reset and resume on the normal schedule.
    const bool reset_after_wait = g_waited_vblank > 0 && g_waited_vblank == vblank &&
        globals->last_vblank_index == vblank && !wall_clock && !s_was_wall_clock &&
        port_d3d_frames_between_ticks() && port_d3d_frame_blanks() == 1 && main_time_is_throttled();
    g_waited_vblank = 0;
    if (wall_clock) {
        __int64 now = 0;
        if (!s_counter_frequency)
            QueryPerformanceFrequency((_LARGE_INTEGER *)&s_counter_frequency);
        QueryPerformanceCounter((_LARGE_INTEGER *)&now);
        if (s_last_counter > 0 && s_counter_frequency > 0 && now > s_last_counter)
            elapsed = (float)((double)(now - s_last_counter) / (double)s_counter_frequency);
        s_last_counter = now;
        vblank = rasterizer_get_vblank_index();
        s_was_wall_clock = true;
    } else {
        if (reset_after_wait)
            target_vblank = vblank;
        while (main_time_is_throttled() && vblank < target_vblank) {
            publish_waiting_gamestate();
            void *event = g_synch_globals.sync_event[k_event_main_time_update_vblank].handle;
            if (event)
                WaitForSingleObjectEx(event, 0xffffffff, 0);
            vblank = rasterizer_get_vblank_index();
        }
        if (s_was_wall_clock && s_last_counter > 0 && s_counter_frequency > 0) {
            // Avoid a one-frame sim leap when leaving uncapped's 1000 Hz Sleep(1)
            // blank counter for a lower software cap rate.
            __int64 now = 0;
            QueryPerformanceCounter((_LARGE_INTEGER *)&now);
            if (now > s_last_counter)
                elapsed = (float)((double)(now - s_last_counter) / (double)s_counter_frequency);
        } else {
            float elapsed_vblanks = reset_after_wait ? 1.0f : (float)(vblank - g_main_time_globals->last_vblank_index);
            elapsed = elapsed_vblanks / (float)vblank_rate;
        }
        s_was_wall_clock = false;
        s_last_counter = 0;
        // Keep the last sample across a transition to display or render
        // pacing so the first frame on that clock does not lose its delta.
        if (port_d3d_frames_between_ticks())
            QueryPerformanceCounter((_LARGE_INTEGER *)&s_last_counter);
    }
#else
    while (main_time_is_throttled() && vblank < target_vblank) {
        publish_waiting_gamestate();
        void *event = g_synch_globals.sync_event[k_event_main_time_update_vblank].handle;
        if (event)
            WaitForSingleObjectEx(event, 0xffffffff, 0);
        vblank = rasterizer_get_vblank_index();
    }
    float elapsed_vblanks = (float)(vblank - g_main_time_globals->last_vblank_index);
    float elapsed = elapsed_vblanks / (float)main_time_get_vblank_rate();
#endif
    __int64 next_vblank = vblank;
    if (g_render_thread_enabled.peek() != 0)
#if !defined(_XBOX) || defined(__clang__)
        // main_time_throttle subtracts two. Wait one presentation interval from
        // the sampled blank, including any explicit HALO3_FRAME_BLANKS override.
        next_vblank += 2 + port_d3d_frame_blanks();
#else
        next_vblank += 4;
#endif
    else
        next_vblank += 2;
    elapsed = MAIN_TIME_MIN(MAIN_TIME_MAX(elapsed, 0.0f), 10.0f);
    s_main_time_globals *updated_globals = g_main_time_globals;
    updated_globals->last_game_time = game_time;
    updated_globals->last_milliseconds = milliseconds;
    updated_globals->last_vblank_index = vblank;
    updated_globals->target_display_vblank_index = next_vblank;
    updated_globals->last_initial_vblank_index = initial_vblank;
    return elapsed;
}


// @address 0x76b86c ?g_main_time_globals_allocator@@3V?$t_restricted_allocation_manager@$02$0A@$1?main_time_globals_post_copy_update@@YAXPAX@Z$1?__tls_set_g_main_time_globals_allocator@@YAX0@Z@@A
t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), &main_time_globals_post_copy_update,
    &__tls_set_g_main_time_globals_allocator> g_main_time_globals_allocator;
