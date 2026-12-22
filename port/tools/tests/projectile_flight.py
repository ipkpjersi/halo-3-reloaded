"""Exercise the reconstructed projectile path against a tiny synthetic scene."""

from source_fixture import run_cli

FUNCTIONS = {"objectslibxbox/projectiles.cpp": (
    "projectile_object_get_datum", "projectile_flag_test", "projectile_calculate_maximum_damage_distance",
    "projectile_hit_normal_get", "projectile_adjust_for_angular_velocity_change",
    "projectile_new_advance_velocity", "projectile_new", "projectile_definition_find_material_response",
    "projectile_collision_build_fat_test_points", "collision_test_vector_from_points", "projectile_test_collision",
    "projectile_supercombine_object_type", "projectile_supercombine_flags_test",
    "projectile_supercombine_game_is_campaign", "projectile_supercombine_game_is_predicted",
    "projectile_supercombine_damage_owner_get", "projectile_supercombine_set_action",
    "projectile_supercombine_request", "projectile_count_attached_to_object_for_supercombine_recursive",
    "projectile_count_attached_to_object_for_supercombine", "projectile_check_for_supercombine",
    "projectile_attach", "projectile_handle_parent_destroyed", "projectile_effect_damage_owner_get",
    "projectile_object_get_ultimate_parent", "projectile_damage_data_new", "projectile_cause_impact_damage",
    "projectiles_collision_game_get", "projectiles_collision_ultimate_parent", "projectiles_collision_type",
    "projectiles_collision_distributed", "projectiles_collision_authoritative",
    "projectiles_collision_minimum_effect_velocity", "projectiles_collision_material_valid",
    "projectiles_collision_components", "projectiles_collision_reflect", "projectiles_collision_set_vector",
    "projectiles_collision_local_physics_object", "projectiles_collision_apply_velocity_noise",
    "projectile_record_timer_start_condition", "projectiles_collision_set_action", "projectile_collision",
    "projectiles_grenade_scale_vector", "projectiles_detonate_game_is_predicted",
    "projectiles_detonate_game_is_server", "projectiles_detonate_owner_get", "projectile_detonate",
    "projectiles_translate_magnitude3d", "projectiles_translate_tracking_dot",
    "projectiles_translate_lifetime", "projectiles_translate_detonation_timer",
    "projectiles_translate_orientation_cross", "projectiles_translate_set_action",
    "projectiles_translate_target_valid", "projectiles_translate_test_collision",
    "projectiles_translate_is_predicted", "projectile_translate", "projectiles_initial_normalize3d",
    "projectile_initial_update", "projectile_update",
)}


if __name__ == "__main__":
    run_cli("projectile_flight.cpp", FUNCTIONS, description=__doc__)
