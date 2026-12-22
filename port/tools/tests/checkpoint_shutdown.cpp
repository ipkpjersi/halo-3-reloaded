#include <cassert>
#include <cstdio>
#include <cstring>

struct c_synchronized_long { long value; long peek() { return value; } };
struct s_saved_game_async_autosave_target { long controller_index; bool succeeded; };
struct s_async_task {};
using game_state_header = int;
using e_async_completion = int;
enum { _async_priority_blocking_generic, _async_category_saved_games };
struct { long async_save_state; void *async_save_address; } g_game_state_async_file_state;
int writes, completions, drains;
bool queue_full;
game_state_header checkpoint;
void __lwsync() {}
#define _InterlockedExchange(p, v) (*(p) = (v))
long exchange_once(long *p, long v, long expected) {
    long before = *p;
    if (before == expected) *p = v;
    return before;
}
#define _InterlockedCompareExchange exchange_once
long saved_game_files_collect_autosave_targets(const int *, s_saved_game_async_autosave_target *t, long *players) {
    *players = 1;
    t[0] = {1, false};
    return 1;
}
bool saved_game_files_write_atomic_target(s_saved_game_async_autosave_target *, const int *, const void *) {
    ++writes;
    return true;
}
void saved_game_files_finalize_autosave_targets(s_saved_game_async_autosave_target *t, long count, long) {
    assert(count == 1 && t[0].succeeded);
    ++completions;
}
using callback = int (*)(s_async_task *);
callback work;
c_synchronized_long *done_flag;
long async_task_add_ex(int, s_async_task *, int, callback fn, c_synchronized_long *done, bool) {
    if (queue_full) return -1;
    work = fn;
    done_flag = done;
    return 1;
}
void SwitchToThread() {
    assert(work && work(nullptr) == 1);
    work = nullptr;
    // Only the worker may signal after returning from the callback.
    assert(!done_flag->peek());
    done_flag->value = 1;
}
void game_state_wait_for_async_save(void *);
extern "C" void saved_game_files_finish_async_autosave();
extern "C" void saved_game_files_cancel_async_autosave();
#include "autosave.inl"

void game_state_wait_for_async_save(void *buffer) {
    ++drains;
    assert(saved_game_files_start_async_autosave_commit(buffer));
    SwitchToThread();
    saved_game_files_finish_async_autosave();
    g_game_state_async_file_state = {};
}

int main() {
    for (int stage = 2; stage <= 4; ++stage) {
        saved_game_files_prepare_async_autosave(&checkpoint);
        g_game_state_async_file_state = {stage, &checkpoint};
        saved_game_files_wait_for_async_autosave(1);
        assert(writes == stage - 1 && completions == writes && drains == writes);
    }
    for (int owner_first = 0; owner_first < 2; ++owner_first) {
        saved_game_files_prepare_async_autosave(&checkpoint);
        assert(!saved_game_files_is_async_autosave_commit_done());
        assert(saved_game_files_start_async_autosave_commit(&checkpoint));
        saved_game_files_wait_for_async_autosave(0); // unrelated controller
        assert(!saved_game_files_is_async_autosave_commit_done());
        if (owner_first) SwitchToThread();
        else saved_game_files_wait_for_async_autosave(1);
        assert(saved_game_files_is_async_autosave_commit_done()); // game state 5
        saved_game_files_finish_async_autosave();
        saved_game_files_wait_for_async_autosave(-1);
        assert(writes == 4 + owner_first && completions == writes);
    }
    queue_full = true;
    saved_game_files_prepare_async_autosave(&checkpoint);
    assert(!saved_game_files_start_async_autosave_commit(&checkpoint));
    assert(writes == 6 && completions == writes);
    puts("Checkpoint completion passed for controller cleanup, owner polling and inline writes.");
}
