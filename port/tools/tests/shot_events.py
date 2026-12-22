"""Run fire reporting, queue admission, replay and presentation in memory."""

from source_fixture import HERE, ROOT, run_cli

FUNCTIONS = {
    "networkinglibxbox/simulation_game_events.cpp": (
        "simulation_event_generate", "simulation_event_generate_for_simulation_queue",
    ),
    "networkinglibxbox/simulation_game_action.cpp": (
        "simulation_game_action_is_distributed_inline", "simulation_game_action_is_authoritative",
        "simulation_query_predictive_control", "simulation_query_local_predictive_control",
        "simulation_query_predictive_event", "simulation_game_action_in_range",
        "simulation_game_action_fire_is_predicted", "simulation_game_action_fire_node_space",
        "simulation_action_weapon_fire",
    ),
    "networkinglibxbox/simulation_game_weapons.cpp": (
        "c_simulation_weapon_fire_event_definition::prepare_event_data_for_gameworld",
        "c_simulation_weapon_fire_event_definition::apply_game_event",
    ),
    "networkinglibxbox/simulation_game_projectiles.cpp": (
        "c_simulation_projectile_impact_effect_event_definition::apply_game_event",
        "c_simulation_projectile_object_impact_effect_event_definition::apply_game_event",
    ),
}


def records():
    folder = ROOT / "include/simulation/game_interface"
    result = []
    for unit, first, after in (
        ("weapons", "weapon_fire_impact_target", "weapon_creation_data"),
        ("projectiles", "projectile_impact_effect_event_data", "projectile_creation_data"),
    ):
        text = (folder / f"simulation_game_{unit}.h").read_text(encoding="utf-8")
        result.append(text[text.index("struct s_simulation_" + first + "\n"):
                           text.index("struct s_simulation_" + after + "\n")])
    result.append((HERE / "shot_event_world.h").read_text(encoding="utf-8"))
    return "\n".join(result) + "\n"


if __name__ == "__main__":
    run_cli("shot_events.cpp", FUNCTIONS, records(), description=__doc__)
