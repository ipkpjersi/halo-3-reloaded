// checkpoint_overwrite.py extracts the game's load, revert and exit functions.
// Stand in for storage and the running level with distinct checkpoint numbers.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define PD_EVENT(...) ((void)0)
#define FLAG(bit) (1 << (bit))
enum e_controller_index { player };
struct game_options {};
struct game_player_options {};
struct game_state_header {
    int gamestate_hash;
    int checkpoint;
};
constexpr long k_game_state_file_size = sizeof(game_state_header);
game_state_header live, disk, cache, staging;
struct {
    game_state_header *base_address = &live;
    game_state_header saved_game_header[1];
    int current_saved_game_index = 0;
    bool saved_game_valid = true, loaded_from_persistent_storage = false;
} game_state_globals;
struct {
    void *async_save_address = nullptr, *load_buffer_address = nullptr;
    void *primary_buffer_address = &live, *memory_save_address = &cache;
    long save_buffer_size = k_game_state_file_size;
    int storage_mode = 2, file_handles[1] = {};
    bool slot_valid[1] = {true}, memory_save_valid = true;
} g_game_state_async_file_state;
struct { bool reset_map, reset_map_random_seed, save_map_and_exit; } main_globals;
struct {
    bool map_change_pending, map_change_pending_unload;
    int game_loaded_status, map_change_timer;
    game_options pending_game_options;
} main_game_globals;
struct { game_options options; } game;
struct { bool m_game_revert_occurred; } watcher;
struct { decltype(::watcher) *watcher; } simulation = {&watcher};
struct { struct { int get_film_state() { return 0; } } saved_film; } saved_film_manager_globals;
bool g_checkpoint_protected, g_resume_menu_pending;
bool g_game_state_checkpoint_autosave_armed, g_game_state_autosave_rollback_pending;
int g_main_save_map_enabled = 1, g_game_state_loading_optional_cache_callback;
enum { GUIDE_TOAST_NOTICE };
enum { _async_category_saved_games = 8, _async_priority_blocking_generic = 9 };
enum { _saved_film_open_for_read, _saved_film_open_for_write };
enum { _optional_cache_user_game_state_loading, _optional_cache_user_cant_fail_blocking };
enum { _game_state_revert_by_scripting_bit, _game_state_revert_keep_playing_cinematic_outros_bit };
enum { _rebuild_players_bit = 2, _disable_campaign_metagame_bit = 10 };
enum Fault { none, missing, incompatible, mismatch, short_read, mixed_pair, bad_digest,
             no_memory, post_load_mismatch, write_error };
Fault fault;
bool lend_slot, changed_map;
int menus, notices, writes, deletes, restores, releases, locks, finishes;

// Even solo, the predicted campaign host's actor table lives outside the save.
int actor_checkpoint;
bool reloading;
void simulation_campaign_state_host_reload_begin() {
    assert(!reloading && !finishes);
    reloading = true;
    actor_checkpoint = -1;
}
void simulation_campaign_state_host_reload_end() {
    assert(reloading && actor_checkpoint == -1 && !locks && !finishes);
    actor_checkpoint = live.checkpoint;
    reloading = false;
}

auto tls_game_globals() { return &game; }
auto simulation_globals_get() { return &simulation; }
bool game_state_is_local_saveable_campaign(const game_options *) { return true; }
bool game_is_playback() { return false; }
bool game_in_progress_inline() { return true; }
bool main_save_map_should_write_state() { return true; }
void game_finish() { ++finishes; }
void main_menu_launch() { ++menus; main_game_globals.map_change_pending = true; }
void main_game_change_immediate(game_options *);
void guide_toast_post(int, const char *, const char *, const char *, const char *) { ++notices; }
void saved_film_manager_close() {}
void saved_film_manager_notify_gamestate_load() {}
void players_update_for_checkpoint() {}
void game_state_wait_for_async_save(void *) {}
void saved_game_files_wait_for_async_autosave(int) {}
void saved_game_files_delete_campaign_session_saved_game_state(const game_options *) { ++deletes; }
void game_state_call_before_save_procs(int) { ++locks; }
void game_state_call_after_save_procs(int) { --locks; }
void game_state_call_before_load_procs(long flags) {
    // Resume rebuilds the players; the host must have dropped the mission's own objects by then.
    if (flags & FLAG(_rebuild_players_bit)) assert(reloading && actor_checkpoint == -1);
}
void restricted_region_handle_gamestate_load() {}
void game_state_call_after_load_procs(long) { ++restores; }
void game_state_save() {
    assert(reloading && actor_checkpoint == -1);
    cache = live;
}
auto game_state_current_header() { return &live; }
bool game_state_header_valid(game_state_header *) { return fault != incompatible; }
bool game_state_header_matches_current_network_session_settings(const game_state_header *) { return fault != mismatch; }
bool game_state_header_prepare_to_load(game_state_header *, bool, bool, bool *changed) {
    if (changed) *changed = changed_map;
    return true;
}
bool game_state_header_matches(game_state_header *, game_state_header *) {
    return fault != post_load_mismatch || restores == 0;
}
bool game_state_security_verify_signature_internal(game_state_header *state, bool) {
    assert(state && state != &live);
    return fault != bad_digest;
}
void *_optional_cache_try_to_allocate(int, int, long, int *) { return lend_slot ? &staging : nullptr; }
void _optional_cache_free(int, void *buffer) { assert(buffer == &staging); ++releases; }
bool saved_game_files_get_saved_game_state_header_blocking(e_controller_index, game_state_header *out, long) {
    *out = disk;
    return fault != missing;
}
bool saved_game_files_get_saved_game_state_header(e_controller_index, game_state_header *out, long) {
    assert(out != &live);
    *out = disk;
    if (fault == mixed_pair) ++out->gamestate_hash;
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
void internal_async_yield_until_done(c_synchronized_long *, int, int, int, int, int) {}
int simple_yield_function;
void main_loop_pregame_disable(int) { assert(false); }
bool saved_game_files_try_write_checkpoint(const game_state_header *header, const void *buffer, long) {
    assert(locks == 1 && header == buffer);
    assert(reloading && actor_checkpoint == -1);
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
    live = {0, 0};
    disk = {1, 1};
    cache = {2, 2};
    game_state_globals = {};
    g_game_state_async_file_state = {};
    main_globals = {};
    main_game_globals = {};
    g_checkpoint_protected = false;
    g_game_state_checkpoint_autosave_armed = true;
    fault = problem;
    lend_slot = slot;
    menus = notices = writes = deletes = restores = releases = locks = finishes = 0;
    actor_checkpoint = 0;
    reloading = false;
}

void quit() {
    main_globals.save_map_and_exit = true;
    main_save_map_and_exit_private();
    assert(finishes == 1 && !main_globals.save_map_and_exit && !main_globals.reset_map && locks == 0);
}

int main() {
    // On both storage paths the final tick must use units from the restored
    // checkpoint, even if writing it to disk failed.
    for (int mode = 1; mode <= 2; ++mode) {
        const Fault exits[] = {none, bad_digest, post_load_mismatch, write_error};
        for (Fault problem : exits) {
            start(problem, true);
            g_game_state_async_file_state.storage_mode = mode;
            live.checkpoint = actor_checkpoint = 314;
            quit();
            assert(!reloading && actor_checkpoint == live.checkpoint);
            assert(disk.checkpoint == (problem == none ? 2 : 1));
        }
    }

    const Fault failures[] = {missing, incompatible, mismatch, short_read, mixed_pair, bad_digest, no_memory};
    for (int slot = 0; slot <= 1; ++slot) {
        for (int changed = 0; changed <= 1; ++changed) {
            changed_map = changed;
            for (Fault problem : failures) {
                if (slot && problem == no_memory) continue;
                start(problem, slot);
                main_game_globals.map_change_pending = true;
                process_map_change();
                assert(main_game_globals.map_change_pending && !g_resume_menu_pending);
                assert(menus == 1 && notices == 1 && !restores && live.checkpoint == 0);
                assert(!reloading && actor_checkpoint == live.checkpoint);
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
        main_game_globals.map_change_pending = true;
        process_map_change();
        assert(!main_game_globals.map_change_pending && !g_resume_menu_pending);
        assert(game_state_globals.loaded_from_persistent_storage && live.checkpoint == 1 && !menus);
        assert(!reloading && actor_checkpoint == live.checkpoint);
        assert(game_state_should_autosave_checkpoint() && releases == slot);
        cache = {2, 2};
        live.checkpoint = 3;
        quit();
        assert(writes == 1 && disk.checkpoint == 2 && notices == 0 && releases == 2 * slot);
    }
    start(bad_digest, true);
    g_game_state_async_file_state.storage_mode = 1;
    quit();
    assert(!writes && notices == 1);
    start(none, true);
    game_state_globals.saved_game_valid = false;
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
