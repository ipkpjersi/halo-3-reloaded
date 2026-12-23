"""Follow a synthetic damage request through player traits, vitality and recovery."""

import argparse

from source_fixture import ROOT, run, source

FUNCTIONS = {
    "blamlibxbox/sort.cpp": ("bsearch_elements",),
    "blamlibxbox/game_engine_player_traits.cpp": (
        "c_player_trait_shield_vitality::get_damage_resistance_percentage",
        "c_player_trait_shield_vitality::get_shield_recharge_rate_percentage",
        "c_player_trait_weapons::get_damage_modifier_percentage",
    ),
    "blamlibxbox/game_engine.cpp": (
        "get_current_entry", "game_engine_statborg_in_range", "game_engine_running", "game_engine_get_statborg",
    ),
    "blamlibxbox/game_engine_default.cpp": ("c_game_engine::team_is_enemy",),
    "blamlibxbox/game_engine_infection.cpp": ("c_infection_engine::team_is_enemy",),
    "blamlibxbox/game_engine_juggernaut.cpp": (
        "juggernaut_determinism_version", "juggernaut_update_active_player_index",
        "c_juggernaut_engine::team_is_enemy",
    ),
    "blamlibxbox/game_engine_team.cpp": ("game_engine_has_teams", "game_engine_team_is_enemy"),
    "blamlibxbox/game_allegiance.cpp": ("game_team_is_enemy", "game_team_is_ally", "game_team_is_friendly"),
    "blamlibxbox/game_engine_spawn_influencer.cpp": (
        "game_engine_spawn_influencer_multiplayer_get", "game_engine_spawn_influencers_add_ally_bias",
    ),
    "objectslibxbox/damage.cpp": (
        "object_get_damage_info", "find_object_damage_info", "object_initialize_vitality",
        "damage_seat_get_transfer_info", "object_determine_rider_damage_scale",
        "damage_game_skull_is_active_primary", "armor_modifier_bsearch_proc", "damage_armor_table_lookup",
        "object_damage_vitality_pinned", "object_get_maximum_shield_vitality", "object_get_maximum_body_vitality",
        "game_uses_predicted_simulation", "damage_seconds_to_ticks_round", "damage_tick_rate",
        "damage_unit_get_player_index", "damage_compute_amount", "damage_data_new",
        "damage_global_get_material", "damage_vehicles_indestructible_variant", "compute_adjusted_body_damage",
        "damage_section_response_is_valid", "damage_update_section_damage",
        "damage_update_get_owner", "damage_update_get_inherited_owner",
        "object_deplete_shield_internal", "object_kill", "object_set_shield_depleted",
        "damage_object_get_actual_body_vitality",
        "damage_player_is_immune_to_headshot", "apply_body_damage_to_damage_section",
        "object_damage_body", "object_damage_shield", "object_compute_damage_aftermath",
        "damage_game_primary_skull_test", "object_apply_damage_aftermath", "object_cause_damage",
        "object_damage_update_decay", "damage_update_restore_shield", "object_damage_update",
    ),
}

SCRIPT_FUNCTIONS = {
    "objectslibxbox/unit_scripting.cpp": (
        "object_is_damage_locked", "unit_scripting_set_maximum_vitality",
        "unit_scripting_set_current_vitality", "unit_scripting_list_set_maximum_vitality",
        "unit_scripting_list_set_current_vitality",
    ),
    "blamlibxbox/hs_function.cpp": (
        "unit_scripting_set_maximum_vitality_evaluate", "unit_scripting_set_current_vitality_evaluate",
        "units_scripting_set_maximum_vitality_evaluate", "units_scripting_set_current_vitality_evaluate",
    ),
}


def block(path, start, stop):
    text = (ROOT / path).read_text(encoding="utf-8")
    begin = text.index(start)
    return text[begin:text.index(stop, begin)] + "\n"


def declarations():
    # Reuse the actual field aliases and enum values. The stand-ins use native pointers.
    content = block("include/game/player_traits.h", "enum e_damage_resistance", "enum e_recharging_grenades")
    content += block("include/objects/object_types.h", "struct s_damage_owner {", "typedef char obj_types_size_object_id")
    content += block("include/objects/damage_data.h", "struct damage_proximity_object", "typedef char damage_data_size")
    content += block("include/objects/damage_aftermath_types.h", "struct s_damage_aftermath_result_data", "#endif")
    content += block("include/models/model_damage_info.h", "struct s_damage_object_section_state {",
                     "typedef char instantaneous_damage_response_size")
    content += block("tu/blamlibxbox/game_engine_player_traits.cpp", "static const float k_damage_resistance_default",
                     "float c_player_trait_shield_vitality::get_damage_resistance_percentage() const")
    content += block("tu/objectslibxbox/damage.cpp", "static const float damage_shield_max_resistance",
                     "void object_damage_shield(")
    content += (ROOT / "port/tools/tests/vitality_world.h").read_text(encoding="utf-8") + "\n"
    # Preserve both signatures around the common function body.
    content += block("tu/objectslibxbox/objects.cpp", "#if defined(_XBOX) && !defined(__clang__)\n"
                     "inline float c_player_trait_shield_vitality::get_maximum_shield_vitality",
                     "\n}") + "}\n"
    content += "\n\n".join(source(FUNCTIONS))
    content += "\nnamespace script {\n" + (ROOT / "port/tools/tests/vitality_script.h").read_text(encoding="utf-8")
    content += "\n" + "\n\n".join(source(SCRIPT_FUNCTIONS)) + "\n}\n"
    return content


def selected_bodies():
    from source_fixture import selections
    yield from selections(FUNCTIONS)
    yield from selections(SCRIPT_FUNCTIONS)
    unit = "objectslibxbox/objects.cpp"
    symbol = "c_player_trait_shield_vitality::get_maximum_shield_vitality"
    text = (ROOT / "tu" / unit).read_text(encoding="utf-8")
    start = text.index("\nfloat " + symbol + "() const\n#endif") + 1
    yield unit, symbol, text.count("\n", 0, start) + 1, text[start:text.index("\n}", start)+2]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--tsv", action="store_true", help="emit selected cases after all checks pass")
    mode.add_argument("--coverage", action="store_true", help="measure TU function calls and branch outcomes")
    args = parser.parse_args()
    if args.coverage:
        from fixture_coverage import report
        report("vitality.cpp", declarations(), selected_bodies())
    else:
        run("vitality.cpp", {}, declarations() + ("#define VITALITY_TSV 1\n" if args.tsv else ""))
