# Script names, opcodes and evaluator bodies

A mission command has a public spelling, a numeric opcode and a C++ evaluator. Use the number to distinguish repeated spellings. For example, `ai_flood_disperse` (345) calls [`ai_scripting_set_objective_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L16444). The command `ai_set_objective` (392) calls [`ai_scripting_set_task2_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5309). See the [three assignment paths](objectives.md).

## Look up a command

Run the first command once with network access. The tool checks SHA-256 before parsing either reference and keeps the originals in the ignored `build-pc/engine-map` directory. Later runs work offline. Without these references, [the source-only index](campaign.md) still resolves slots to evaluators.

```sh
python -B port/tools/hs_crosswalk.py --fetch
python -B port/tools/hs_crosswalk.py --find 0x159
python -B port/tools/hs_crosswalk.py --find cs_abort_on_alert
python -B port/tools/hs_crosswalk.py --exceptions
python -B port/tools/hs_crosswalk.py --unmatched
python -B port/tools/hs_crosswalk.py --tsv > build-pc/engine-map/hs-crosswalk.tsv
python -B port/tools/tests/test_hs_crosswalk.py
```

The [lookup tool](../../port/tools/hs_crosswalk.py) takes the position in [`hs_function_table`](../../tu/blamlibxbox/hs_function_definitions.cpp#L2416) as the opcode. The TSV gives the public name from Assembly, the current evaluator location, relay classification, source types, flags and definition line. The final column gives one-based entry lines in C20, including competing entries. For an absent name it is blank.

## How much agrees?

1. [Assembly's Xbox Halo 3 table](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml) credits kornman00 / OpenSauce and Lord Zedd. [Its engine registry](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Engines.xml#L3090-L3117) associates the definitions with the Xbox 360 ship build. Every source slot from 0 through 1464 has a numeric match. All 1,465 return types, parameter lists and flags agree after normalising type spelling, integer aliases and the eight-bit flag shift. Assembly also lists 1465–1472. The source has no slots there.
2. [C20's Halo 3 scripting reference](https://c20.reclaimers.net/h3/engine/scripting/) and its [pinned prototypes](https://github.com/Sigmmma/c20/blob/35395a006ebfa9f04dc99bc1fd6090225679d18c/src/data/hsc/h3/functions.yml) are credited to the c20 contributors ([CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)). Of 1,515 entries, 26 are untyped examples. Compare the 1,489 typed expressions by command name and signature. Slugs and list positions can mislead. The 60 unused typed entries include conflicts, alternative forms and names outside this source table. Their presence alone does not establish missing code.

| C20 status | Slots | What was checked |
| --- | ---: | --- |
| `exact` | 1,396 | One typed entry matches the name, return type and all parameters. |
| `duplicate` | 8 | Two entries match each of four signatures. Keep both candidate lines for each slot. |
| `special` | 25 | The name and result agree for a grouped expression. Optional, nested and variable expressions do not map directly to the fixed parameter array. |
| `absent` | 34 | C20 has no typed entry under the Assembly name. |
| `conflict` | 2 | The name occurs, but the first argument type differs. |

These checks support the names across this particular table. They cannot rule out swapped names with identical signatures, shared ancestry of the references or differences between builds. They do not establish which opcodes a mission uses.

Of 1,465 slots, 944 use evaluators other than the two common handlers. Assembly's `null="true"` corresponds exactly to the 493 [`main_noop_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L12259) and 27 [`hs_print_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L13765) slots. Both have real function pointers. Slot 3, [`_hs_function_cond`](../../include/hs/hs_function.h#L11), has a zero pointer and lacks that annotation. The call to [`evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L471) has no local null check. Whether compiled scenarios can send `cond` there remains open.

## Why duplicate names matter

There are four pairs of identically named and typed commands. The lower opcode writes the HS thread. The higher one looks for the actor belonging to the thread's AI index and calls [`cs_index_from_thread`](../../tu/ailibxbox/cl_engine.cpp#L922) with `create=false`. If the actor or matching command script is missing, that setter makes no change.

| Script command | Thread setter and `flags2` mask | Command script setter | Trigger |
| --- | --- | --- | --- |
| `cs_abort_on_alert` | 463 [`cs_abort_on_alert_thread_1`](../../tu/blamlibxbox/hs_function.cpp#L573), 2 | 467 [`cs_cs_abort_on_alert2`](../../tu/blamlibxbox/hs_function.cpp#L6280) | Combat status at least 2 |
| `cs_abort_on_damage` | 464 [`cs_abort_on_damage_thread_1`](../../tu/blamlibxbox/hs_function.cpp#L584), 1 | 469 [`cs_cs_abort_on_damage2`](../../tu/blamlibxbox/hs_function.cpp#L6326) | Positive body or shield damage |
| `cs_abort_on_combat_status` | 465 [`cs_abort_on_combat_status_thread_1`](../../tu/blamlibxbox/hs_function.cpp#L6228), 4 | 471 [`cs_cs_abort_on_combat_status2`](../../tu/blamlibxbox/hs_function.cpp#L6372) | Status reaches an enabled threshold in 0–9 |
| `cs_abort_on_vehicle_exit` | 466 [`cs_abort_on_vehicle_exit_thread_1`](../../tu/blamlibxbox/hs_function.cpp#L595), 8 | 473 [`cs_cs_abort_on_vehicle_exit2`](../../tu/blamlibxbox/hs_function.cpp#L6422) | Root vehicle index is −1 |

[`cs_actor_update`](../../tu/ailibxbox/cl_engine.cpp#L760) checks these conditions on an active actor with a live, unaborted command thread. It accepts **either** scope. Turning off the actor's alert setting can leave the thread's alert setting active. For combat status the thread stores an [`unsigned char`](../../include/hs/hs_thread_types.h#L30) read back as signed, while the command script keeps a [`short`](../../include/ai/command_script_types.h#L30). The two comparisons can differ for out-of-range inputs.

When a condition fires, [`cs_abort_thread_inline`](../../tu/ailibxbox/cl_engine.cpp#L162) sets flags `0x80` and `0x40` on first abort and resets `sleep_until` to zero. [`hs_thread_main`](../../tu/blamlibxbox/hs_runtime.cpp#L435) stops its evaluation loop on `0x40` and checks for a cleanup script even when [`thread->stack_offset`](../../tu/blamlibxbox/hs_runtime.cpp#L483) is nonzero. To diagnose an unexpected abort, log the numeric opcode, the thread and the actor's command script together. Which duplicate the original compiler emitted in each context still needs scenario evidence.

## Check the gaps against the source

Of the 34 absent names, 29 go straight to `main_noop_evaluate`. The other five have more specific evidence.

- **325–326**. `ai_attach` reaches [`ai_scripting_attach_unit`](../../tu/ailibxbox/ai_script.cpp#L687). With AI enabled, it takes the low 16 bits of the AI index as the squad index, uses the first fire team's character and can call `actor_create`. [`ai_scripting_attach_units_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L14832) repeats this for the `ai_attach_units` list.
- **327–328**. `ai_detach` reaches [`ai_scripting_detach_unit_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L16180). `ai_detach_units` iterates through [`ai_scripting_detach_units_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L14847) and [`hs_function_ai_detach_unit`](../../tu/blamlibxbox/hs_function.cpp#L14822). Both paths can call `actor_delete(actor_index, false)`.
- **1405**. `voice_set_headset_boost` reaches [`sound_set_voice_gain_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L14298), which passes a real number to `sound_xaudio_xenon_set_global_gain`. The call alone cannot establish an audible effect on PC.

The two type conflicts are [achievement queries and grants in C20](https://github.com/Sigmmma/c20/blob/35395a006ebfa9f04dc99bc1fd6090225679d18c/src/data/hsc/h3/functions.yml#L7463-L7475). C20 gives `short` where the source and Assembly use `controller`. Slots 872 [`scripting_gamer_has_achievement_by_name_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L15826) and 873 [`scripting_grant_achievement_by_name_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L15843) both read a short and check for 0–3 before calling the helper. Keep the declared controller type in the index.
