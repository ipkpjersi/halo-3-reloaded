# Retail metadata and the source tree

Use the [source index](../../port/tools/source_index.py) to answer two separate questions. Where does this checkout associate an address with a source file? If there is no annotation, which body should be inspected first? The result is a reading aid. The index never loads an executable or writes to a translation unit.

```sh
python -B port/tools/source_index.py
python -B port/tools/source_index.py --havok
python -B port/tools/source_index.py functions --find hkSimulation::collideInternal
python -B port/tools/source_index.py --address 0x63d8f8
python -B port/tools/source_index.py annotations --address 0x8263d8f8
python -B port/tools/source_index.py candidates --find ai_vector_from_points3d
python -B port/tools/tests/test_source_index.py
```

The `functions`, `data`, `libraries`, `annotations`, `candidates` and `all` tables print TSV. The default query searches all three metadata tables. `--havok` selects metadata owners whose library begins with `hk`. For `annotations` it selects source paths under `tu/hk*`. The gameplay Havok integration in `blamlibxbox` and `objectslibxbox` is outside that filter.

## What a match establishes

- [Function records](../../metadata/judge-inputs/retail-names.tsv) retain their recorded method, original spelling, alternate name, aliases and line number. [Library rows](../../metadata/matching/library-functions.tsv) add states such as `prebuilt` and `generated` by RVA. [Data owners](../../metadata/matching/data-owners.tsv) are separate. For data, the join uses the recorded address and preserves the offset as a note.
- Like [each_address_line](../../port/tools/datagen/datagen.cpp#L154), normalize addresses at or above [IMAGE_BASE](../../port/tools/datagen/datagen.cpp#L21) by subtracting `0x82000000`. Compare current `@address` tags only. The annotation table retains unnamed and malformed records for investigation. [Old-build addresses](../../metadata/tu2-unplaced/README.md) stay out of the join. A tag can be in a block at the **top** of a file. Its line is not necessarily a definition.
- `owner` means the expected `tu/library/object.cpp` path, ignoring case and the library's build suffix. `other` means a different path. The owner takes priority. `+symbol` means literal agreement with the primary token. `+alias` means agreement with a listed alias only. A bare `owner` or `other` means only the address matched a named line in that group. All candidate tag locations at the address are preserved, including duplicates. `unnamed` has only bare address lines. `no-tag` has neither.
- Treat even an exact spelling as a **source annotation**. An annotation cannot establish the emitted code, calling convention, availability in the host link or accuracy of the original symbol assignment. Shared code, aliases, alternate compilations, compiler-generated methods and whole-program optimization all complicate attribution.

### Why the table matters

An unfiltered lookup of `0x8263d8f8` returns **two** rows at RVA `0x63d8f8`. The function row names the Havok bridge. The data-owner row names `_RtlCheckStack12` with offset 560276. That offset is part of a data-owner record. Neither its symbol nor its owner matches the Havok file. To answer a function question, restrict the query to `functions` and inspect the signature. Never pick the first row or use the number of hits as a count of implementations.

## Baseline at `eac8057f`

For the 21 files without a named tag, consult the [separate review ledger](unit-reviews.md). Use `python -B port/tools/record_index.py --find 0x577aa8` to search by a disc header address, TU2 address, filename or function. This lookup preserves both addresses and leaves the annotation counts below unchanged.

There are 24,509 named annotations over 19,456 distinct normalized addresses in 1,078 of the 1,099 tracked TU C++ files. The scanner also retains 108 unnamed lines, eight malformed lines and 42 old-build lines. Some named records describe data. Do not use the annotation count as a function count.

| Metadata group | Rows | Named tag in expected file | Named tag elsewhere only | Bare address only | No tag |
| --- | ---: | ---: | ---: | ---: | ---: |
| Function names | 16,152 | 9,563 | 2,719 | 70 | 3,800 |
| Data owners | 6,357 | 1,835 | 602 | 3 | 3,917 |
| Library functions | 4,333 | 73 | 228 | 0 | 4,032 |

Rows can share addresses within and across groups. Function names cover 16,140 distinct RVAs. Of the 3,800 no-tag rows, 2,694 have a prebuilt library record, 202 have a generated record and **904** have neither. The [candidate review](source-candidates.md) follows these 904. This is a queue for source research. It excludes functions absent from the metadata itself, unnamed tags and the different-symbol cases above.

## Havok audit

The eight `hk*` directories have 237 tracked C++ units, each with at least one named annotation. Function metadata has 2,653 rows over 2,648 distinct RVAs for these libraries.

| Evidence at the same RVA | Rows |
| --- | ---: |
| Expected file and literal primary name | 2,571 |
| Expected file and listed alias | 39 |
| Expected file, different spelling | 7 |
| Other file, primary name or listed alias | 3 |
| No tag, generated library record | 31 |
| No tag, no library record | 2 |

The seven same-file discrepancies deserve different levels of confidence.

| RVA | Source check |
| --- | --- |
| `0x621a30` | Metadata names the ordinary writer destructor. The annotation names a deleting variant. [`phys_stdio_writer`](../../tu/hkbase/hkBaseSystem.cpp#L96) closes an owned handle. Separate the destructor body from compiler cleanup. |
| `0x633be8` | Metadata names static penetration on a symmetric tree agent. The tag names the instance method [`get_penetrations`](../../tu/hkcollide/hkMoppBvTreeStreamAgent.cpp#L57) on a different specialization. That body flips the collector and arguments. Check the distinct [`m_penetrations_fn`](../../tu/hkcollide/hkMoppBvTreeStreamAgent.cpp#L68) registration before assigning either identity to the RVA. |
| `0x63d8f8` | The metadata spelling omits a contact-manager parameter found in the [update_agent_filter](../../include/phys/phys_dispatcher.h#L50), [update_agent_filter](../../include/phys/phys_narrow_agent_bridge.h#L18) and [`update_agent_filter`](../../tu/hkcollide/hkAgent3Bridge.cpp#L54) definition. The body forwards the owner without using the manager. [`update_agent_filter`](../../tu/hkcollide/hkAgent3Bridge.cpp#L131) registers the callback. The source agrees internally. The retail signature is unresolved. |
| `0x63fcb8` | A decorated deleting destructor corresponds by intent to the explicit [`phys_multi_ray_convex_agent_delete`](../../tu/hkcollide/hkMultiRayConvexAgent.cpp#L176) helper. |
| `0x64e6a8` | Metadata names the compound agent, while the tag names the symmetric wrapper. A [`phys_symmetric_agent`](../../tu/hkcollide/hkShapeCollectionAgent.cpp#L245) is actually constructed here. Keep both possibilities open. |
| `0x67d180` | The tag uses the plain identifier of [`build_jacobian_from_ang_atom`](../../tu/hkconstraintsolver/hkBuildJacobianFromAtoms.cpp#L385) and metadata has the decorated form. |
| `0x6b5dd0` | The same spelling distinction occurs for [`phys_pair_agent_pop_last_entry`](../../tu/hkinternal/hkAgentNnMachine.cpp#L215). |

The three other-file cases are [`phys_mass_element`](../../tu/blamlibxbox/havok_component.cpp#L1496) at `0x261a00`, an alias in [`c_instanced_geometry_shape`](../../tu/blamlibxbox/collision_instanced_geometry_definitions.cpp#L21) at `0x274348`, and an alias in [`phys_simple_closest_collector`](../../tu/hkcollide/hkIterativeLinearCastAgent.cpp#L5) at `0x6336f8`. For the first, inspect the [phys_mass_element](../../include/phys/phys_inertia_util.h#L42) as well as its tag. The last two share destructor spellings. For the two remaining no-tag rows, `0x68db18` has a [`time`](../../tu/hkconstraintsolver/hkSolverTimeDate.cpp#L9) wrapper calling `_time64`. For `0x721628` the [`s_nullAgent`](../../tu/hkcollide/hkNullAgent.cpp#L23) static object and [`phys_null_agent`](../../tu/hkcollide/hkNullAgent.cpp#L18) constructor are plausible inputs to the compiler initializer. No direct RVA-to-initializer proof was found.

For physical effects of the world step, start at [Havok contacts](havok-contacts.md). A precise source trace and a precise address lookup cover different parts of the work.
