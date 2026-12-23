"""Run the recovered source bodies serially with small CPU stand-ins."""

from pathlib import Path
import re
import sys

from source_fixture import ROOT, run

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import record_index as records  # noqa: E402


GROUPS = {
    "record_world": ("binkacd", "blam_zlib_memory", "geometry", "physics_models", "scenario_geometry",
                     "scenario_map_variant_utilities", "sound_xaudio_xenon_voice_manager",
                     "string_ids", "weapon_definitions"),
    "record_draw": ("xenon_d3d_library", "rasterizer_primitives", "rasterizer_stipple"),
    "record_network": ("network_session_manager", "network_session_parameters_game_variant",
                       "network_storage_files"),
}

NETWORK = {
    "networkinglibxbox/simulation_campaign_state.cpp": ("relay_flags", "campaign_state_simulation_is"),
    "networkinglibxbox/simulation_netstats.cpp": ("simulation_netstats_input_poll", "simulation_netstats_input_submit"),
}


def main():
    if set(sys.argv[1:]) - GROUPS.keys():
        raise SystemExit("Expected a group from " + ", ".join(GROUPS))
    paths = set(records.src.units(ROOT)) - {a.path for a in records.src.annotations() if a.status == "named"}
    files = {Path(p).stem: p for p in set(records.headers(paths).values())}
    if sorted(files) != sorted(name for group in GROUPS.values() for name in group):
        raise ValueError("Fixture inventory differs from record map")
    for group, names in GROUPS.items():
        if sys.argv[1:] and group not in sys.argv[1:]:
            continue
        chunks = []
        for name in names:
            path = files[name]
            body = (ROOT / path).read_text(encoding="utf8")
            body = re.sub(r"^#include [^\n]+", "", body, flags=re.M)
            chunks.append(f'#line 1 "{path}"\n{body}\n')
        if group == "record_network":
            path = "tu/networkinglibxbox/online_session_search_xenon.cpp"
            text = (ROOT / path).read_text(encoding="utf8")
            start = text.index("static __forceinline long online_session_search_xenon_get_context_by_id")
            stop = text.index("\n}", text.index("bool online_session_build_search_result_from_results_buffer(", start))
            chunks.append(text[start:stop + 2] + "\n")
        run(group + ".cpp", NETWORK if group == "record_network" else {}, "".join(chunks))


if __name__ == "__main__":
    main()
