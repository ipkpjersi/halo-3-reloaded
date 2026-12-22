// Only the decisions in decisions.inc come from the engine. Provide small stand-ins
// for scenario storage, iterators, script execution and downstream side effects.
#include <cassert>
#include <cstdio>

#ifndef _MSC_VER
#define __forceinline inline
#endif
#define DATUM_INDEX_TO_ABSOLUTE_INDEX(x) ((x) & 0xffff)
#define TEST_BIT(value, bit) (((value) & (1u << (bit))) != 0)
constexpr int NONE = -1;
struct block { int count; void *address; };
struct s_task {
    long name;
    int inhibit_difficulty = 0, maximum_squad_count = 0, maximum_body_count = 0;
    float minimum_strength = -1;
    unsigned flags = 0;
} tasks[] = {{17}, {23}};
struct s_objective { long name; block tasks; } definitions[] = {
    {101, {2, tasks}}, {102, {0, nullptr}}, {103, {0, nullptr}},
};
struct scenario { block objectives; } world{{3, definitions}}, *global_scenario = &world;
void *tag_block_get_element_with_size(block *b, int index, unsigned size) {
    assert(index >= 0 && index < b->count);
    return static_cast<char *>(b->address) + size * index;
}
struct ai_globals_type { short next_decision_index; long current_squad; } globals{}, *ai_globals = &globals;
struct game_time_globals_definition { int time, ticks_per_second; } timer{0, 30};
#define TLS_GAME_TIME_GLOBALS (&timer)
constexpr float k_objectives_break_timeout_seconds = 1; // No broken records in these cases.
struct squad_datum {
    int objective_index = 0, task_index = 0, next_index = NONE;
    int living_count = 2, strength = 7, flags = 0x80;
} squad;
struct s_objective_record {
    bool changed = true;
    int first_squad_index = NONE, first_unassigned_squad_index = NONE;
} objectives[3];
struct storage { void *data; } objective_store{objectives}, squad_store{&squad};
storage *g_objectives_data = &objective_store, *squad_data = &squad_store;
enum flag { _task_record_broken, _task_record_activated, _task_record_active_latched, _task_record_exhausted };
struct s_task_record {
    struct {
        bool values[4]{};
        bool test(flag index) const { return values[index]; }
        void set(flag index, bool value) { values[index] = value; }
    } flags;
    int count = 0, deaths = 0, body_count = 0, break_time = 0;
} records[2];
s_task_record *objective_get_task_record(long obj, int task) {
    assert(obj == 0 && task >= 0 && task < 2);
    return &records[task];
}
s_task *objective_get_task(s_objective *obj, int task) {
    return static_cast<s_task *>(tag_block_get_element_with_size(&obj->tasks, task, sizeof(s_task)));
}
s_task *objective_get_task(short obj, int task) { return objective_get_task(&definitions[obj], task); }

int updates, probes[3], attempts, winner;
void task_update(int, int) { ++updates; }
void task_update_behaviors(int, int) {}
bool objective_decide(short i) {
    assert(i >= 0 && i < 3 && attempts < 3);
    probes[attempts++] = i;
    return i == winner;
}
struct s_task_info { int squad_count; };
struct s_task_iterator { short objective_index, task_index; };
void task_iterator_new(s_task_iterator *, short, short) {}
bool task_iterator_next(s_task_iterator *) { return false; }
void task_exhaust(short obj, short task) {
    objective_get_task_record(obj, task)->flags.set(_task_record_exhausted, true);
}
bool objectives_task_flag_test(s_task *t, int bit) { return TEST_BIT(t->flags, bit); }
int objectives_game_difficulty_level_get() { return 0; }
float objectives_objective_task_get_strength(short, short) { return 0.5f; }
bool script_active, actor_present;
bool objectives_objective_task_test_script_activation(short, short) { return script_active; }
struct ai_index_actor_iterator {};
void ai_index_actor_iterator_new(long, ai_index_actor_iterator *) {}
bool ai_index_actor_iterator_next(ai_index_actor_iterator *) { return actor_present; }

int created, assigned, squad_count, assigned_objective, assigned_task;
void squad_create(long index, int team, int location, int count, bool force, bool collect, bool scripted) {
    assert(index == 3 && team == NONE && location == NONE && count == 2);
    assert(!force && collect && scripted);
    ++created;
}
struct ai_index_squad_iterator { long squad_index; };
void ai_index_squad_iterator_new(long, ai_index_squad_iterator *it) { it->squad_index = -1; }
bool ai_index_squad_iterator_next(ai_index_squad_iterator *it) { return ++it->squad_index < squad_count; }
void squad_set_objective(long index, short obj, short task, bool temporary) {
    assert(index < squad_count && !temporary);
    ++assigned;
    assigned_objective = obj;
    assigned_task = task;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wlogical-op-parentheses"
#include "decisions.inc"
#pragma clang diagnostic pop

static void placement_and_assignment() {
    ai_scripting_place2_internal(0x20000003, 2, true);
    ai_scripting_place2_internal(0x20000004, 0, true);
    assert(created == 1 && globals.current_squad == 0x20000004);
    ai_scripting_place2_internal(0x40000001, 2, true);
    ai_scripting_place2_internal(-1, 2, true);
    assert(created == 1 && globals.current_squad == 0x40000001);

    assert(ai_scripting_set_task(0, 101, 23) && assigned == 0);
    squad_count = 2;
    assert(ai_scripting_set_task(0, 101, 23));
    assert(assigned == 2 && assigned_objective == 0 && assigned_task == 1);
    assert(ai_scripting_set_task(0, 101, 0));
    assert(assigned == 4 && assigned_objective == 0 && assigned_task == NONE);
    assert(ai_scripting_set_task(0, 101, 99));
    assert(assigned == 6 && assigned_objective == NONE && assigned_task == NONE);
    assert(ai_scripting_set_task(0, 999, 23));
    assert(assigned == 8 && assigned_objective == NONE && assigned_task == NONE);
}

static void scheduling() {
    objectives[0].first_squad_index = 0;
    globals.next_decision_index = 2;
    winner = 0;
    objectives_update();
    assert(updates == 2 && objectives[0].changed && !objectives[1].changed && !objectives[2].changed);
    assert(records[0].count == 2 && records[0].count != squad.strength);
    assert(attempts == 2 && probes[0] == 2 && probes[1] == 0 && globals.next_decision_index == 1);
    squad.flags = 0;
    attempts = 0;
    winner = NONE;
    objectives_update();
    assert(updates == 4 && !objectives[0].changed && records[0].count == 2);
    assert(attempts == 3 && probes[0] == 1 && probes[1] == 2 && probes[2] == 0);
    attempts = 0;
    globals.next_decision_index = -1;
    winner = 0;
    objectives_update();
    assert(updates == 4 && attempts == 1 && probes[0] == 0);
    attempts = 0;
    world.objectives.count = 0;
    objectives_update();
    assert(attempts == 0);
    world.objectives.count = 3;
}

static void activation() {
    constexpr long id = 0xa0010000u; // Type 5, objective 0, task 1.
    assert(ai_scripting_task_status(0) == -1);
    assert(ai_scripting_task_status(id + 3) == -1);
    assert(!ai_scripting_set_task_condition(id + 0x10000, true));
    assert(ai_scripting_set_task_condition(id, true));
    assert(ai_scripting_task_status(id) == 0); // Latching alone does not mark activated.
    assert(objective_task_test_activation(0, 1, nullptr, true, nullptr));
    assert(ai_scripting_task_status(id) == 2);
    assert(ai_scripting_set_task_condition(id, false));
    assert(ai_scripting_task_status(id) == 4);
    actor_present = true;
    assert(ai_scripting_task_status(id) == 1); // Actor lookup takes precedence.
    actor_present = false;
    auto &r = records[1];
    r.flags.set(_task_record_exhausted, false);
    assert(ai_scripting_task_status(id) == 3);
    script_active = true;
    tasks[1].maximum_body_count = r.body_count = 1;
    assert(ai_scripting_task_status(id) == 2); // No task_info in this query.
    s_task_info empty{0};
    bool exhausted = false;
    assert(!objective_task_test_activation(0, 1, &empty, false, &exhausted));
    assert(exhausted && !r.flags.test(_task_record_exhausted));
    assert(!objective_task_test_activation(0, 1, &empty, true, &exhausted));
    assert(r.flags.test(_task_record_exhausted));
    assert(ai_scripting_set_task_condition(id, true));
    tasks[1].minimum_strength = 0.6f;
    assert(ai_scripting_task_status(id) == 4 && !r.flags.test(_task_record_exhausted));
    tasks[1].minimum_strength = 0.5f;
    assert(ai_scripting_task_status(id) == 2);
}

int main() {
    placement_and_assignment();
    scheduling();
    activation();
    std::puts("AI placement, assignment, objective scheduling and task status passed");
}
