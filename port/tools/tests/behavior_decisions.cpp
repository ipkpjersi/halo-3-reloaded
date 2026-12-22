// Minimal storage and callback signatures for the four extracted engine functions.
#include <cassert>
#include <cstdio>
#include <cstring>
constexpr short NONE = -1;
struct s_behavior_arguments { short script_index, pad; float distance; };
struct s_behavior_input { short type; };
struct c_behavior_state { short child_index; int start_time; s_behavior_input impulse; };
struct child_entry {
    unsigned short behavior_index;
    void (*setup)(c_behavior_state *, const s_behavior_arguments *);
    bool interruptible;
    short test_type, test_index;
    float test_seconds;
    bool has_arguments;
    s_behavior_arguments arguments;
};
struct custom_child_entry { short type, behavior_index; child_entry entry; };
struct custom_child_list { short behavior_index; custom_child_entry *entries; short count; };
struct precomputed_child_list { short offset; signed char count; };
precomputed_child_list g_precomputed_child_list_indices[197][25];
child_entry *g_precomputed_child_entries[5120];
struct Behavior_header { int type, kind, flags; };
struct Mutex_group : Behavior_header { short child_count; child_entry *children; };
struct Behavior : Behavior_header {
    short (*get_desire)(long, const s_behavior_input *, const s_behavior_arguments *);
};
struct Behavior_impulse : Behavior_header { short (*get_impulse)(long, c_behavior_state *); };
struct behavior_info { Behavior_header *header; };
struct actor_datum { int child_test_times[14], stimulus_flags; } subject;
#define BEHAVIOR_DATUM_GET(data, type, index) (&subject)
struct clock_data { int time; } timer_data{60}, *game_time_globals = &timer_data;
float natural_game_ticks_to_seconds(float ticks) { return ticks / 30; }
int g_action_selection_nonce = 1, global_condition_flags = 1;
bool global_style_vector[197];
bool bit_vector_test(const bool *style, int index) { return style[index]; }
int setups;
void setup_go_to_behavior(c_behavior_state *, const s_behavior_arguments *) { ++setups; }

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "decisions.inc"
#pragma clang diagnostic pop

static void compare_lists() {
    behaviors_initialize();
    const short *it = expected;
    int offset = 0;
    for (int actor = 0; actor < 25; ++actor) {
        for (int parent = 0; parent < 197; ++parent) {
            auto list = g_precomputed_child_list_indices[parent][actor];
            if (!global_behavior_info[parent].header) {
                assert(list.offset == NONE && list.count == 0);
                continue;
            }
            assert(it < expected + sizeof(expected) / sizeof(short));
            assert(list.offset == offset && list.count == *it++);
            for (int i = 0; i < list.count; ++i) {
                assert(it < expected + sizeof(expected) / sizeof(short));
                assert(g_precomputed_child_entries[offset++]->behavior_index == (unsigned short)*it++);
            }
        }
    }
    assert(it == expected + sizeof(expected) / sizeof(short));
    std::printf("Matched %d ordered AI child IDs and all group offsets and counts\n", offset);
}

static void selection() {
    // Use a synthetic group with two equal desires, a stronger one and an impulse.
    Behavior ordinary{{2, 0, 1}, [](long, const s_behavior_input *, const s_behavior_arguments *a) -> short {
        return a->script_index;
    }};
    Behavior_impulse impulse{{0, 0, 1}, [](long, c_behavior_state *) -> short { return 3; }};
    for (int i = 1; i <= 4; ++i) {
        global_style_vector[i] = true;
        global_behavior_info[i].header = i == 4 ? static_cast<Behavior_header *>(&impulse) : &ordinary;
    }
    child_entry a{1, nullptr, true, 0, -1, 0, true, {1, 0, 0}};
    child_entry b{2, nullptr, true, 0, -1, 0, true, {1, 0, 0}};
    child_entry c{3, setup_go_to_behavior, true, 0, -1, 0, true, {2, 0, 0}};
    child_entry d{4, nullptr, true, 0, -1, 0, false, {}};
    child_entry *children[] = {&a, &b, &c, &d};
    c_behavior_state state{}, child_state{};
    short score, ordinal;
    auto decide = [&](int end, short running = NONE) {
        return behavior_decide_internal(0, children, 0, end, &state, &child_state, running, &score, &ordinal);
    };
    assert(decide(2) == 1 && score == 1 && ordinal == 0);
    assert(decide(4) == 3 && score == 2 && ordinal == 2 && setups == 1);
    c.interruptible = false;
    assert(decide(4, 9) == 3 && score == 3 && ordinal == 3 && setups == 1);
    assert(decide(4, 2) == 1 && state.child_index == 1);
    global_style_vector[3] = false;
    assert(decide(4) == 1); // Also excludes the impulse's resolved destination.
    global_style_vector[3] = true;
    ordinary.kind = g_action_selection_nonce;
    assert(decide(4) == NONE);
    ordinary.kind = 0;

    a.test_type = 1;
    a.test_index = 0;
    a.test_seconds = 1;
    subject.child_test_times[0] = 30;
    assert(decide(1) == NONE); // Strictly greater than the timeout.
    subject.child_test_times[0] = 29;
    assert(decide(1) == 1 && subject.child_test_times[0] == 60);
    a.test_type = 2;
    assert(decide(1) == NONE);
    state.start_time = 60;
    assert(decide(1) == 1);
    a.test_type = 3;
    assert(decide(1) == NONE);
    subject.stimulus_flags = 1;
    assert(decide(1) == 1);
    std::puts("AI child gates, priority, interruption and impulse resolution passed");
}

int main() {
    compare_lists();
    selection();
}
