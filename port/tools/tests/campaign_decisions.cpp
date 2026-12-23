// Exercise the game decisions without a save file, world, camera or live player.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

#define PD_ADD(...) ((void)0)
#define PD_EVENT(...) ((void)0)
constexpr long NONE = -1;
struct real_point3d { float x, y, z; };
struct real_matrix4x3 {};
struct object_datum {
    float body_vitality;
    int body_stun_ticks;
    real_point3d bounding_center;
} unit;
struct player_datum { long unit_index; } player{7};
struct save_data {
    int state, safe_check_ticks, safe_count, start_time, last_save_time;
} request, *g_game_save_globals = &request;
bool cinematic, lost, safe;
int tick, queries, resets, saves, messages, records;
bool cinematic_in_progress() { return cinematic; }
bool game_is_lost() { return lost; }
int game_time_get() { return tick; }
int game_seconds_to_ticks_round(float s) { return int(std::round(30 * s)); }
float game_ticks_to_seconds(int t) { return t / 30.0f; }
bool game_safe_to_save_internal(bool) { ++queries; return safe; }
void director_reset() { ++resets; }
void main_save_map() { ++saves; }
void chud_messaging_special_save(bool show) { assert(show); ++messages; }
void simulation_campaign_state_record_checkpoint() { ++records; }
player_datum *tls_player_data() { return &player; }
template<class T> struct c_data_iterator {
    T *value;
    bool pending;
    void begin(T *p) { value = p; pending = true; }
    bool next() { bool result = pending; pending = false; return result; }
    T *get_datum() { return value; }
};
object_datum *object_try_and_get_and_verify_type(long id, int mask) {
    assert(id == 7 && mask == 0x1003);
    return &unit;
}

struct scenario_trigger_volume { real_point3d extents; } box{{2, 3, 4}};
struct scenario {
    struct { scenario_trigger_volume *address; } trigger_volumes;
} level{{&box}}, *global_scenario = &level;
bool frame_available;
bool trigger_volume_get_matrix(scenario_trigger_volume *v, real_matrix4x3 *) {
    assert(v == &box);
    return frame_available;
}
// The test volume uses the identity frame.
void matrix4x3_inverse_transform_point(real_matrix4x3 *, const real_point3d *p, real_point3d *out) {
    *out = *p;
}
object_datum *object_get_and_verify_type(long id, long mask) {
    assert(id == 7 && mask == NONE);
    return &unit;
}

#include "decisions.inc"

static void start_request(int state) {
    request = {state, 0, 0, 0, -1};
    unit = {0.25f, 12, {}};
    cinematic = lost = false;
    safe = true;
    tick = queries = resets = saves = messages = records = 0;
}

static void checkpoints() {
    start_request(1);
    for (tick = 0; tick < 22; ++tick) {
        game_save_update();
        assert(!saves && unit.body_vitality == 0.25f);
    }
    assert(queries == 2 && request.safe_count == 2);
    game_save_update();
    assert(queries == 3 && request.state == 0 && request.last_save_time == 22);
    assert(saves == 1 && records == 1 && messages == 1 && resets == 0);
    assert(unit.body_vitality == 1 && unit.body_stun_ticks == 0);

    start_request(1);
    game_save_update();
    safe = false;
    for (tick = 1; tick <= 11; ++tick) game_save_update();
    assert(queries == 2 && request.safe_count == 0);
    cinematic = true;
    tick = 240;
    game_save_update();
    assert(request.state == 1 && !saves);
    cinematic = false;
    game_save_update();
    assert(request.state == 0 && !saves && !records);

    start_request(2);
    tick = 240;
    safe = false;
    game_save_update();
    assert(request.state == 2 && !saves);
    start_request(3);
    lost = true;
    game_save_update();
    assert(request.state == 0 && !saves && unit.body_vitality == 0.25f);
    start_request(3);
    unit.body_vitality = 1;
    game_save_update();
    assert(saves == 1 && unit.body_stun_ticks == 12);

    start_request(4);
    cinematic = true;
    game_save_update();
    assert(saves == 1 && records == 1 && resets == 1 && !queries);
    assert(unit.body_vitality == 0.25f && unit.body_stun_ticks == 12);
}

static void boundaries() {
    unit.bounding_center = {1, 1, 1};
    assert(!scenario_trigger_volume_test_object(0, 7));
    frame_available = true;
    assert(!scenario_trigger_volume_test_object(0, NONE));
    assert(scenario_trigger_volume_test_object(0, 7));
    for (auto face : {real_point3d{0,1,1}, real_point3d{2,1,1}, real_point3d{1,0,1},
                      real_point3d{1,3,1}, real_point3d{1,1,0}, real_point3d{1,1,4}}) {
        unit.bounding_center = face;
        assert(!scenario_trigger_volume_test_object(0, 7));
    }
    unit.bounding_center = {std::nextafter(2.0f, 0.0f), 1, 1};
    assert(scenario_trigger_volume_test_object(0, 7));
}

int main() {
    checkpoints();
    boundaries();
    std::puts("Save timing, health, cinematic skip and trigger boundaries passed");
}
