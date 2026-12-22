# Script globals, storage and co-op

Use this map for a script variable. Use the [command index](script-names.md) for a function call. Their numeric spaces overlap. For example, `0x4D6` is a function opcode, while `0x84D6` refers to engine global 1238 when decoded as a global index.

## Find a variable

[The global index](../../port/tools/hs_globals.py) runs offline against the checkout. The first three commands use only source. The optional `--fetch` downloads missing public reference files once, verifies their SHA-256 hashes and caches them locally. Use `--names` to include those references on later runs.

```sh
python -B port/tools/hs_globals.py
python -B port/tools/hs_globals.py --find 0x84D6
python -B port/tools/hs_globals.py --aliases
python -B port/tools/hs_globals.py --fetch
python -B port/tools/hs_globals.py --names --find ai_current
python -B port/tools/hs_globals.py --names --tsv > build-pc/engine-map/hs-globals.tsv
python -B port/tools/tests/test_hs_globals.py
```

Bare numbers look up external slots. A value with the high bit set searches by encoded global index. A string searches the storage expression and any loaded reference names. `definition` points at the source initializer. `aliases` lists other slots using the same expression, excluding zero pointers.

## What the table establishes

The Xbox [`hs_external_globals`](../../tu/blamlibxbox/hs.cpp#L159) and PC [`hs_external_globals`](../../tu/blamlibxbox/hs.cpp#L1964) pointer arrays select the same 1,261 record indices in the same order and insert one separate AI record at slot 1238. The checker follows both arrays independently. After the insertion, slot 1239 selects record 1238 in [`s_hs_global_external_records`](../../tu/blamlibxbox/hs.cpp#L2274). The PC [`s_hs_global_external_records`](../../tu/blamlibxbox/hs.cpp#L700) array supplies the ordinary types and pointers. No retail executable is needed for this check.

| Storage in the PC source | Slots | Interpretation |
| --- | ---: | --- |
| Explicit address of a variable or table member | 222 | All have a name in Assembly. 109 slots share addresses with at least one other slot. |
| Member address obtained via thread-local storage | 1 | The AI record needs a runtime lifetime check. |
| Zero pointer | 1,039 | The type still controls the read fallback. Three of these have Assembly names. |

The index finds 149 distinct address expressions across 223 initializers. This counts source expressions, without resolving dynamic pointer identity. It detects 35 shared locations, all in the [`s_hs_global_short_table`](../../tu/blamlibxbox/hs.cpp#L677) array. For example, slots 715, 725, 730, 733, 784 and 805 all point at element zero of [`s_hs_global_short_table`](../../tu/blamlibxbox/hs.cpp#L1416). Their names cover combat, tasks, evaluation, actions and activities. If a write reaches this cell through [`hs_global_reconcile_write`](../../tu/blamlibxbox/hs_runtime.cpp#L1726), a later reconciled read through any alias sees the shared value. Whether the compiler allows assignments to these names is open.

### Name evidence

[Assembly's Xbox definitions](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml#L5218) credit kornman00 / OpenSauce and Lord Zedd. They cover the same 1,262 indices. Every declared type agrees after normalising integer spellings. Assembly supplies 225 nonempty names. Its null annotation agrees with the PC zero-pointer test everywhere except [slot 1238](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml#L6456).

[C20's global prototypes](https://github.com/Sigmmma/c20/blob/35395a006ebfa9f04dc99bc1fd6090225679d18c/src/data/hsc/h3/globals.yml) are credited to the c20 contributors ([CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)). They contain 1,307 entries. The order diverges from the Xbox table. The TSV keeps the following evidence separate.

| Status | Slots | How to use it |
| --- | ---: | --- |
| `named` | 220 | Assembly gives a name and C20 has the same spelling and type. |
| `assembly_only` | 5 | Preserve the explicit Xbox name. For instance, `camera_fov` points to [`field_of_view_scale`](../../tu/blamlibxbox/hs.cpp#L722). |
| `positional` | 683 | A search lead for an unnamed zero-pointer slot. Both flanking names agree and the entire intervening type sequence matches. Repeated booleans can disguise reordering. |
| `unknown` | 354 | No public name assigned. Includes the separate AI record. |

Only `assembly_name` carries an explicit opcode-to-name association. The optional `c20_candidate` column never fills in a name on a slot with storage. Line numbers refer to the start of each C20 entry. A shared name or signature cannot establish retail behaviour.

## From a script expression to storage

1. [`hs_global_get_type`](../../tu/blamlibxbox/hs.cpp#L24) distinguishes external and scenario definitions by bit `0x8000`. [`hs_runtime_global_index_to_datum_index`](../../tu/blamlibxbox/hs_runtime.cpp#L134) maps the low 15 bits directly for external indices and adds 1,262 for scenario indices. Thus `0x8000` uses runtime slot 0 and scenario index 0 uses runtime slot 1,262.
2. The runtime allocates [`3072`](../../tu/blamlibxbox/hs_runtime.cpp#L1210) entries and attempts to reserve the first [`1262`](../../tu/blamlibxbox/hs_runtime.cpp#L1219). [`hs_runtime_initialize_for_new_map`](../../tu/blamlibxbox/hs_runtime.cpp#L1885) evaluates scenario globals on a temporary thread before creating mission threads. The table here excludes those map-specific definitions.
3. [`hs_global_evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L1319) calls [`hs_global_reconcile_read`](../../tu/blamlibxbox/hs_runtime.cpp#L1586) before returning the runtime value. A zero pointer gives false or zero in the relevant field for the present boolean, real, short, long, AI and character-physics records. The object slot 397 falls back to [`-1`](../../tu/blamlibxbox/hs_runtime.cpp#L1700). Narrow reads update only their field.
4. Command 4, [`hs_evaluate_set`](../../tu/blamlibxbox/hs_runtime.cpp#L2300), evaluates its right-hand side into the global destination. [`hs_destination_get_pointer`](../../tu/blamlibxbox/hs_runtime.cpp#L519) resolves this to the runtime cell. On resumption the evaluator reconciles the write, offers external values to the PC recorder and reads back the value through [`hs_global_evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L2341). A zero pointer cannot retain an external assignment through that read.

**Example.** `game_speed` (40), `cinematic_letterbox_style` (1025) and `global_playtest_mode` (1043) have names and zero pointers. In particular, slot 40's [`_hs_type_real`](../../tu/blamlibxbox/hs.cpp#L741) record cannot set simulation speed through this path. Function 772, [`game_time_set_rate_scale_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L11558), implements `game_rate`. The [`game_time_set_rate_scale`](../../tu/blamlibxbox/hs_function.cpp#L11540) helper clamps the two scales to 0.2–5.0, sets up a timed transition for a positive duration and otherwise applies the final scale immediately.

## Which updates can cross co-op?

[`simulation_campaign_state_record_global`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L934) checks the host role and [`hs_global_is_relayed`](../../tu/blamlibxbox/hs_runtime.cpp#L2347). The [`_command_set_global`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L1251) receiver checks the argument count and the same filter before [`hs_global_set_from_host`](../../tu/blamlibxbox/hs_runtime.cpp#L2356) writes and reconciles. This is separate from the [function relay](campaign.md). Eligibility alone cannot show that a script assigned the value or a packet arrived.

- **220 eligible** entries have ordinary address initializers and permitted scalar types. One additional boolean needs the pointer check below.
- **1,038** fail the pointer check. The upper bound excludes slot **1261** before the pointer check. That last slot also has a zero pointer. The different table and relay limits therefore exclude no additional backed variable in this checkout.
- **Two AI values** fail the type check. `ai_current_squad` maps to [`global_script_context.object_index`](../../tu/blamlibxbox/hs.cpp#L1408). `ai_current_actor` maps to [`global_script_context.ai_index`](../../tu/blamlibxbox/hs.cpp#L1409). [`hs_runtime_update_setup_script_context`](../../tu/blamlibxbox/hs_runtime.cpp#L748) clears both and fills them for a type 4 thread with a valid actor. The squad value is the low 16 bits of the squad index ORed with `0x20000000`, or zero for no squad. The update loop calls [`hs_runtime_update_clear_script_context`](../../tu/blamlibxbox/hs_runtime.cpp#L816) after each iteration.

## Follow the separate AI record

[`g_ai_debug_throttled_global`](../../tu/ailibxbox/ai.cpp#L2822) takes the address of [`throttled`](../../include/ai/actor_globals.h#L49). Its constructor's [`hs_global_external`](../../include/ai/ai_debug_throttled_global.h#L17) initializer stores the pointer as a boolean global. Two direct consumers explain what that field controls.

- [`actors_update`](../../tu/ailibxbox/actors.cpp#L3359) normally budgets ten actor perception time slices. [`throttled`](../../tu/ailibxbox/actors.cpp#L3374) cuts the budget to five. The iterator starts after the previous actor and can wrap around.
- During danger evaluation or a valid guard check, the firing-position code lowers [`maximum_line_of_sight_count`](../../tu/ailibxbox/actor_firing_position.cpp#L2453) from 40 to 10 when [`throttled`](../../tu/ailibxbox/actor_firing_position.cpp#L2454) is set.

**Open question.** [`tls_actor_globals`](../../include/memory/tls_globals.h#L38) returns the thread-local pointer [`ai_globals`](../../tu/ailibxbox/ai.cpp#L192). AI setup assigns it during [`reserve_memory`](../../tu/ailibxbox/ai.cpp#L1431). The global constructor captures a member address once. A future focused check should compare that stored address with the current simulation thread's field address after AI setup and a map change, without writing to the field. No runtime observation yet establishes a stale pointer or a mission that accesses this slot.

## Two different Havok controls

- Slot **155**, `disable_expensive_physics_rebuilding`, binds to [`havok_collision_damage_disabled`](../../tu/blamlibxbox/hs.cpp#L856). The [`havok_collision_damage_disabled`](../../tu/blamlibxbox/havok_collision_damage.cpp#L1022) guard controls an environment-contact counter and [`havok_object_rebuild`](../../tu/blamlibxbox/havok_collision_damage.cpp#L1033) for non-bipeds. The variable name alone would be weak evidence for a general damage switch.
- Slots **156 and 157** select [`g_damage_acceleration_threshold`](../../tu/objectslibxbox/damage.cpp#L903) and [`g_damage_acceleration_threshold_biped`](../../tu/objectslibxbox/damage.cpp#L905), initially 0.05 and 0.3. For object types in mask `0x1cdf` the [`threshold`](../../tu/objectslibxbox/damage.cpp#L945) test returns early at or below the chosen value, before [`object_submit_acceleration`](../../tu/objectslibxbox/damage.cpp#L949).
