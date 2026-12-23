// checkpoint_overwrite.py extracts the game's load, revert and exit functions.
// Stand in for storage and the running level with distinct checkpoint numbers.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define PD_EVENT(...) ((void)0)
enum e_controller_index { player };
struct game_options {};
struct game_player_options {};
struct s_game_state_header {
    struct { int digest; } scenario;
    int checkpoint;
};
using game_state_header = s_game_state_header;
constexpr long k_game_state_file_size = sizeof(game_state_header);
game_state_header live, disk, cache, staging;
struct {
    game_state_header *game_state_buffer = &live;
    game_state_header headers[1];
    int index = 0;
    bool active = true, loaded_from_persistent_storage = false;
} game_state_globals;
struct {
    void *async_save_address = nullptr, *load_buffer_address = nullptr;
    void *primary_buffer_address = &live, *memory_save_address = &cache;
    long save_buffer_size = k_game_state_file_size;
    int storage_mode = 2, file_handles[1] = {};
    bool slot_valid[1] = {true}, memory_save_valid = true;
} g_game_state_async_file_state;
struct { bool reset_map, reset_map_parameter, shutdown_requested; } main_globals;
struct {
    bool game_change_in_progress, game_unload_pending;
    int status, game_change_timer;
    game_options options;
} main_game_globals;
struct { game_options options; } game;
struct { bool m_initial_player_update; } watcher;
struct { decltype(::watcher) *watcher; } simulation = {&watcher};
struct { struct { int get_mode() { return 0; } } film; } g_saved_film_timer_globals;
bool g_checkpoint_protected, g_resume_menu_pending;
bool g_game_state_checkpoint_autosave_armed, g_game_state_autosave_rollback_pending;
int g_main_save_map_enabled = 1, g_game_state_load_listener;
enum { GUIDE_TOAST_NOTICE };
enum Fault { none, missing, incompatible, mismatch, short_read, mixed_pair, bad_digest,
             no_memory, post_load_mismatch, write_error };
Fault fault;
bool lend_slot, changed_map;
int menus, notices, writes, deletes, restores, releases, locks, finishes;

auto tls_game_globals() { return &game; }
auto simulation_globals_get() { return &simulation; }
bool game_state_is_local_saveable_campaign(const game_options *) { return true; }
bool game_is_cooperative() { return false; }
bool game_in_progress() { return true; }
bool main_save_map_should_write_state() { return true; }
void game_finish() { ++finishes; }
void main_menu_launch() { ++menus; main_game_globals.game_change_in_progress = true; }
void main_game_change_immediate(game_options *);
void guide_toast_post(int, const char *, const char *, const char *, const char *) { ++notices; }
void saved_film_dispose() {}
void saved_film_notify_game_state_load() {}
void players_update_for_checkpoint() {}
void game_state_wait_for_async_save(void *) {}
void saved_game_files_wait_for_async_autosave(int) {}
void saved_game_files_delete_campaign_session_saved_game_state(const game_options *) { ++deletes; }
void game_state_lock_and_halt_render_thread(int) { ++locks; }
void game_state_unlock_and_resume_render_thread(int) { --locks; }
void game_state_prepare_for_load(long) {}
void game_state_call_before_load_procs() {}
void game_state_handle_after_load(long) { ++restores; }
void game_state_save() { cache = live; }
auto game_state_current_header() { return &live; }
bool game_state_header_valid(game_state_header *) { return fault != incompatible; }
bool game_state_saved_game_matches_session(const game_state_header *) { return fault != mismatch; }
bool game_state_prepare_game_from_header(game_state_header *, bool, bool, bool *changed) {
    if (changed) *changed = changed_map;
    return true;
}
bool game_state_header_matches(game_state_header *, game_state_header *) {
    return fault != post_load_mismatch || restores == 0;
}
bool game_state_verify_hash(game_state_header *state, bool) {
    assert(state && state != &live);
    return fault != bad_digest;
}
void *game_state_procs_try_and_get_slot(int, int, long, int *) { return lend_slot ? &staging : nullptr; }
void game_state_call_after_load_procs(int, void *buffer) { assert(buffer == &staging); ++releases; }
bool saved_game_files_get_game_state_options(e_controller_index, game_state_header *out, long) {
    *out = disk;
    return fault != missing;
}
bool saved_game_files_get_saved_game_state_header(e_controller_index, game_state_header *out, long) {
    assert(out != &live);
    *out = disk;
    if (fault == mixed_pair) ++out->scenario.digest;
    return fault != short_read;
}
struct c_synchronized_long {
    long value;
    explicit c_synchronized_long(long v) : value(v) {}
    long peek() { return value; }
};
void async_read_position(int, void *out, long size, int, int, int, c_synchronized_long *bytes, c_synchronized_long *) {
    assert(out != &live);
    memcpy(out, &cache, size);
    bytes->value = size - (fault == short_read);
}
void async_block_until_done(c_synchronized_long *, int, int, int, int, int) {}
int simple_yield_function;
void main_set_idle_recursion(int) { assert(false); }
bool saved_game_files_try_write_checkpoint(const game_state_header *header, const void *buffer, long) {
    assert(locks == 1 && header == buffer);
    ++writes;
    if (fault == write_error) return false;
    disk = *header;
    return true;
}
void saved_game_files_write_saved_game_state(const game_state_header *, long, const void *, long) { assert(false); }

// The solo identity fix also runs these paths on builds that include it.
const game_player_options *game_state_get_solo_player(game_options *) { return nullptr; }
void game_state_move_solo_save_to_player(game_player_options *) { assert(false); }
#define malloc(size) (fault == no_memory ? nullptr : std::malloc(size))
#include "checkpoint_paths.inl"
#undef malloc

void main_game_change_immediate(game_options *) { game_state_try_and_load_from_persistent_storage(player); }

void start(Fault problem, bool slot) {
    live = {{0}, 0};
    disk = {{1}, 1};
    cache = {{2}, 2};
    game_state_globals = {};
    g_game_state_async_file_state = {};
    main_globals = {};
    main_game_globals = {};
    g_checkpoint_protected = false;
    g_game_state_checkpoint_autosave_armed = true;
    fault = problem;
    lend_slot = slot;
    menus = notices = writes = deletes = restores = releases = locks = finishes = 0;
}

void quit() {
    main_globals.shutdown_requested = true;
    main_save_map_and_exit_private();
    assert(finishes == 1 && !main_globals.shutdown_requested && !main_globals.reset_map && locks == 0);
}

int main() {
    const Fault failures[] = {missing, incompatible, mismatch, short_read, mixed_pair, bad_digest, no_memory};
    for (int slot = 0; slot <= 1; ++slot) {
        for (int changed = 0; changed <= 1; ++changed) {
            changed_map = changed;
            for (Fault problem : failures) {
                if (slot && problem == no_memory) continue;
                start(problem, slot);
                main_game_globals.game_change_in_progress = true;
                process_map_change();
                assert(main_game_globals.game_change_in_progress && !g_resume_menu_pending);
                assert(menus == 1 && notices == 1 && !restores && live.checkpoint == 0);
                assert(!game_state_should_autosave_checkpoint() && !g_game_state_checkpoint_autosave_armed);
                game_state_delete_campaign_session_autosave(&game.options);
                quit();
                assert(!writes && !deletes && disk.checkpoint == 1 && notices == 1);
            }
        }
        const Fault revert_failures[] = {incompatible, short_read, bad_digest, post_load_mismatch, no_memory};
        for (Fault problem : revert_failures) {
            if (slot && problem == no_memory) continue;
            start(problem, slot);
            quit();
            assert(!writes && disk.checkpoint == 1 && notices == 1);
        }
        start(none, slot);
        main_game_globals.game_change_in_progress = true;
        process_map_change();
        assert(!main_game_globals.game_change_in_progress && !g_resume_menu_pending);
        assert(game_state_globals.loaded_from_persistent_storage && live.checkpoint == 1 && !menus);
        assert(game_state_should_autosave_checkpoint() && releases == slot);
        cache = {{2}, 2};
        live.checkpoint = 3;
        quit();
        assert(writes == 1 && disk.checkpoint == 2 && notices == 0 && releases == 2 * slot);
    }
    start(bad_digest, true);
    g_game_state_async_file_state.storage_mode = 1;
    quit();
    assert(!writes && notices == 1);
    start(none, true);
    game_state_globals.active = false;
    quit();
    assert(!writes && notices == 1);
    start(write_error, true);
    quit();
    assert(writes == 1 && disk.checkpoint == 1 && notices == 1);
    start(bad_digest, true);
    game_state_revert(0);
    assert(main_globals.reset_map && !writes);
    puts("Checkpoint protection passed for Resume, Save and Quit, and ordinary Revert.");
}
