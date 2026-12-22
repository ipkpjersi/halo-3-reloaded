"""Exercise kill attribution through Slayer scoring, team points and score updates."""

from source_fixture import HERE, ROOT, run_cli
import death_credit

FUNCTIONS = {
    **death_credit.FUNCTIONS,
    "blamlibxbox/game_engine_slayer_traits.cpp": ("c_game_engine_slayer_variant::initialize",),
    "blamlibxbox/game_statborg.cpp": (
        "c_game_statborg::adjust_player_stat", "c_game_statborg::adjust_team_stat",
        "c_game_statborg::stats_reset_for_round_switch", "game_statborg_game_has_teams", "c_game_statborg::build_statborg_update",
        "apply_game_statborg_current_game_engine", "c_game_statborg::apply_statborg_update",
        *death_credit.FUNCTIONS["blamlibxbox/game_statborg.cpp"],
    ),
    "blamlibxbox/game_engine_default.cpp": (
        "c_game_engine::team_is_enemy", "c_game_engine::recompute_team_score",
    ),
    "blamlibxbox/game_engine.cpp": (
        "game_engine_adjust_team_score", "game_engine_adjust_player_score",
        "game_engine_adjust_team_score_for_composition", "game_engine_get_scores_player_score",
        "game_engine_get_player_score",
    ),
    "networkinglibxbox/simulation_game_statborg.cpp": (
        "c_simulation_game_statborg_entity_definition::build_updated_state_data",
        "c_simulation_game_statborg_entity_definition::update_game_entity",
    ),
    "blamlibxbox/game_engine_slayer.cpp": (
        "c_slayer_engine::player_assisted_with_kill", "c_slayer_engine::player_killed_player",
    ),
}


def declarations():
    slayer = (ROOT / "include/game/game_engine_slayer.h").read_text(encoding="utf-8")
    stat = (ROOT / "tu/blamlibxbox/game_statborg.cpp").read_text(encoding="utf-8")
    types = (ROOT / "include/game/game_statborg_globals.h").read_text(encoding="utf-8")
    start = slayer.index("    short m_score_to_win;")
    return "\n".join((
        "#define SLAYER_SCORING 1",
        '#pragma clang diagnostic ignored "-Wunused-parameter"',  # size and include_inactive in TU bodies
        death_credit.declarations(),
        *(line for line in types.splitlines() if line.startswith("struct s_statborg_update")),
        "static __forceinline void *apply_game_statborg_current_game_engine();",
        *(line for line in stat.splitlines() if line.startswith("struct s_apply_stat")
          or line.startswith("static __forceinline bool apply_game_has_teams(")),
        "struct c_game_engine_base_variant { void initialize() {} };",
        "struct c_player_traits {};",
        "struct c_game_engine_slayer_variant : c_game_engine_base_variant {",
        "    void initialize();",
        "    char get_assist_points() const { return m_assist_points; }",
        slayer[start:slayer.index("\n};", start) + 3],
        (HERE / "slayer_world.h").read_text(encoding="utf-8"),
        "",
    ))


if __name__ == "__main__":
    run_cli("slayer_scoring.cpp", FUNCTIONS, declarations(), description=__doc__)
