"""Check Halo body classification and the Havok pair quality matrix offline."""

import re

from source_fixture import ROOT, run


def declaration(header, name):
    text = (ROOT / "include/phys" / header).read_text(encoding="utf-8")
    matches = re.findall(r"\b(?:enum|struct) " + name + r"\s*\{.*?\n\s*\};", text, re.S)
    if len(matches) != 1:
        raise ValueError(f"Expected one declaration for {name}")
    return matches[0]


if __name__ == "__main__":
    run("collision_quality.cpp", {
        "blamlibxbox/havok_component.cpp": ("havok_component_compute_deactivation_params",),
        "hkcollide/hkCollisionDispatcher.cpp": ("phys_dispatcher::init_collision_quality",),
        "blamlibxbox/havok.cpp": ("havok_initialize_collision_dispatcher",),
        "blamlibxbox/game_time.cpp": ("game_time_initialize_for_new_map", "game_time_set_rate_scale_direct"),
        "blamlibxbox/hs_function.cpp": ("hs_function_pin_real", "game_time_set_rate_scale"),
    }, "\n".join([
        declaration("phys_collide.h", "phys_collider_quality"),
        declaration("phys_collision_quality_info.h", "phys_collision_quality_info"),
        "struct phys_dispatcher {",
        declaration("phys_dispatcher.h", "quality_init_info"),
        declaration("phys_dispatcher.h", "collision_quality"),
        "float m_expected_min_psi_dt, m_expected_max_lin_vel;",
        "phys_collision_quality_info m_quality_info[COLLIDE_QUALITY_CHARACTER_FORCED + 1];",
        "char m_quality_table[PHYS_COLLIDER_QUALITY_MAX][PHYS_COLLIDER_QUALITY_MAX];",
        "void init_collision_quality(quality_init_info &);",
        "void register_alt_shape_type(int, int) {}",
        "void disable_debugging() {}",
        "};",
        "struct monitor {",
        "bool dispatcher_initialized;",
        "unsigned char cached_dispatcher[sizeof(phys_dispatcher)];",
        "} g_havok_monitor_globals{};",
        "void havok_clear_shape_inheritance(phys_dispatcher *) {}",
        "namespace phys_agent_register_util { void register_all_agents(phys_dispatcher *) {} }",
        "enum { PHYS_SHAPE_USER0, PHYS_SHAPE_CONVEX };\n",
    ]))
