"""Test killer selection and death accounting with synthetic player and unit records."""

from source_fixture import ROOT, run_cli

FUNCTIONS = {
    "blamlibxbox/game_engine_default.cpp": ("c_game_engine::team_is_enemy",),
    "blamlibxbox/game_engine_team.cpp": ("game_engine_has_teams", "game_engine_team_is_enemy"),
    "blamlibxbox/game_allegiance.cpp": ("game_team_is_enemy",),
    "objectslibxbox/units.cpp": ("unit_damage_flag_test", "unit_record_damage"),
    "blamlibxbox/game_statborg.cpp": (
        "game_statborg_scoring_leaders_make_dirty", "c_game_statborg::record_player_kill",
        "c_game_statborg::record_player_death", "statborg_datum_try_and_get",
        "game_statborg_player_index_from_unit_index", "statborg_object_get_ultimate_parent",
        "c_game_statborg::record_kill",
    ),
}


def declarations():
    headers = ROOT / "include"
    score = (headers / "game/game_engine_scoring_globals.h").read_text(encoding="utf-8")
    seat = (headers / "units/unit_seat.h").read_text(encoding="utf-8")
    start = seat.index("struct s_unit_damage_record {")
    return "\n".join((
        seat[start:seat.index("\n};", start) + 3],
        score[score.index("struct s_player_statborg_statistics\n"):score.index("class c_game_statborg\n")],
        (ROOT / "port/tools/tests/death_world.h").read_text(encoding="utf-8"),
        "",
    ))


if __name__ == "__main__":
    run_cli("death_credit.cpp", FUNCTIONS, declarations(), description=__doc__)
