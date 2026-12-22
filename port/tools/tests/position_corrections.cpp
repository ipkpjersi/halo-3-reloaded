// Exercise the position selector only. All spatial queries are explicit test inputs.
#include <cassert>
#include <cstdio>
#include "simulation/simulation_game_position_update_types.h"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
enum { _havok_group_biped = 0 };
struct real_point3d { float x, y, z; };
struct real_vector3d { float i, j, k; };
struct real_matrix4x3 { real_point3d position; };
struct unit_datum {
    struct {
        long object_type = 0, parent_object_index = -1, definition_index = 0, havok_component_index = 0;
    } object;
    struct { long last_in_phantom_volume_time = -1; bool death_state = false; } unit;
};
using biped_datum = unit_datum;
struct biped_definition {};
struct phys_capsule_shape {
    int m_type = 7;
    phys_capsule_shape(int, int, float) {}
    float get_convex_radius() const { return 0.5f; }
    int get_vertex(int i) const { return i; }
};
static unit_datum actor;
static struct { float minimum_radius; } g_havok_constants = {0.01f};
static struct { const biped_definition *definition; } global_tag_instances[1];
static struct { long time; float tick_length; } timing = {60, 1.0f / 30.0f};
static struct {
    float position_update_distance, position_update_distance_remote;
    float vehicle_position_update_distance, vehicle_position_update_distance_remote;
} g_network_configuration = {1.5f, 1.25f, 9.0f, 7.5f};

static bool predicted, linked, blocked, dead;
static unit_datum *simulation_game_internal_object_datum(long) { return &actor; }
static unit_datum *object_get_and_verify_type(long, int) { return &actor; }
static long object_get_type(long) { return actor.object.object_type; }
static void object_get_origin(long, real_point3d *p) { *p = {}; }
static void object_get_orientation(long, real_vector3d *, real_vector3d *) {}
static bool object_is_dead_or_dying_biped(long) { return dead; }
static unsigned short *simulation_game_internal_try_interpolation(long) { return nullptr; }
static bool simulation_game_internal_multiplayer_is_selected(unsigned short) { return false; }
static bool simulation_game_internal_is_predicted() { return predicted; }
static bool game_engine_is_object_being_edited(long, long *) { return false; }
static bool player_is_on_local_machine(long) { return false; }
static auto *tls_game_time_globals() { return &timing; }
static float distance_squared3d(const real_point3d *a, const real_point3d *b)
{
    return (a->x - b->x) * (a->x - b->x); // All fixture inputs lie on the x axis.
}
static bool teleporter_are_points_linked(const real_point3d *, const real_point3d *) { return linked; }
static long datum_index_to_absolute_index(long) { return 0; }
static const phys_capsule_shape *simulation_game_internal_character_physics_get_shape(const biped_definition *, int)
{
    static const phys_capsule_shape shape(0, 1, 0.5f);
    return &shape;
}
static void object_get_world_matrix(long, real_matrix4x3 *matrix) { *matrix = {}; }
static bool havok_world_shape_collides(phys_capsule_shape *, long, real_matrix4x3 *, int) { return blocked; }

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

int main()
{
    constexpr auto remote = _simulation_game_position_update_context_authority;
    constexpr auto local = _simulation_game_position_update_context_predicted;
    constexpr auto upstream = _simulation_game_position_update_context_client_prediction;
    constexpr auto none = _simulation_game_position_update_result_none;
    constexpr auto warp = _simulation_game_position_update_result_warp;
    constexpr auto position = _simulation_game_position_update_result_warp_position;
    constexpr auto adjust = _simulation_game_position_update_result_adjust_velocity;
    auto decide = [](e_simulation_game_position_update_context context, float x) {
        const real_point3d point = {x, 0, 0};
        return simulation_evaluate_position_update(0, context, &point, nullptr, nullptr, nullptr, nullptr);
    };

    assert(decide(remote, 0.2f) == adjust);
    assert(decide(remote, 0.201f) == warp);
    assert(decide(upstream, 0.2f) == adjust);
    assert(decide(upstream, 1.25f) == warp);
    assert(decide(upstream, 1.251f) == none);
    blocked = true;
    assert(decide(remote, 0.3f) == adjust);
    blocked = false;
    dead = true;
    assert(decide(remote, 0.8f) == adjust);
    assert(decide(remote, 0.801f) == warp);
    dead = false;

    predicted = true;
    assert(decide(local, 1.5f) == none);
    assert(decide(local, 1.501f) == position);
    linked = true;
    assert(decide(local, 0.05f) == position);
    linked = false;
    actor.unit.last_in_phantom_volume_time = 31;
    assert(decide(local, 3.75f) == none);
    assert(decide(local, 3.751f) == position);
    actor.unit.last_in_phantom_volume_time = 30;
    assert(decide(local, 1.501f) == position);
    actor.object.object_type = 1;
    assert(decide(local, 9.01f) == warp);
    actor.object.parent_object_index = 1;
    assert(decide(local, 20) == none);
    std::puts("Position selector thresholds, phantom history, obstruction, teleporter and parenting passed");
}
