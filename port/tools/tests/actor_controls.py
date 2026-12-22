"""Check the AI-to-unit control handoff, slot timing and pose fallback offline."""

from source_fixture import run

FUNCTIONS = {
    "networkinglibxbox/simulation_world.cpp": (
        "c_simulation_world::create_actor",
        "c_simulation_world::distributed_authority_dispatch_actor_control",
    ),
    "ailibxbox/actors.cpp": ("actor_unit_control",),
    "networkinglibxbox/simulation_game_interface.cpp": ("simulation_game_reconstruct_simulated_control",),
    "networkinglibxbox/simulation_actors.cpp": ("c_simulation_actor::generate_control",),
    "networkinglibxbox/simulation_campaign_state.cpp": ("simulation_campaign_state_apply_pose",),
}

if __name__ == "__main__":
    run("actor_controls.cpp", FUNCTIONS)
