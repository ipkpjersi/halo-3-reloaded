"""Probe the collision damage request, attribution and melee movement boundaries."""

import re

from source_fixture import ROOT, run_cli

FUNCTIONS = {
    "blamlibxbox/havok_component.cpp": ("c_havok_component::calculate_impulse",),
    "objectslibxbox/units.cpp": ("unit_compute_boost_fraction",),
    "objectslibxbox/damage.cpp": ("damage_compute_amount",),
    "objectslibxbox/damage_owner.cpp": (
        "try_get_vehicle_auto_control_damage_owner", "damage_owner_get_object_owner",
        "damage_compute_damage_owner_from_object_index",
    ),
    "blamlibxbox/havok_collision_damage.cpp": (
        "havok_collision_damage_collision_damage_definition_get",
        "havok_collision_damage_test_biped_state", "havok_collision_damage_can_damage_objects",
        "havok_collision_damage_biped_is_sentinel_mode", "havok_collision_damage_biped_is_melee",
        "havok_collision_damage_object_can_take_damage", "havok_collision_damage_test_physics_flag",
        "havok_collision_damage_magnitude_squared3d", "havok_collision_damage_index_is_valid",
        "havok_collision_damage_object_is_type", "havok_collision_damage_objects_are_allies",
        "havok_collision_damage_calculate_multiplier", "havok_collision_damage_apply_impact_damage",
        "havok_collision_damage_compute_multiplier", "havok_collision_damage_apply_absolute_damage",
        "havok_collision_damage_collect_objects", "havok_collision_damage_apply_impact_to_hierarchy",
    ),
    "blamlibxbox/character_physics_mode_melee.cpp": (
        "character_physics_mode_melee_velocity_magnitude", "character_physics_mode_melee_velocity_offset",
        "character_physics_mode_melee_clamp_velocity", "character_physics_mode_melee_compute_rate",
        "character_physics_mode_melee_maximum_real", "character_physics_mode_melee_predict_ticks",
    ),
}

if __name__ == "__main__":
    constants = []
    for file in FUNCTIONS:
        code = (ROOT / "tu" / file).read_text(encoding="utf-8")
        constants.extend(re.findall(
            r"^(?:static )?const (?:real|float) (?:k_havok_collision_damage_(?:scale|full_damage_bonus|"
            r"slow_speed|death_acceleration)|k_melee_rate_scale|character_physics_mode_melee_vertical_tolerance) = [^;]+;",
            code, re.M))
    if len(constants) != 6:
        raise ValueError("Check collision and melee constants")
    run_cli("impact_decisions.cpp", FUNCTIONS, "\n".join(constants) + "\n", description=__doc__)
