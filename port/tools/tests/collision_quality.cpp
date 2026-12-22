// Use the original enums, input and quality records with small object/tag stubs.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#ifndef _MSC_VER
#define __forceinline inline
#endif
using phys_bool = bool;
struct object_datum { int damage_flags, definition_index; } object;
struct s_object_header { object_datum *datum; long object_type; } header{&object, 0};
struct s_game_options { int game_mode, game_tick_rate; };
struct game_globals_storage { s_game_options options; } game{{1, 30}}, *game_globals = &game;
struct game_time_globals_definition {
    short ticks_per_second;
    float tick_length, rate_scale, rate_scale_timer, rate_scale_duration, rate_scale_initial, rate_scale_final;
    bool initialized;
} time_data{}, *game_time_globals = &time_data;
struct vehicle_definition { int flags; } vehicle;
s_object_header *object_header_get(long) { return &header; }
vehicle_definition *tag_get(int, long) { return &vehicle; }
float phys_dispatcher_fabs(float value) { return std::fabs(value); }

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

static bool near(float a, float b) { return std::fabs(a - b) < 1e-7f; }

static void body_types() {
    auto check = [](int type, int motion, int group, long expected, float threshold) {
        header.object_type = type;
        long quality = -1;
        float speed = -1;
        havok_component_compute_deactivation_params(0, &quality, &speed, motion, group, 0.1f);
        assert(quality == expected && near(speed, threshold));
    };
    check(0, 6, 0, PHYS_COLLIDER_QUALITY_INVALID, 0.04f);
    check(0, 7, 0, PHYS_COLLIDER_QUALITY_INVALID, 0.04f);
    check(0, 4, 17, PHYS_COLLIDER_QUALITY_CHARACTER, 0.02f);
    object.damage_flags = 4;
    check(0, 4, 17, PHYS_COLLIDER_QUALITY_CRITICAL, 0.1f);
    object.damage_flags = 0;
    check(1, 4, 0, PHYS_COLLIDER_QUALITY_CRITICAL, 0.1f);
    vehicle.flags = 1 << 11;
    check(1, 4, 0, PHYS_COLLIDER_QUALITY_CRITICAL, 0.025f);
    check(2, 4, 17, PHYS_COLLIDER_QUALITY_CRITICAL, 0.1f);
    check(4, 4, 17, PHYS_COLLIDER_QUALITY_DEBRIS, 0.1f);
    check(4, 4, 18, PHYS_COLLIDER_QUALITY_DEBRIS, 0.1f);
    game.options.game_mode = 2;
    check(4, 4, 18, PHYS_COLLIDER_QUALITY_DEBRIS, 0.04f);
}

static phys_dispatcher pairs(bool continuous, int hz) {
    using D = phys_dispatcher;
    D dispatcher{};
    D::quality_init_info input{};
    input.m_min_dt = 1.0f / hz;
    input.m_max_lin_vel = 120.0f;
    input.m_collision_tolerance = 0.02f;
    input.m_gravity_len = 9.81f;
    input.m_ccd_enabled = continuous;
    input.m_neg_manifold_sweeps = input.m_neg_tol_non4d_contacts = true;
    input.m_default_constraint_priority = 1;
    input.m_toi_constraint_priority = 2;
    input.m_toi_higher_priority = 3;
    input.m_toi_forced_priority = 4;
    dispatcher.init_collision_quality(input);

    const int order[] = {PHYS_COLLIDER_QUALITY_FIXED, PHYS_COLLIDER_QUALITY_KEYFRAMED,
        PHYS_COLLIDER_QUALITY_KEYFRAMED_REPORTING, PHYS_COLLIDER_QUALITY_DEBRIS,
        PHYS_COLLIDER_QUALITY_MOVING, PHYS_COLLIDER_QUALITY_CRITICAL,
        PHYS_COLLIDER_QUALITY_BULLET, PHYS_COLLIDER_QUALITY_CHARACTER};
    const char *expected[] = {"IITDHFHG", "IITDTTTC", "TTTDTTTC", "DDDDDDTD",
                              "HTTDDTTT", "FTTDTTTC", "HTTTTTTT", "GCCDTCTT"};
    const char *keys = "IDTHF-CG";
    for (int i = 0; i < 8; ++i) {
        for (int j = 0; j < 8; ++j) {
            int q = dispatcher.m_quality_table[order[i]][order[j]];
            assert(q == dispatcher.m_quality_table[order[j]][order[i]]);
            assert(q >= 0 && q < 8 && keys[q] == expected[i][j]);
            if (q != D::COLLIDE_QUALITY_INVALID)
                assert(dispatcher.m_quality_info[q].m_use_ccd == (continuous && q != D::COLLIDE_QUALITY_DISCRETE));
        }
    }
    const auto &discrete = dispatcher.m_quality_info[D::COLLIDE_QUALITY_DISCRETE];
    float scale = 9.81f / (hz * hz);
    assert(near(discrete.m_create_contact, -0.5f * scale));
    assert(near(discrete.m_manifold_sweep_dist, -scale));
    assert(near(discrete.m_keep_contact, input.m_collision_tolerance));
    const auto &character = dispatcher.m_quality_info[D::COLLIDE_QUALITY_CHARACTER];
    const auto &forced = dispatcher.m_quality_info[D::COLLIDE_QUALITY_CHARACTER_FORCED];
    assert(near(character.m_create_contact, input.m_collision_tolerance));
    assert(near(forced.m_manifold_sweep_dist, input.m_collision_tolerance));
    assert(character.m_constraint_priority == (continuous ? 3 : 1));
    assert(forced.m_constraint_priority == (continuous ? 4 : 1));
    return dispatcher;
}

static void cached_world() {
    // Keep the global cache between two synthetic world initializations. Registration
    // and debug cleanup are inert here. The quality initializer and copies are real.
    game.options.game_mode = 1;
    game_time_initialize_for_new_map();
    assert(time_data.ticks_per_second == 30 && near(time_data.tick_length, 1.0f / 30));
    auto first = pairs(true, time_data.ticks_per_second);
    havok_initialize_collision_dispatcher(&first);
    game_time_set_rate_scale(1.0f, 0.5f, 0);
    assert(time_data.ticks_per_second == 60 && near(time_data.tick_length, 1.0f / 60));
    assert(near(first.m_expected_min_psi_dt, 1.0f / 30));
    auto second = pairs(true, time_data.ticks_per_second);
    constexpr int discrete = phys_dispatcher::COLLIDE_QUALITY_DISCRETE;
    float initial = first.m_quality_info[discrete].m_create_contact;
    assert(near(initial, 4 * second.m_quality_info[discrete].m_create_contact));
    havok_initialize_collision_dispatcher(&second);
    assert(near(second.m_expected_min_psi_dt, 1.0f / 30));
    assert(near(second.m_quality_info[discrete].m_create_contact, initial));
    g_havok_monitor_globals = {};
    auto fresh = pairs(true, time_data.ticks_per_second);
    havok_initialize_collision_dispatcher(&fresh);
    assert(near(fresh.m_expected_min_psi_dt, 1.0f / 60));
    assert(near(fresh.m_quality_info[discrete].m_create_contact, initial / 4));
    game_time_set_rate_scale(0.01f, 8.0f, 2.0f);
    assert(near(time_data.rate_scale_initial, 0.2f) && near(time_data.rate_scale_final, 5.0f));
    assert(time_data.ticks_per_second == 150);
    game_time_set_rate_scale(1.0f, 0.7f, 0);
    assert(time_data.ticks_per_second == 43 && near(time_data.rate_scale, 30.0f / 43));
    // A zero-duration request applies now but does not cancel an existing ramp.
    assert(time_data.rate_scale_duration == 2.0f && time_data.rate_scale_final == 5.0f);
}

int main() {
    body_types();
    for (int hz : {30, 60}) {
        pairs(true, hz);
        pairs(false, hz);
    }
    cached_world();
    std::puts("Body classes, 64 pairs at 30/60 Hz with CCD on/off, script rate changes and cache reuse passed");
}
