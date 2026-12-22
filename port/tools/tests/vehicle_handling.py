"""Drive the jeep and tank updates with supplied wheel contacts and forces."""

from source_fixture import ROOT, run_cli

FUNCTIONS = {
    "objectslibxbox/vehicle_utilities.cpp": (
        "vehicle_compute_throttle1d", "c_vehicle_stop_counter::update",
        "c_vehicle_stop_counter::calculate_fraction", "c_vehicle_braking_counter::update",
        "c_vehicle_braking_counter::is_braking",
    ),
    "objectslibxbox/vehicle_engine.cpp": (
        "vehicle_get_torque_from_torque_curve_definition", "vehicle_engine_get_desired_gear",
        "vehicle_get_gear_ratio", "vehicle_engine_get_torque", "vehicle_engine_shift",
        "vehicle_engine_update",
    ),
    "blamlibxbox/havok_vehicle_physics.cpp": (
        "havok_vehicle_physics_damping_scale", "havok_vehicle_physics_subtract_mover_velocity",
        "havok_vehicle_physics_limit3d", "havok_vehicle_physics_update",
    ),
    "objectslibxbox/vehicle_type_human_jeep.cpp": (
        "human_jeep_gear_ratio", "human_jeep_wheel_ground_speed", "human_jeep_normalize3d",
        "c_vehicle_type_human_jeep::update_physics",
    ),
    "objectslibxbox/vehicle_type_human_tank.cpp": (
        "human_tank_get_gear_ratio", "human_tank_engine_get_wheel_ground_speed",
        "c_vehicle_type_human_tank::compute_tread_speeds", "human_tank_engine_post_physics_update",
        "c_vehicle_type_human_tank::update_physics",
    ),
}


def fragment(path, first, after):
    text = (ROOT / path).read_text(encoding="utf-8")
    start = text.index(first)
    return text[start:text.index(after, start)]


if __name__ == "__main__":
    # Keep the engine records, but use host pointers for the fixture's tag blocks.
    records = fragment("include/units/vehicle_engine.h", "struct s_toruqe", "// Functions defined")
    constants = fragment("tu/objectslibxbox/vehicle_engine.cpp", "enum\n{", "static __forceinline float fade_elapsed")
    constants += fragment("tu/objectslibxbox/vehicle_engine.cpp", "#define real_abs", "float vehicle_get_torque")
    constants += fragment("tu/blamlibxbox/havok_vehicle_physics.cpp", "static const float k_havok_vehicle_physics_linear_damping",
                          "static __forceinline float havok_vehicle_physics_damping_scale")
    stubs = (ROOT / "port/tools/tests/vehicle_stubs.h").read_text(encoding="utf-8")
    run_cli("vehicle_handling.cpp", FUNCTIONS, records + constants + stubs + "\n", description=__doc__)
