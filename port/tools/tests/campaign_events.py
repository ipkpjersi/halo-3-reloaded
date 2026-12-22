"""Exercise the engine's event lookup without a game, map or multiplayer runtime."""
from pathlib import Path
import subprocess
import tempfile

from cache_ownership import ENGINE, definitions

unit = "game_engine_simulation.cpp"
source = (ENGINE / unit).read_text(encoding="utf-8")
start = source.index("enum e_game_engine_event_response_category")
categories = source[start:source.index("};", start) + 2]
methods = definitions(unit, "game_engine_simulation_response_get game_engine_event_runtime find_event_response")

fixture = r"""
#include <cassert>
struct s_tag_block { long count; void *address; };
struct s_multiplayer_globals_definition { s_tag_block runtime; } tag;
struct s_multiplayer_runtime_globals_definition {
    s_tag_block general_events, flavor_events, slayer_events, ctf_events, oddball_events,
        king_events, vip_events, juggernaut_events, territories_events, assault_events, infection_events;
} runtime;
struct s_game_globals { long multiplayer_globals_index; } globals;
struct s_game_engine_event_data {
    long type, event, cause_player_index, cause_team_index, effect_player_index, effect_team_index;
} event;
struct s_multiplayer_event_response_definition { long event, audience, required_field, excluded_audience; };
struct player_datum { struct { struct { long team_index; } host; } configuration; };
template<class T> T *datum_get(int, long) { static T player{}; return &player; }
int tls_player_data() { return 0; }
auto game_engine_simulation_get_game_globals() { return &globals; }
bool loaded;
#define TAG_GET(group, type, index) (loaded ? &tag : nullptr)
"""
checks = r"""
int main() {
    event.type = _game_engine_event_response_flavor;
    event.event = 42;
    auto find = [] { return find_event_response(0, &event, 2); };
    assert(!find());
    loaded = true;
    assert(!find());
    tag.runtime.count = 1;
    assert(!find()); // missing runtime, flavor_events is at offset 0x94 in the game
    tag.runtime.address = &runtime;
    runtime.flavor_events.count = 1;
    assert(!find());
    s_multiplayer_event_response_definition response = {42, 2, 0, 0};
    runtime.flavor_events.address = &response;
    assert(find() == &response);
    assert(!find_event_response(0, &event, 1));
    globals.multiplayer_globals_index = -1;
    assert(!find());
    globals.multiplayer_globals_index = 0;
    event.type = 5; // unused category
    assert(!find());
    event.type = _game_engine_event_response_slayer;
    runtime.slayer_events = {1, &response};
    assert(find() == &response);
}
"""
with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / "events.cpp"
    path.write_text("\n".join([fixture, categories, *methods, checks]), encoding="utf-8")
    exe = path.with_suffix(".exe")
    subprocess.run(["clang++", "-std=c++17", "-fms-extensions", "-Wall", "-Wextra", "-Werror",
                    path, "-o", exe], cwd=folder, check=True)
    subprocess.run([exe], cwd=folder, check=True, timeout=5)
    print("Campaign and multiplayer event lookup passed.")
