# Script value types and conversions

Start with the **actual** type of the value and the **desired** type of its receiving expression. The same numeric word can represent different values depending on both types. For example, a script converting an AI selection to a unit can get no unit even when converting that selection to a list produces several objects.

## Look up a value

Run [the type index](../../port/tools/hs_types.py) from the repository root. The source queries work offline. The optional `--fetch` downloads the pinned Assembly definitions if absent and verifies their SHA-256 hash. Use `--assembly` to add cached metadata. The tools accept decimal type IDs and names, including `short` and `long`.

```sh
python -B port/tools/hs_types.py
python -B port/tools/hs_types.py --from ai --to vehicle
python -B port/tools/hs_types.py --from 7 --to boolean
python -B port/tools/hs_types.py --fetch
python -B port/tools/hs_types.py --assembly --types > build-pc/engine-map/hs-types.tsv
python -B port/tools/hs_types.py --assembly --enums > build-pc/engine-map/hs-enums.tsv
python -B port/tools/hs_types.py --assembly --tsv > build-pc/engine-map/hs-casts.tsv
```

The type index counts uses across 1,465 [command returns](script-names.md), 2,239 formal argument positions and 1,262 [external globals](script-globals.md). Of 83 types, 65 occur in at least one of these inventories. Map-specific variables, script declarations and expression nodes can use additional types. `backed_globals` counts address initializers, including the separate AI record whose lifetime needs checking.

## Where the types come from

[`e_hs_type`](../../include/hs/hs_types.h#L4) numbers types 0–82. The runtime carries values in a word. [`hs_value`](../../include/hs/hs_value_types.h#L6) overlays a boolean, byte, unsigned short, long, float and string pointer. On the Windows PC target [`s_tag_pointer`](../../include/tag_files/tag_types.h#L12) holds a 32-bit address. The `assembly_bytes` column is the value width given by [Assembly's Xbox Halo 3 metadata](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml#L61) (kornman00 / OpenSauce and Lord Zedd). All 83 ID/name pairs agree after normalising short and long. A width of two for a short does not imply a two-byte runtime stack cell.

- [`hs_evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L320) takes the actual type from the script [`parameter->type`](../../tu/blamlibxbox/hs_runtime.cpp#L337), the [`hs_global_get_type`](../../tu/blamlibxbox/hs_runtime.cpp#L343) result or the literal's [`constant_type`](../../tu/blamlibxbox/hs_runtime.cpp#L346). The expression supplies the desired type.
- [`hs_return`](../../tu/blamlibxbox/hs_runtime.cpp#L576) uses the function or script return type, or void for a script with index −1. It calls [`hs_cast`](../../tu/blamlibxbox/hs_runtime.cpp#L597) when a destination exists. The PC path returns early while applying a host call.
- [`hs_cast`](../../tu/blamlibxbox/hs_runtime.cpp#L603) takes actual then desired, but the [`g_hs_typecasting_table`](../../tu/blamlibxbox/hs_runtime.cpp#L217) indices are **desired then actual**. The TSV puts the actual type first. Both line columns refer to this runtime source file.

## Dispatch order

The following rows partition all 6,889 ordered pairs. A route describes what this function would do if called. Script syntax, compiler checks and the types used by any particular mission are separate questions.

| First matching condition | Pairs | Result |
| --- | ---: | --- |
| [`actual_type == desired_type`](../../tu/blamlibxbox/hs_runtime.cpp#L606) | 83 | Return the input word. |
| Actual type is passthrough (3) | 82 | Return the input word even when the desired type is void. |
| [`desired_type >= 72`](../../tu/blamlibxbox/hs_runtime.cpp#L608) through 78 | 567 | Keep the name value unchanged. |
| Object target (65–71), [`actual_type >= 72`](../../tu/blamlibxbox/hs_runtime.cpp#L613) through 78 | 49 | Resolve an object name. |
| Object target, [`actual_type == 19`](../../tu/blamlibxbox/hs_runtime.cpp#L620) | 7 | Ask the AI helper for an object of the requested type. |
| Remaining object targets | 511 | [`result = value`](../../tu/blamlibxbox/hs_runtime.cpp#L626) without resolving an object. |
| [`g_hs_typecasting_table`](../../tu/blamlibxbox/hs_runtime.cpp#L634) with a registered handler | 118 | Call one of 14 conversion functions. |
| Same table lookup, no registration | 5,472 | The initializer leaves the cell empty. No local fallback exists. |

The last row includes many combinations that a well-formed script may never request. It does **not** count missing implementations. The [Assembly typecasting section](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml#L5-L50) explicitly lists 19 distinct pairs. All 19 have a route, including 16 handled outside the table. The index preserves duplicate listings with the `castOnly` attribute. A blank reference column gives no evidence about compiler acceptance.

## Conversions worth checking when debugging

[`hs_initialize_type_conversion_table`](../../tu/blamlibxbox/hs_runtime.cpp#L1562) installs 78 routes to void, 15 enum-to-real routes, 15 object-list routes and ten other scalar conversions. The offline fixture reproduced these behaviours in the reconstructed code.

| Input and target | Observed behaviour |
| --- | --- |
| Integer to boolean | [`hs_runtime_long_to_boolean`](../../tu/blamlibxbox/hs_runtime.cpp#L189) returns true for zero. [`hs_short_to_boolean`](../../tu/blamlibxbox/hs_runtime.cpp#L1438) tests the low 16 bits. A word of `0x10000` is true as a short. |
| Real to boolean | The [`hs_long_to_boolean`](../../tu/blamlibxbox/hs_runtime.cpp#L1567) registration tests the raw word. Positive zero becomes true and negative zero becomes false. |
| String to boolean | [`hs_string_to_boolean`](../../tu/blamlibxbox/hs_runtime.cpp#L1449) applies that zero test to the string length. An empty string gives true. |
| Short to long and back | [`hs_short_to_long`](../../tu/blamlibxbox/hs_runtime.cpp#L1500) sign-extends `0xffff` to −1. [`hs_long_to_short`](../../tu/blamlibxbox/hs_runtime.cpp#L1508) clears the word before writing the short, producing `0x0000ffff` for −1. |
| Real to integer | [`hs_real_to_long`](../../tu/blamlibxbox/hs_runtime.cpp#L1494) truncates −2.75 to −2. [`hs_real_to_short`](../../tu/blamlibxbox/hs_runtime.cpp#L1485) writes a short into a cleared word. Tests use representable inputs. |
| Enum to real | [`hs_enum_to_real`](../../tu/blamlibxbox/hs_runtime.cpp#L1475) reads a signed short and adds one. Difficulty ordinal 0 becomes 1.0. An input of −1 becomes 0.0. |
| Data to void | [`hs_data_to_void`](../../tu/blamlibxbox/hs_runtime.cpp#L1555) returns zero for registered inputs 5–82. |

[`k_hs_inspect_functions`](../../tu/blamlibxbox/hs_runtime.cpp#L1145) supplies five scalar formatters and 15 entries for [`hs_inspect_enum`](../../tu/blamlibxbox/hs_runtime.cpp#L1135). The latter looks up the original ordinal directly. The index follows [`hs_enum_table`](../../tu/blamlibxbox/hs.cpp#L112), checking the PC arrays against Xbox counts and the address annotations in the source. It recovers 127 labels. Five differ in spelling from Assembly at the same position, including `co-op elite`, three model damage states and `NONE`. Both spellings remain visible. The numeric position determines the conversion.

## Objects, AI and lists

[`hs_runtime_object_name_to_object`](../../tu/blamlibxbox/hs_runtime.cpp#L224) looks up signed name indices 0–2047 and returns −1 outside that range. When a name or AI lookup succeeds, the cast sets [`object->flags`](../../tu/blamlibxbox/hs_runtime.cpp#L630) bit 28. [`hs_runtime_deleted_object_referenced`](../../tu/blamlibxbox/hs_runtime.cpp#L2381) tests that bit before [`hs_handle_deleted_object`](../../tu/blamlibxbox/hs_runtime.cpp#L2395) scans for references. Simply forwarding an existing object word through this cast does not set it.

- **One object.** [`object_index_from_ai`](../../tu/ailibxbox/ai_script.cpp#L402) takes only the first actor. For an object or unit, it returns that actor's unit. For a vehicle, it checks the unit, its root and its ultimate parent for a vehicle. The other four object targets return `NONE`. A first actor without a unit ends this search even when later actors have units.
- **A list.** [`object_list_from_ai_reference`](../../tu/ailibxbox/ai_script.cpp#L664) can allocate before iterating, includes later actors and adds swarm creatures. The fixture distinguishes a `NONE` reference from an allocated list with zero members. [`hs_object_to_object_list`](../../tu/blamlibxbox/hs_runtime.cpp#L1543) and [`hs_object_name_to_object_list`](../../tu/blamlibxbox/hs_runtime.cpp#L1528) instead require a nonempty object index before allocating.

## Reproduce the checks

```sh
python -B port/tools/tests/test_hs_types.py
python -B port/tools/tests/hs_cast.py
```

The [Python checks](../../port/tools/tests/test_hs_types.py) cover enum order, table bounds, usage and optional cached references. The [CPU fixture](../../port/tools/tests/hs_cast.py) compiles selected C++ bodies with Clang++. [Its harness](../../port/tools/tests/hs_cast.cpp) compares every initial function pointer with the index, temporarily puts a marker in all indirect slots and checks each pair's result and object flag. It restores the verified handlers before sampling all 118 registered pairs. Empty function pointers are never called.

The harness supplies test actors, object storage, lists and string tokens. It checks the reconstructed functions under these conditions. It cannot establish which casts a retail mission emits, the lifetime of live game objects or exact Xbox behaviour. In particular, preserve the observed boolean convention until an independent comparison can confirm or challenge it.
