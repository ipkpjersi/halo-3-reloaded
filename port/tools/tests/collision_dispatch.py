"""Exercise the convex and sphere/triangle registrations in their source order."""

from source_fixture import ROOT, run

FUNCTIONS = {
    "hkcollide/hkCollisionDispatcher.cpp": (
        "phys_dispatcher::register_agent_internal",
        "phys_dispatcher::register_collision_agent",
        "phys_dispatcher::register_narrow_agent",
    ),
    "hkcollide/hkSphereTriangleAgent.cpp": ("phys_sphere_triangle_agent::register_agent",),
    "hkinternal/hkPredGskAgent3.cpp": ("init_agent_funcs", "register_narrow_agent"),
    "hkinternal/hkAgentNnMachine.cpp": ("phys_pair_agent_get_type",),
}


if __name__ == "__main__":
    # Complete the mock dispatcher's declaration with the actual table readers.
    text = (ROOT / "include/phys/phys_dispatcher.h").read_text(encoding="utf-8")
    start = text.index("__forceinline phys_narrow_agent::narrow_agent_symmetry get_narrow_agent_symmetric(")
    end = text.index("}", text.index("phys_bool is_pair_flipped(", start)) + 1
    run("collision_dispatch.cpp", FUNCTIONS, text[start:end] + "\n};\n")
