"""Run small offline tests serially. No maps or game installation needed."""
import argparse
from pathlib import Path
import subprocess
import tempfile

import shot_events
import slayer_scoring
import trigger_score
from source_fixture import HERE, ROOT, compile_fixture, source

DELIVERY = {
    "networkinglibxbox/replication_event_manager_view.cpp": tuple(
        "c_replication_event_manager_view::" + name for name in (
            "build_outgoing_requests", "write_to_packet", "notify_packet_acknowledged",
            "notify_packet_retired", "mark_packet_delivered")),
    "networkinglibxbox/network_connection.cpp": (
        "c_network_connection::handle_sequence_number", "c_network_connection::notify_packet_received"),
}


def prepare_sender(tmp):
    scheduler = (ROOT / "tu/networkinglibxbox/replication_scheduler.cpp").read_text(encoding="utf-8")
    types = (ROOT / "include/networking/replication/replication_types.h").read_text(encoding="utf-8")
    def record(text, name):
        start = text.index("struct " + name + "\n")
        return text[start:text.index("\n};", start)+3]
    (tmp / "requests.inc").write_text(
        record(types, "s_replication_outgoing_request") + "\n" +
        record(scheduler, "s_replication_sort_element"), encoding="utf-8")
    functions = {
        "networkinglibxbox/replication_encoding.cpp": (
            "replication_encoding_entity_index_encode", "predicted_aim_assist_encode"),
        "networkinglibxbox/simulation_game_weapons.cpp": (
            "c_simulation_weapon_fire_event_definition::minimum_required_bits",
            "simulation_game_weapons_write_unit_vector",
            "c_simulation_weapon_fire_event_definition::event_payload_encode"),
        "networkinglibxbox/replication_event_manager_view.cpp": tuple(
            "c_replication_event_manager_view::" + name for name in (
                "has_data_to_transmit", "terminator_required_bits", "build_outgoing_requests",
                "write_to_packet", "write_terminator_to_packet")),
        "networkinglibxbox/replication_scheduler.cpp": (
            "replication_scheduler_sort_compare", "replication_scheduler_sort_swap",
            "replication_scheduler_selection_sort", "replication_scheduler_sort_requests",
            "c_replication_scheduler::register_client", "c_replication_scheduler::has_data_to_transmit",
            "c_replication_scheduler::write_to_packet"),
    }
    (tmp / "sender.inc").write_text("\n".join(source(functions)), encoding="utf-8")


def prepare(stage, tmp):
    if stage == "sender":
        prepare_sender(tmp)
    if stage in ("timing", "sender"):
        return "\n".join(source({
            "networkinglibxbox/network_link.cpp": ("size_round_down", "c_network_link::adjust_packet_size"),
            "networkinglibxbox/network_observer.cpp": (
                "c_network_observer::packet_rate_get_maximum_given_bandwidth_bps",
                "c_network_observer::channel_should_send_packet"),
        }))
    if stage == "delivery":
        return "\n".join(source(DELIVERY))
    if stage == "scores":
        return slayer_scoring.declarations() + "\n".join(source(slayer_scoring.FUNCTIONS))
    if stage == "results":
        handler = (ROOT / "tu/networkinglibxbox/network_message_handler.cpp").read_text(encoding="utf-8")
        start = handler.index("    case _network_message_type_distributed_game_results:")
        end = handler.index("    case _network_message_type_connect_establish:", start)
        (tmp / "case.inc").write_text(handler[start:end], encoding="utf-8")
        return "\n".join(source({"blamlibxbox/game_results.cpp": (
            "game_results_calculate_statistics_update", "game_results_calculate_incremental_update",
            "game_results_apply_statistic_update", "game_results_apply_incremental_update",
            "game_results_set_incremental")}))
    helpers = {"networkinglibxbox/simulation_game_weapons.cpp": (
        "simulation_game_weapons_barrel_has_maximum_shots", "simulation_game_weapons_barrel_set_recovery_delay")}
    (tmp / "recovery.inc").write_text("\n".join(source(helpers)), encoding="utf-8")
    setter = {"objectslibxbox/units.cpp": ("units_weapon_set_magazine_rounds",)}
    (tmp / "ammo.inc").write_text("\n".join(source(setter)), encoding="utf-8")
    (tmp / "events.inc").write_text(shot_events.records() + "\n".join(source(shot_events.FUNCTIONS)),
                                    encoding="utf-8")
    return next(trigger_score.stages())[1]


if __name__ == "__main__":
    stages = ("delivery", "timing", "sender", "scores", "shots", "results")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--only", choices=stages)
    args = parser.parse_args()
    for stage in (args.only,) if args.only else stages:
        with tempfile.TemporaryDirectory() as folder:
            tmp = Path(folder)
            exe = compile_fixture(f"mp_network_{stage}.cpp", tmp, prepare(stage, tmp), ("-I", str(HERE)))
            subprocess.run([exe], check=True, cwd=tmp)
