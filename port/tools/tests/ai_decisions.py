"""Exercise HS placement and objective decisions without loading the game."""

from source_fixture import run

FUNCTIONS = {
    "ailibxbox/ai_script.cpp": ("ai_scripting_place2_internal",),
    "ailibxbox/objectives.cpp": (
        "objective_update",
        "objectives_update",
        "objectives_objective_get_by_name",
        "objectives_objective_task_get_by_name",
        "ai_scripting_set_task",
        "ai_scripting_set_task_condition",
        "objective_task_test_activation",
        "ai_scripting_task_status",
    ),
}


if __name__ == "__main__":
    run("ai_decisions.cpp", FUNCTIONS)
