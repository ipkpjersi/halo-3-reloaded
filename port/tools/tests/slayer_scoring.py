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
        "game_engine_get_player_score", "game_engine_player_is_out_of_lives",
        "game_engine_use_final_scores", "game_engine_get_player_place", "game_engine_find_team_place",
        "game_engine_team_activity_valid", "game_team_out_of_range", "team_is_ever_active",
        "game_engine_get_team_place_inline", "game_engine_are_players_tied_place",
        "game_engine_are_teams_tied", "game_engine_are_players_tied",
        "game_engine_score_list_mode", "game_engine_update_score_and_standing",
        "game_engine_choose_winner_index", "game_engine_compare_teams", "game_engine_compare_players",
    ),
    "blamlibxbox/game_engine_scoring.cpp": (
        "game_engine_scoring_get_keys", "game_engine_scoring_has_teams",
        "game_engine_scoring_team_out_of_range", "game_engine_scoring_is_team_ever_active",
        "game_engine_scoring_compare_teams_by_key", "game_engine_scoring_compare_players_by_key",
        "game_engine_scoring_compare_teams_by_key_set", "game_engine_scoring_compare_players_by_key_set",
        "game_engine_scoring_sort_players_compare_function", "game_engine_scoring_sort_teams_compare",
        "game_engine_scoring_compute_player_compound_rank", "game_engine_scoring_compute_team_compound_rank",
        "game_engine_scoring_build_score_list", "game_engine_scoring_get_player_compound_rank",
        "game_engine_scoring_get_team_compound_rank",
    ),
    "interfacelibxbox/gui_screen_scoreboard.cpp": (
        "scoreboard_game_is_finished", "scoreboard_current_game_engine", "scoreboard_statborg_in_range",
        "scoreboard_team_out_of_range", "scoreboard_game_engine_has_teams_inline",
        "scoreboard_team_is_ever_active", "gui_screen_scoreboard_is_starting_up",
        "c_gui_scoreboard_data::scoreboard_sort_proc", "c_gui_scoreboard_data::update_for_scoreboard_mode",
        "c_gui_scoreboard_data::update",
    ),
    "networkinglibxbox/simulation_game_action.cpp": (
        "simulation_game_action_in_range", "simulation_game_action_not_idle",
        "simulation_action_game_statborg_update",
    ),
    "networkinglibxbox/simulation_entity_definition.cpp": (
        "c_entity_update_encode_helper::make_room_for_update",
        "c_entity_update_encode_helper::write_component_header",
        "c_entity_update_encode_helper::finish_component",
    ),
    "networkinglibxbox/simulation_game_statborg.cpp": (
        "c_simulation_game_statborg_entity_definition::entity_update_encode",
        "c_simulation_game_statborg_entity_definition::entity_update_decode",
        "c_simulation_game_statborg_entity_definition::build_updated_state_data",
        "c_simulation_game_statborg_entity_definition::update_game_entity",
    ),
    "blamlibxbox/game_engine_slayer.cpp": (
        "c_slayer_engine::player_assisted_with_kill", "c_slayer_engine::player_killed_player",
    ),
}


def scoreboard_declarations():
    keys = (ROOT / "include/game/game_engine_scoring.h").read_text(encoding="utf-8")
    ranks = (ROOT / "tu/blamlibxbox/game_engine_scoring.cpp").read_text(encoding="utf-8")
    sort = (ROOT / "tu/blamlibxbox/sort.cpp").read_text(encoding="utf-8")
    yield '#include "cseries/long_sort.h"'
    for text, marker, end in (
        (keys, "enum e_game_engine_score_comparison_key", "\n};"),
        (ranks, "struct s_team_comparison\n", "\n};"),
        (ranks, "struct s_player_comparison\n", "\n};"),
        (sort, "template <class T> static __forceinline void shortsort(", "\n}"),
        (sort, "template<> void templated_sort<long>::qsort(", "\n}"),
    ):
        start = text.index(marker)
        yield text[start:text.index(end, start) + len(end)]
    start = ranks.index("const char k_game_engine_scoring_keys_default[]")
    yield ranks[start:ranks.index("#endif", start)]
    yield (HERE / "scoreboard_world.h").read_text(encoding="utf-8")


def declarations():
    slayer = (ROOT / "include/game/game_engine_slayer.h").read_text(encoding="utf-8")
    stat = (ROOT / "tu/blamlibxbox/game_statborg.cpp").read_text(encoding="utf-8")
    types = (ROOT / "include/game/game_statborg_globals.h").read_text(encoding="utf-8")
    entity = (ROOT / "tu/networkinglibxbox/simulation_game_statborg.cpp").read_text(encoding="utf-8")
    state = entity.index("struct s_statborg_entry\n")
    state_end = entity.index("\n};", entity.index("struct s_simulation_game_statborg_state_data", state)) + 3
    start = slayer.index("    short m_score_to_win;")
    return "\n".join((
        "#define SLAYER_SCORING 1", "#define SCORE_LIST 1",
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
        entity[state:state_end],
        (HERE / "slayer_world.h").read_text(encoding="utf-8"),
        *scoreboard_declarations(),
        "",
    ))


if __name__ == "__main__":
    run_cli("slayer_scoring.cpp", FUNCTIONS, declarations(), description=__doc__)
