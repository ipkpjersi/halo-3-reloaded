"""Check checkpoint decisions and trigger boundaries with synthetic campaign state."""

from source_fixture import run

if __name__ == "__main__":
    run("campaign_decisions.cpp", {
        "blamlibxbox/game_save.cpp": ("game_save_update",),
        "blamlibxbox/scenario_trigger_volumes.cpp": (
            "scenario_trigger_volume_test_point", "scenario_trigger_volume_test_object",
        ),
    })
