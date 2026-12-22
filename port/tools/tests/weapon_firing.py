"""Exercise the checkout's weapon update and firing path in a small fake world."""

from source_fixture import HERE, ROOT, run_cli

FUNCTIONS = {
    "objectslibxbox/units.cpp": ("units_weapon_update_positive", "units_weapon_update_can_interrupt_reload"),
    "objectslibxbox/weapons.cpp": (
        "weapons_state_change_allowed", "weapons_is_stowed", "weapons_unit_is_dual_wielding",
        "weapon_set_state", "weapon_handle_primary_frame_event", "weapon_handle_state_finished",
        "weapon_owner_autoaimed_on_lockable_target", "weapon_tracked_on_something_trackable",
        "weapon_should_set_targeting_data", "weapon_is_charged_plasma_pistol",
        "weapons_aim_assist_targeting_is_valid_for_plasma_pistol_lock",
        "weapon_get_projectile_owner_unit_index", "weapon_owner_update",
        "game_simulation_predicted", "weapon_set_state_update_timer", "weapon_age",
        "weapon_get_rounds_inventory", "weapon_take_inventory_rounds", "weapon_magazine_update_reload",
        "weapon_try_and_get_magazine_value", "weapon_reloading",
        "weapons_magazine_message", "weapon_magazine_set_state", "weapon_reset",
        "weapons_magazine_state_compatible", "weapons_weapon_can_start_reload",
        "weapon_magazine_start_or_continue_reload", "weapon_magazine_start_chamber",
        "unit_current_weapon_object_get", "weapons_reload_is_distributed", "weapons_reload_is_local",
        "weapons_reload_get_weapon", "weapon_submit_reload_action", "weapons_owner_submit_reload_action",
        "weapons_bcf0_firing_duration", "weapons_bcf0_barrel_is_recovering", "weapon_barrel_is_ready_to_fire",
        "weapon_get_age", "weapon_has_infinite_ammo", "weapon_trigger_determine_analog_autofire_behavior",
        "weapon_barrel_set_fire_bit", "weapon_barrel_clear_empty_click_bit",
        "weapon_trigger_can_begin_charging", "weapon_trigger_get_charged_fraction",
        "weapons_trigger_set_state", "weapons_trigger_idle", "weapon_trigger_recover",
        "weapon_trigger_begin_charging", "weapon_trigger_fully_charged", "weapon_trigger_release_charge",
        "weapons_update_trigger_overcharged", "weapon_trigger_begin_tracking",
        "weapon_trigger_begin_locking", "weapon_trigger_begin_locked",
        "weapons_can_fire_barrel_get", "weapons_barrel_is_recovering",
        "weapons_can_fire_barrel_definition_get", "weapons_can_fire_unit_is_boosting",
        "weapons_can_fire_magazine_get", "weapons_can_fire_trigger_get",
        "weapons_message_get_magazine", "weapon_magazine_finish_reload", "weapon_barrel_can_fire", "weapons_barrel_is_busy",
        "weapon_interrupt_reload", "weapon_interrupt_reload_and_clear_timer", "weapon_magazine_update",
        "weapon_barrel_can_fire_this_tick", "weapon_barrel_recover", "weapon_barrel_idle",
        "weapons_inl_seconds_to_ticks", "weapon_barrel_finish_recover", "weapon_barrel_check_for_reload",
        "weapon_barrel_add_fire_error", "weapons_fire_magazine_get", "weapon_barrel_fire",
        "weapon_update", "projectile_distribute", "weapon_barrel_get_marker_name",
        "weapons_create_game_is_distributed", "weapons_create_dot_jk",
        "weapons_create_projection_jk", "weapons_create_projection_scale",
        "weapons_create_perpendicular3d", "weapons_create_normalize3d",
        "weapons_create_rotation_cross_j", "weapons_create_rotate_vector", "weapons_create_rotate_error",
        "weapons_create_fire_event_value", "weapons_create_vehicle_inherits_parent", "weapons_create_mark_result",
        "weapon_barrel_create_projectiles", "weapon_fire_barrels", "weapons_fire_barrels",
    ),
}


def declarations():
    # Keep byte-sized counters and signedness in sync with the actual runtime records.
    types = (ROOT / "include/ai/weapon_datum_types.h").read_text(encoding="utf-8")
    records = types[types.index("struct s_weapon_magazine"):types.index("struct s_weapon_first_person_emulation")]
    fire = (ROOT / "include/items/weapon_fire_types.h").read_text(encoding="utf-8")
    records += fire[fire.index("struct s_predicted_weapon_fire_data"):fire.index("#endif")]
    world = (HERE / "weapon_world.h").as_posix()
    return records + f'#include "{world}"\n'


if __name__ == "__main__":
    run_cli("weapon_firing.cpp", FUNCTIONS, declarations(), description=__doc__)
