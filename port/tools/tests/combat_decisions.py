"""Run three combat decisions from the checkout with CPU-only inputs."""

from source_fixture import run_cli

if __name__ == "__main__":
    run_cli("combat_decisions.cpp", {
        "objectslibxbox/weapons.cpp": ("weapon_barrel_can_fire",),
        "objectslibxbox/projectiles.cpp": ("projectile_aim_linear",),
        "objectslibxbox/damage.cpp": ("damage_get_object_scale",),
    }, description=__doc__)
