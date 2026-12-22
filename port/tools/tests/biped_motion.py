"""Run selected biped motor decisions against small CPU-only fixtures using Clang."""

from source_fixture import run

FUNCTIONS = {
    "objectslibxbox/biped_ground_motor_program.cpp": ("biped_ground_can_fall", "biped_ground_move"),
    "objectslibxbox/biped_airborne_motor_program.cpp": ("biped_airborne_physics_move", "biped_airborne_move"),
    "blamlibxbox/character_physics_mode_ground.cpp": ("character_physics_mode_ground_clamp_velocity_change",),
    "objectslibxbox/bipeds.cpp": ("biped_should_remain_active",),
    "blamlibxbox/havok.cpp": ("havok_object_set_velocities",),
    "objectslibxbox/motor_system_biped.cpp": ("motor_system_biped_set_desired_velocities",),
    "objectslibxbox/objects.cpp": ("objects_havok_controlling_body", "object_get_velocities"),
}


if __name__ == "__main__":
    run("biped_motion.cpp", FUNCTIONS)
    run("position_corrections.cpp", {
        "networkinglibxbox/simulation_game_internal.cpp": ("simulation_evaluate_position_update",),
    })
