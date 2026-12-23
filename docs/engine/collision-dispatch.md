# Which Havok agent handles a shape pair?

There are two lookups. [Body quality](collision-quality.md) determines whether the entity pair should be processed and whether to request predictive handling. Shape types select an agent. The direction of the shape pair can change the selected table entry and the order the agent receives.

## Build the tables

[`reset_creation_functions`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L95) starts the counters at one, zeroes the ordinary and predictive tables, and installs the narrow bridge. [`havok_initialize_collision_dispatcher`](../../tu/blamlibxbox/havok.cpp#L504) adds the game-specific `USER0 → CONVEX` relationship and calls [`register_all_agents`](../../tu/hkcollide/hkAgentRegisterUtil.cpp#L38) when the cache is cold. It then clears the inheritance list, turns off debugging and caches the dispatcher. A warm cache replaces the new dispatcher as described in [world recreation](collision-quality.md).

1. [`register_alt_shape_type`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L304) updates alternate-type flags and records the primary/alternate relationship. For example [`PHYS_SHAPE_SPHERE`](../../tu/hkcollide/hkShapeType.cpp#L18) and [`PHYS_SHAPE_TRIANGLE`](../../tu/hkcollide/hkShapeType.cpp#L19) both inherit convex registrations.
2. [`register_agent_internal`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L184) recursively expands inherited types on each side. Wildcard −1 covers 1 through 31, excluding zero. The assignment at [`agent_type_id`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L215) occurs before the optional debug check. A later write can replace an earlier, more specific one.
3. [`register_collision_agent`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L264) writes the ordinary agent table and installs narrow bridge ID 1 for that direction. It updates predictive tables only when `m_predictive` is true.
4. [`register_narrow_agent`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L276) writes the narrow table directly. For distinct types with `symmetric=false` it allocates a flipped reverse entry first, then a direct forward entry. Predictive registration updates both narrow tables.

## A concrete pair in registration order

The [sphere/triangle fixture](../../port/tools/tests/collision_dispatch.cpp) starts with empty lookup tables, reserves the null and bridge IDs and supplies only the two relevant inheritance relationships. It replays the following subsequence using source registration functions. Agent numbers outside the reserved slots depend on the other registrations in the full game.

| Last call in the subsequence | Result of looking up sphere and triangle |
| --- | --- |
| Convex against convex [register_narrow_agent](../../tu/hkcollide/hkAgentRegisterUtil.cpp#L61) | Both orders inherit the same narrow registration in ordinary and predictive tables. |
| [phys_sphere_triangle_agent](../../tu/hkcollide/hkAgentRegisterUtil.cpp#L67) | [`phys_sphere_triangle_agent::register_agent`](../../tu/hkcollide/hkSphereTriangleAgent.cpp#L101) registers both directions with `m_predictive=false`. Ordinary lookup now uses the bridge, flipped for triangle first. Predictive lookup still uses the inherited registration. |
| Triangle then sphere [register_narrow_agent](../../tu/hkcollide/hkAgentRegisterUtil.cpp#L68) | The predictive simplex narrow agent writes both tables. Triangle first is direct, sphere first is flipped. |
| Sphere then triangle [register_narrow_agent](../../tu/hkcollide/hkAgentRegisterUtil.cpp#L69) | The second registration writes both orders again. Sphere first is now direct, triangle first is flipped. Both resolve to the same final direct agent in this replay. |

[`init_agent_funcs`](../../tu/hkinternal/hkPredGskAgent3.cpp#L222) enables predictive handling. The [narrow_agent_funcs](../../include/phys/phys_dispatcher.h#L58) constructor defaults to asymmetric. A search that stops at the first function with both shape names misses these later writes. Later registrations and the actual shapes in a world still need checking before attributing a live collision to a specific agent.

## Read the result

[`add_collision_pair`](../../tu/hkdynamics/hkEntityEntityBroadPhaseListener.cpp#L27) gets the pair quality, sets `m_create_pred_agents` and calls [`add_pair_agent`](../../tu/hkdynamics/hkWorldAgentUtil.cpp#L40). Then [`phys_pair_agent_get_type`](../../tu/hkinternal/hkAgentNnMachine.cpp#L393) reads the shape IDs and selects the ordinary or predictive table via [get_narrow_agent_type](../../include/phys/phys_dispatcher.h#L172).

- For a native narrow entry, the symmetry flag decides whether to swap. For the bridge, [is_pair_flipped](../../include/phys/phys_dispatcher.h#L179) reads the ordinary `m_agent2_types` entry. Factory selection has a separate [m_agent2_types_pred](../../include/phys/phys_dispatcher.h#L186).
- A flipped pair repeats the narrow lookup with reversed shape order. The caller swaps the colliders, uses the two material response types for [`get_contact_manager_factory`](../../tu/hkdynamics/hkWorldAgentUtil.cpp#L61) and creates the pair agent. [`m_quality_idx`](../../tu/hkinternal/hkAgentNnMachine.cpp#L494) stores the quality on the entry.

When diagnosing a missing contact, capture both shape IDs **in order**, the two collider classes, quality index, predictive flag, first narrow ID, flip and resolved ID. Continue with [contact lifetime and support](havok-contacts.md) once a pair exists.

Run `python -B port/tools/tests/collision_dispatch.py`. The [driver](../../port/tools/tests/collision_dispatch.py) uses the seven listed source bodies and the header's actual lookup methods. The fixture verifies each intermediate result and that a final ordinary wildcard replacement leaves the predictive entry intact. Geometry callbacks are inert. No collision queries or map loads occur.
