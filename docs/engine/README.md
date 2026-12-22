# Engine source map

Start with the question you need to answer. These notes follow the reconstructed source at `eac8057f`. The tools read the checkout you run them in. All findings here are static unless a test is explicitly identified.

| Question | Route |
| --- | --- |
| Which system owns a callback, and when is it called? | [Lifecycle, zone transitions and shutdown](lifecycle.md) |
| When can a mission script run, and which machine acts? | [Campaign script scheduling and dispatch](campaign.md) |
| Why did a player move with no volume event? | [Trigger tests, player placement and Havok](placement.md) |
| What existing evidence can I reproduce? | [Offline checks](../../port/tools/tests/) and [diagnostics](../../port/tools/TELEMETRY.md) |

## Reproduce the map

Run from the repository root with Python 3.9+ and Git. The commands only read source and print results. Redirect either table to a local TSV for filtering.

```sh
python -B port/tools/engine_map.py
python -B port/tools/engine_map.py --systems
python -B port/tools/engine_map.py --units
python -B port/tools/hs_index.py
python -B port/tools/hs_index.py --find 42
python -B port/tools/hs_index.py --find teleport
python -B port/tools/hs_index.py --tsv
python -B port/tools/tests/test_hs_index.py
```

**Inventory** counts registrations. A name, an address, a matching evaluator body and a trace of its effects answer different questions. There are 1,099 tracked C++ files under `tu/` at this revision. The unit list reports which have direct references here. A single reference does not establish how much of a file is understood. Headers, host code, assembly, shaders and generated code need their own inventories before anyone can report whole-source coverage.

**Source traces** identify decisions, inputs, writes and exits. Link a symbol to its precise source line with the symbol as the label. The checker catches moved labels in linked source files. It cannot verify control flow, conditional compilation or Xbox equivalence. Recheck changes to the body even if the label stayed put.

**Runtime evidence** should include build, map, simulation mode, observed state and a control. Distinguish a callback registration from a call observed in play. Where a recording omits an event, check the producer and its filters first.

## Next questions

1. Trace the path from a failed or interrupted zone resource commit through retry, rollback and script wake-up. The [lifecycle trace](lifecycle.md) identifies where teardown has already happened.
2. Follow a placed biped from its first Havok step to support contact, gravity, input and replicated position. The [placement trace](placement.md) stops at placement and facing.
3. Identify the producer of script slot 3 in compiled scenario syntax, if any. Check whether compilation removes the expression before dispatch.
4. Extend the same method to encounters, AI orders and squad activation, starting at the AI update that precedes script execution in [the tick](campaign.md).
