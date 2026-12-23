// A file is one generation number. A simulated interruption stops execution
// immediately after a durable operation. Reopening uses only the files left.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

using game_state_header = int;
std::map<std::string, int> files;
int operation, fail, interrupt;
bool block_rollback;
struct interrupted {};
void csstrnzcpy(char *out, const char *in, int size) { snprintf(out, size, "%s", in); }
void csstrnzcat(char *out, const char *in, int size) {
    const auto used = strlen(out);
    snprintf(out + used, size - used, "%s", in);
}
bool saved_game_files_xbox_path_exists(const char *path) { return files.count(path) != 0; }
void saved_game_files_delete_xbox_path_if_exists(const char *path) { files.erase(path); }
int port_storage_write_file_durable(const char *path, const void *data, unsigned) {
    if (++operation == fail) return 1;
    files[path] = *static_cast<const int *>(data);
    if (operation == interrupt) throw interrupted{};
    return 0;
}
int port_storage_rename_replace(const char *from, const char *to) {
    if (++operation == fail || (block_rollback && strstr(from, ".previous"))) return 1;
    files[to] = files.at(from);
    files.erase(from);
    if (operation == interrupt) throw interrupted{};
    return 0;
}

#include "checkpoint_files.inl"

int main() {
    for (int players = 1; players <= 4; ++players) {
        s_saved_game_async_autosave_target t = {};
        const char *header, *state, *tmp_header, *tmp_state;
        saved_game_files_get_slot_file_names(players, &header, &state, &tmp_header, &tmp_state, nullptr, nullptr);
        csstrnzcpy(t.header_xbox_path, header, 256);
        csstrnzcpy(t.state_xbox_path, state, 256);
        csstrnzcpy(t.tmp_header_xbox_path, tmp_header, 256);
        csstrnzcpy(t.tmp_state_xbox_path, tmp_state, 256);
        const int next = 2;
        for (int step = 1; step <= 5; ++step) {
            for (int crash = 0; crash <= 1; ++crash) {
                files = {{header, 1}, {state, 1}};
                operation = 0;
                interrupt = crash ? step : 0;
                fail = crash ? 0 : step;
                try {
                    assert(!saved_game_files_write_atomic_target(&t, &next, &next));
                    assert(!crash);
                } catch (interrupted &) { assert(crash); }
                interrupt = fail = 0;
                assert(saved_game_files_recover_slot("", players));
                saved_game_files_cleanup_slot_temps("", players);
                const int expected = crash && step == 5 ? next : 1;
                assert(files.size() == 2 && files.at(header) == expected && files.at(state) == expected);
            }
        }
        files = {{header, 1}, {state, 1}};
        operation = 0;
        fail = 5;
        block_rollback = true;
        assert(!saved_game_files_write_atomic_target(&t, &next, &next));
        assert(!saved_game_files_recover_slot("", players));
        assert(!saved_game_files_write_atomic_target(&t, &next, &next));
        block_rollback = false;
        fail = 0;
        assert(saved_game_files_recover_slot("", players));
        assert(files.at(state) == 1 && files.at(header) == 1);
        assert(saved_game_files_write_atomic_target(&t, &next, &next));
        assert(files.size() == 2 && files.at(state) == next && files.at(header) == next);
        files.clear();
        assert(saved_game_files_write_atomic_target(&t, &next, &next));
        assert(files.size() == 2 && files.at(state) == next && files.at(header) == next);
    }
    puts("Checkpoint pair recovery passed for all four player counts.");
}
