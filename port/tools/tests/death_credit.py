"""Test killer selection and death accounting with synthetic player and unit records."""

from source_fixture import ROOT, run_cli

FUNCTIONS = {
    "blamlibxbox/game_engine_default.cpp": ("c_game_engine::team_is_enemy",),
    "blamlibxbox/game_engine_team.cpp": (
        "game_engine_has_teams", "game_engine_is_team_active", "game_engine_team_is_enemy",
    ),
    "blamlibxbox/game_allegiance.cpp": ("game_team_is_enemy",),
    "objectslibxbox/units.cpp": ("unit_damage_flag_test", "unit_record_damage"),
    "blamlibxbox/game_engine_notifications.cpp": (
        "notifications_game_is_predicted", "notifications_kill_player_get", "notifications_kill_object_get",
        "notifications_kill_event_effect", "notifications_kill_inventory_weapon", "notifications_kill_elapsed",
        "notifications_kill_seconds_to_ticks_round", "notifications_kill_use_shared_life",
        "notifications_kill_apply_penalties", "game_engine_notify_player_killed",
    ),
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
    results = (ROOT / "tu/blamlibxbox/game_results.cpp").read_text(encoding="utf-8")
    table = results.index("const e_game_results_damage_type_description g_game_results_damage_type_descriptions[61]")
    notice = (ROOT / "tu/blamlibxbox/game_engine_notifications.cpp").read_text(encoding="utf-8")
    constants = notice.index("static const float k_kill_notification_rounding")
    return "\n".join((
        results[table:results.index("\n};", table) + 3],
        notice[constants:notice.index("\n#endif", constants) + 7],
        seat[start:seat.index("\n};", start) + 3],
        score[score.index("struct s_player_statborg_statistics\n"):score.index("class c_game_statborg\n")],
        (ROOT / "port/tools/tests/death_world.h").read_text(encoding="utf-8"),
        (ROOT / "port/tools/tests/death_notice.h").read_text(encoding="utf-8"),
        "",
    ))


if __name__ == "__main__":
    run_cli("death_credit.cpp", FUNCTIONS, declarations(), description=__doc__)
