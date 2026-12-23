# What the source reviews establish

The [scope list](source-scopes.tsv) records one example in each of the 1,078 files with named address tags. The [separate review](unit-reviews.md) covers the other 21 files and defines the ratings. Each heading below describes the precise claim that replaces a basic identification in the combined report. A file can contain other functions that have never been traced. A different example in the scope list keeps its original meaning.

Run these commands from the checkout root.

```sh
python -B port/tools/engine_map.py
python -B port/tools/engine_map.py --reviews
python -B port/tools/unit_evidence.py --find projectile
python -B port/tools/unit_evidence.py --tsv
python -B port/tools/tests/test_unit_evidence.py
```

The [evidence lookup](../../port/tools/unit_evidence.py) checks a definition at the recorded line. It lists candidate addresses from tags and function metadata with the same file and source spelling. Overloads, aliases and build differences still need manual review. The external call candidate, first five call-like names, first return and first assignment are search aids. The scan skips comments and strings but does no preprocessing, type resolution or control-flow analysis. A blank field means the scan found no lead. Neither an address nor a search hit increases a rating. The Markdown link count in the combined report is independent of the TSV examples.

## Offline checks

Run each linked Python test with `python -B` from the checkout root, one at a time. The [fixture helper](../../port/tools/tests/source_fixture.py) extracts the selected function bodies and compiles them with Clang against controlled inputs and replacements for their surroundings. See the linked traces for callers and downstream boundaries. These tests cover selected cases, with no running game, retail comparison or networking session.

## Firing, aiming and damage

### Trigger eligibility, ammunition, reload timing and projectile dispatch

**Verified** · [`weapon_barrel_can_fire`](../../tu/objectslibxbox/weapons.cpp#L4294)

With an empty magazine the [`weapon_barrel_can_fire`](../../tu/objectslibxbox/weapons.cpp#L970) call with `false` can pass while the same check with [`true`](../../tu/objectslibxbox/weapons.cpp#L3964) fails. With sufficient rounds, interrupt mode 1 ended the simulated reload once. Recovery on the other barrel also blocked a paired trigger. The later [`rounds_per_shot`](../../tu/objectslibxbox/weapons.cpp#L4508) check has a force exception. The [original check](../../port/tools/tests/combat_decisions.py) isolates eligibility. The [firing tests](weapon-firing.md) now cover the later debit, misfire and dispatch paths, including controlled charge, lock and prediction cases.

### Aim, projectile flight, first contact and detonation

**Verified** · [`projectile_aim_linear`](../../tu/objectslibxbox/projectiles.cpp#L375)

The weapon’s [`projectile_aim_linear`](../../tu/objectslibxbox/weapons.cpp#L3824) and the projectile’s [`projectile_aim_linear`](../../tu/objectslibxbox/projectiles.cpp#L651) use this helper. A displacement of (3, 4, 0) at speed 2 gave distance 5 and time 2.5. At speed 0.0001 time was zero. Coincident points gave an upward fallback. The [linear aim check](../../port/tools/tests/combat_decisions.py) ends there. The [projectile checks](projectile-flight.md) add gravity, multi-ray contact selection, material responses, detonation and damage requests. The [impact effect checks](shot-registration.md#what-an-impact-effect-proves) also trace the selection of sound and effect requests.

### Player shot identifiers, death notifications and penalties

**Verified** · [`game_engine_notify_shot_fired`](../../tu/blamlibxbox/game_engine_notifications.cpp#L159)

The [credit test](../../port/tools/tests/shot_credit.py) exercised missing player and engine, empty slots, replacement, aged slots and identifier wrap. [Local accounting](shot-registration.md#local-shot-accounting) separates the later SDK resolution from this history. The [death tests](death-credit.md) also exercise [`game_engine_notify_player_killed`](../../tu/blamlibxbox/game_engine_notifications.cpp#L838), message selection, shared lives and respawn penalty requests. The [joined replay](trigger-to-score.md) uses the generated IDs in flight and exercises [`game_engine_player_damaged_player`](../../tu/blamlibxbox/game_engine_notifications.cpp#L1126) with both players present. It observes the fade and mode calls.

### Routing fire reports to a handler or the local queue

**Verified** · [`simulation_event_generate`](../../tu/networkinglibxbox/simulation_game_events.cpp#L47)

The [event test](../../port/tools/tests/shot_events.py) checked the authority sender mask, missing references and direct queue insertion. Delivery to actual network views remains outside the test.

### Game-state references and queue insertion for weapon fire

**Verified** · [`simulation_queue_event_insert`](../../tu/networkinglibxbox/simulation_queue_events.cpp#L26)

Local host and simulated incoming events were prepared, written, read back and applied in the [queue test](../../port/tools/tests/shot_events.cpp). Refusing storage prevented both dispatches. Scalar recording replaces bit packing.

### Weapon replay and reconstruction of reported contact points

**Verified** · [`c_simulation_weapon_fire_event_definition::apply_game_event`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1382)

[Admission checks](shot-registration.md#what-the-receiver-accepts) distinguish stale inventory, readiness refusal and forced host dispatch. Missing targets can leave seed-only hints. The test substitutes barrel readiness and records calls into the weapon.

### Receiving world and object impact effects

**Verified** · [`c_simulation_projectile_object_impact_effect_event_definition::apply_game_event`](../../tu/networkinglibxbox/simulation_game_projectiles.cpp#L1061)

[Presentation checks](shot-registration.md#what-an-impact-effect-proves) exercised a moving node, fixed world point, absent objects and invalid material or effect data. The handlers could return true without creating an effect.

### Which parent supplies the acceleration scale

**Verified** · [`damage_get_object_scale`](../../tu/objectslibxbox/damage.cpp#L885)

The acceleration handler calls [`damage_get_object_scale`](../../tu/objectslibxbox/damage.cpp#L913) before applying an impulse. In a three-level chain the lookup reached the root, stopped at the middle object with flag bit 7, then stopped at the child with bit 4. The returned scales were 3, 2 and 1. Health loss is separate. [Test](../../port/tools/tests/combat_decisions.py).

## Movement and corrections

### When the ground motor requests airborne movement

**Verified** · [`biped_ground_move`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L1172)

The test varies fall eligibility and the recent-jump state, checking the requested next program and whether the jump state clears. Contact inputs are supplied by the test. [Test](../../port/tools/tests/biped_motion.py) and [trace](biped-motion.md).

### Landing transition and damage checks

**Verified** · [`biped_airborne_move`](../../tu/objectslibxbox/biped_airborne_motor_program.cpp#L159)

A synthetic landing carried speed 7.5 into the request and returned the ground program. Other cases counted damage checks while remaining airborne. The damage calculations themselves are outside the fixture. [Test](../../port/tools/tests/biped_motion.py) and [trace](biped-motion.md).

### Ground velocity change limits

**Verified** · [`character_physics_mode_ground_clamp_velocity_change`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L125)

The clamp rewrote the tested horizontal change to −1 in one case and approximately −1.67 when the alternate limit started. The bypass case kept the input. [Test](../../port/tools/tests/biped_motion.py) and [trace](biped-motion.md).

### Keeping a biped awake

**Verified** · [`biped_should_remain_active`](../../tu/objectslibxbox/bipeds.cpp#L268)

Horizontal throttle 0.02 kept the test body active. Without throttle an airborne case also requested activity until relaxation was enabled. [Test](../../port/tools/tests/biped_motion.py) and [trace](biped-motion.md).

### Desired velocity on an inactive body

**Verified** · [`motor_system_biped_set_desired_velocities`](../../tu/objectslibxbox/motor_system_biped.cpp#L496)

The motor stored the fall velocity on the object even when the inactive body received no write. Requesting activation produced one write and one wake request. [Test](../../port/tools/tests/biped_motion.py) and [trace](biped-motion.md).

### Body writes and dispatcher cache reuse

**Verified** · [`havok_object_set_velocities`](../../tu/blamlibxbox/havok.cpp#L1011)

An already active body accepted a velocity write without a wake request. Separately, [the cache check](../../port/tools/tests/collision_quality.py) reused a synthetic 30 Hz dispatcher at 60 Hz and recovered the earlier threshold. The fixture deliberately preserves that cache. Its lifetime during real map changes remains open. [Test](../../port/tools/tests/biped_motion.py) and [trace](collision-quality.md).

### Choosing stored or physics velocity

**Verified** · [`object_get_velocities`](../../tu/objectslibxbox/objects.cpp#L542)

With access locked to a valid controlling body the fixture read its zero velocity. Unlocking or removing that body exposed the stored fall velocity. The test does not advance physics. [Test](../../port/tools/tests/biped_motion.py) and [trace](biped-motion.md).

### Position correction at distance boundaries

**Verified** · [`simulation_evaluate_position_update`](../../tu/networkinglibxbox/simulation_game_internal.cpp#L559)

The selector uses strict greater-than comparisons. The test supplies obstruction and teleporter results, varies parenting and checks phantom history just inside and exactly at one second. Applying the resulting correction is a separate step. [Test](../../port/tools/tests/biped_motion.py) and [trace](position-corrections.md).

## AI controls and scripts

### Simulation actor slot allocation

**Verified** · [`c_simulation_world::create_actor`](../../tu/networkinglibxbox/simulation_world.cpp#L587)

After 16 allocations the next request returned −1 and warned. Releasing a slot let the previously unassigned unit use slot 11. The test controls availability. The [event test](shot-registration.md) also exercised the separate [`simulation_queue_event_apply`](../../tu/networkinglibxbox/simulation_world.cpp#L2342) function with four recorded queue elements. [Test](../../port/tools/tests/actor_controls.py) and [trace](actor-controls.md).

### Direct control versus a simulation slot

**Verified** · [`actor_unit_control`](../../tu/ailibxbox/actors.cpp#L2414)

The first control went directly to the unit. Once a slot was available the next update went to the slot with a timestamp and changed throttle. This checks the handoff before packet encoding. [Test](../../port/tools/tests/actor_controls.py) and [trace](actor-controls.md).

### Reconstructing vertical throttle

**Verified** · [`simulation_game_reconstruct_simulated_control`](../../tu/networkinglibxbox/simulation_game_interface.cpp#L141)

The loopback test sent ±0.5 as neutral and ±0.51 as full vertical input in the enabled mode. The sender chose the flags and the receiver reconstructed the values. The packet codec was bypassed. [Test](../../port/tools/tests/actor_controls.py) and [trace](actor-controls.md).

### Expiry of cached actor motion

**Verified** · [`c_simulation_actor::generate_control`](../../tu/networkinglibxbox/simulation_actors.cpp#L26)

The receiver started without control, used a new motion and reused it at age 59. It rejected it at age 60 with the test timeout. This is a clock boundary in a fixture. [Test](../../port/tools/tests/actor_controls.py) and [trace](actor-controls.md).

### Script placement and current squad

**Verified** · [`ai_scripting_place2_internal`](../../tu/ailibxbox/ai_script.cpp#L2244)

A zero-count request changed the current squad without another creation call. Further test references also left the creation count unchanged. Actual squad spawning is stubbed. [Test](../../port/tools/tests/ai_decisions.py) and [trace](encounters.md).

### Assignment success and missing tasks

**Verified** · [`ai_scripting_set_task`](../../tu/ailibxbox/objectives.cpp#L2662)

An empty squad iterator still returned success. With two squads the test observed two assignments. An unknown task name cleared both objective and task in the calls to the assignment stub. [Test](../../port/tools/tests/ai_decisions.py) and [trace](objectives.md).

### AI choice between competing behaviours

**Verified** · [`behavior_decide_internal`](../../tu/ailibxbox/behavior.cpp#L1852)

With equal desires the first candidate won. A stronger candidate displaced it and an accepted impulse scored 3. The test also compares the ordered child IDs built from the source definitions. Individual gameplay desire callbacks are simulated. [Test](../../port/tools/tests/behavior_decisions.py) and [trace](behaviors.md).

### Script conversion dispatch and sample values

**Verified** · [`hs_cast`](../../tu/blamlibxbox/hs_runtime.cpp#L603)

The test intercepts the 83 × 83 conversion routes and then exercises registered pairs with samples. Name lookups and AI references use synthetic storage. This checks conversion rules independently of a loaded scenario. [Test](../../port/tools/tests/hs_cast.py) and [trace](script-types.md).

## Havok contacts and game time

### Collision quality for ordered body pairs

**Verified** · [`phys_dispatcher::init_collision_quality`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L321)

The test checks all 64 ordered pairs at 30 and 60 Hz with continuous collision detection enabled and disabled. The [registration test](../../port/tools/tests/collision_dispatch.py) separately exercises table updates. Neither computes contact geometry. [Test](../../port/tools/tests/collision_quality.py) and [trace](collision-quality.md).

### Ordinary sphere and triangle registration

**Verified** · [`phys_sphere_triangle_agent::register_agent`](../../tu/hkcollide/hkSphereTriangleAgent.cpp#L101)

The ordinary table takes the bridge in both directions while the predictive lookup keeps its inherited registration at this point in the replay. Later registrations can replace these entries. [Test](../../port/tools/tests/collision_dispatch.py) and [trace](collision-dispatch.md).

### Order of predictive narrow registrations

**Verified** · [`register_narrow_agent`](../../tu/hkinternal/hkPredGskAgent3.cpp#L236)

Replaying triangle first and then sphere first replaces both directions. The last registration determines the direct order and its flipped reverse. The test uses inert callback values. [Test](../../port/tools/tests/collision_dispatch.py) and [trace](collision-dispatch.md).

### Selecting and reversing the collision pair

**Verified** · [`phys_pair_agent_get_type`](../../tu/hkinternal/hkAgentNnMachine.cpp#L393)

The lookup distinguishes ordinary from predictive entries and resolves the reverse order to the same direct agent in the final replay. The test stops before agent creation. [Test](../../port/tools/tests/collision_dispatch.py) and [trace](collision-dispatch.md).

### Rigid body quality and speed thresholds

**Verified** · [`havok_component_compute_deactivation_params`](../../tu/blamlibxbox/havok_component.cpp#L3936)

Given synthetic body, motion and group inputs the helper returns a quality class and speed threshold. Shape dimensions and object definitions are controlled. Sleep timing in a live world is outside the check. [Test](../../port/tools/tests/collision_quality.py) and [trace](collision-quality.md).

### Rounding the simulation tick rate

**Verified** · [`game_time_set_rate_scale_direct`](../../tu/blamlibxbox/game_time.cpp#L250)

With a 30 Hz map setting, scale 0.5 produced 60 ticks per second and scale 0.7 produced 43. The test checks the rate used to derive the step, independently of frame presentation. [Test](../../port/tools/tests/collision_quality.py) and [trace](collision-quality.md).

### Immediate script speed changes during a ramp

**Verified** · [`game_time_set_rate_scale`](../../tu/blamlibxbox/hs_function.cpp#L11540)

An immediate change applied the final scale but left the prior ramp duration and target intact. A later update can consult that state. Only the request and resulting fields were exercised. [Test](../../port/tools/tests/collision_quality.py) and [trace](collision-quality.md).

## Checkpoints and trigger zones

### Checkpoint timing and player health

**Verified** · [`game_save_update`](../../tu/blamlibxbox/game_save.cpp#L197)

With a simulated 30 Hz clock and the first check at tick 0, three safe results requested a save on tick 22. Each ten-tick countdown runs out before the next check. A failed check cleared the streak. State 1 timed out on leaving the cinematic at eight seconds. State 2 remained pending. The ordinary save raised the test unit’s body vitality from 0.25 to 1 and cleared stun. Full vitality left stun alone. The state 4 cinematic skip called the director reset and left both fields alone. The test counts save requests and supplies safety results. Persistence, shields and actual camera state are outside the test. [Test](../../port/tools/tests/campaign_decisions.py) and [trace](campaign.md).

### Trigger volume boundary rules

**Verified** · [`scenario_trigger_volume_test_point`](../../tu/blamlibxbox/scenario_trigger_volumes.cpp#L88)

The object wrapper tested the bounding centre against an axis-aligned box. All six faces failed individually. The closest representable float inside the upper X face passed. A missing object index or an unavailable frame failed. The test supplies an identity transform and does not exercise attached-node placement. [Test](../../port/tools/tests/campaign_decisions.py) and [trace](placement.md).

## Source traces without a dedicated behaviour test

### AI and script order in a game tick

**Understood** · [`game_tick`](../../tu/blamlibxbox/game.cpp#L2244)

The tick builds and applies the update before the main work gated by flag bit 0. AI runs before the script pass, so a scripted placement can occur after the normal squad update for this tick. This order alone cannot predict the next eligible AI tick. [Trace](encounters.md).

### Which machines run the main AI pass

**Understood** · [`ai_update`](../../tu/ailibxbox/ai.cpp#L2396)

The main pass requires the AI gate and excludes predicted simulation type 4. Squads and objectives precede actor updates. The separate flock path can still run on a predicted machine. [Trace](encounters.md).

### Command scripts during actor updates

**Understood** · [`cs_actor_update`](../../tu/ailibxbox/cl_engine.cpp#L760)

The actor update clears controls and runs the command script before invitations and action selection. Inactive actors can reach a second update path. Seeing a script run alone cannot establish that the full decision pass ran. [Trace](behaviors.md).

### Why a placement count can exceed the number spawned

**Understood** · [`fire_team_create`](../../tu/ailibxbox/squads.cpp#L2283)

Squad creation spends its budget on counted locations. The fire team increments the count before emitter submission or actor creation. An emitter can take over and a direct creation can fail, so the count cannot establish how many actors appeared. [Trace](encounters.md).

### Cinematic control of input and dialogue

**Understood** · [`cinematic_start`](../../tu/blamlibxbox/cinematics.cpp#L328)

The script start slot inhibits player input and AI dialogue and chooses camera mode 5. Stop restores input and dialogue and selects mode 1. A zone switch can also trigger stop, independently of the script stop slot. [Trace](campaign.md).

### Consuming a pending map save

**Understood** · [`main_loop_process_global_state_changes`](../../tu/blamlibxbox/main.cpp#L3337)

The main loop processes zone and scenario changes before the save request. An in-progress game can call the state saver. The request clears even if that gate fails. Save-and-exit uses a separate flag. [Trace](campaign.md).

### Teardown of outgoing world geometry

**Understood** · [`main_game_dispose_from_old_structure_bsp`](../../tu/blamlibxbox/main_game.cpp#L497)

Geometry removal clears cluster state and dispatches the old structure callbacks in reverse order. The matching initialization runs forward. Callback registration cannot confirm that resources loaded. [Trace](lifecycle.md).

### Sequence of zone changes

**Understood** · [`scenario_apply_zone_set_change`](../../tu/blamlibxbox/scenario.cpp#L660)

A validated incoming structure mask leads to old-zone disposal and forward preparation using old and new masks before the resource commit. Recovery from a failed commit remains open. [Trace](lifecycle.md).

### Script global lookup across the extra AI slot

**Understood** · [`hs_external_globals`](../../tu/blamlibxbox/hs.cpp#L159)

The PC and Xbox pointer tables insert a separate AI record at slot 1238. Lookup at 1239 consequently points to ordinary record 1238. Following those pointers identifies the storage used by scripts but says nothing about live values. [Trace](script-globals.md).

### Which players a teleport script selects

**Understood** · [`hs_teleport_players_not_in_trigger_volume`](../../tu/blamlibxbox/hs_library_external.cpp#L123)

Slot 42 skips players without units. A failed volume test sends the unit to the flag teleport helper. Failure to resolve an attached frame can select a unit just as an outside point can. [Trace](placement.md).

### Player placement at a cutscene flag

**Understood** · [`player_move_unit_to_position`](../../tu/blamlibxbox/players.cpp#L1028)

The player path offsets height by the minimum Havok radius. With source −1 it skips searching around another unit, then requests position fixing. The requested coordinates alone cannot establish the final origin. [Trace](placement.md).

### Position writes when physics is unavailable

Source trace of [`unit_fix_position`](../../tu/objectslibxbox/units.cpp#L6924). This file also has a [separately tested boost calculation](impact-reviews.md#boost-and-the-collision-profile).

With Havok active the player placement path needs an eligible body and can retry the search with a larger radius. Without Havok, a supplied destination can be written directly while the function still returns false. [Trace](placement.md).

### Motor changes during object movement

**Understood** · [`mover_move`](../../tu/objectslibxbox/mover.cpp#L65)

A move callback can return a replacement program. The 64-bit path reacquires object state after the callback before handling the transition and a valid motor request. This describes the move phase only. [Trace](biped-motion.md).

### Which program receives an update

**Understood** · [`motor_system_update`](../../tu/objectslibxbox/motor_system.cpp#L205)

During mover post-update the motor checks interruption and updates actions before rereading the current program. An action can therefore change which update callback runs. Movement is dispatched separately. [Trace](biped-motion.md).

### Task resolution within the current motor program

**Understood** · [`find_task_definition`](../../tu/objectslibxbox/motor_programs.cpp#L933)

Task lookup scans the selected program’s list and takes the first matching ID. Repeated IDs across programs prevent global lookup by number alone. The table does not establish which program an object is using. [Trace](motor-tables.md).

### Character support state and fall timing

**Understood** · [`c_character_physics_component::update`](../../tu/blamlibxbox/character_physics.cpp#L701)

Motor pre-update passes inputs to the active physics mode. The ground motor later counts unsupported updates from the component flags. A fresh contact evaluation can change those flags in the move phase, so one unsupported sample does not prove an airborne transition. [Trace](biped-motion.md).

### Forwarding the world step

**Understood** · [`phys_world::step_delta_time`](../../tu/hkdynamics/hkWorld.cpp#L408)

The game supplies the tick length and sets its in-progress flag around the world call. The world forwards the step to its selected simulation. The selected implementation and its result matter before inferring which stages ran. [Trace](havok-contacts.md).

### Stage order within a simulation step

**Understood** · [`phys_simulation::step_delta_time`](../../tu/hkdynamics/hkSimulation.cpp#L107)

The world step enters integration, collision and time advancement in that order on the success path. A failed stage can prevent later work. The trace covers the base implementation. [Trace](havok-contacts.md).

### Recording an added contact

**Understood** · [`contact_point_added_callback`](../../tu/blamlibxbox/havok_listeners.cpp#L233)

The listener checks rejection, body validity and manifold type. The component helper resolves the other component or world geometry and updates the stored point for the callback side. This alone cannot establish damage. [Trace](havok-contacts.md).

### How a cold dispatcher gets its collision handlers

**Understood** · [`register_all_agents`](../../tu/hkcollide/hkAgentRegisterUtil.cpp#L38)

The initialiser adds the user shape relationship and invokes registration in order. Later pair-specific entries can replace inherited ones. A cached dispatcher can bypass this sequence. Only selected registrations were replayed in isolation. [Trace](collision-dispatch.md).

### Default timeout for actor controls

**Understood** · [`simulation_actor_control_timeout`](../../tu/networkinglibxbox/network_configuration.cpp#L405)

The default is two seconds. The receiving actor compares the age of its cached control against the configured duration in ticks. A different tick rate changes the boundary, so a fixed tick count is insufficient. [Trace](actor-controls.md).

### Pending control while a packet is being built

**Understood** · [`build_outgoing_requests`](../../tu/networkinglibxbox/replication_control_view.cpp#L188)

The outgoing view considers relevance and elapsed time. A write rollback retains pending motion on the channel. The receiving side populates a pending slot consumed on retrieval. Delivery under packet loss remains untested. [Trace](actor-controls.md).

### Admitting an actor control to a simulation update

**Understood** · [`simulation_build_player_and_actor_update`](../../tu/networkinglibxbox/simulation.cpp#L186)

A running world includes a slot only when control generation succeeds. Before-game application uses the valid mask and captured unit index and checks object type. An allocated slot alone cannot prove control was applied. [Trace](actor-controls.md).

### Fire and impact reporting, with a separate actor creation trace

**Verified** · [`simulation_action_weapon_fire`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2105)

The [event fixture](shot-registration.md) checked owner and gunner control, grouped target references, local queuing and world or attached impact reports.

The actor observation remains a source trace starting at [`simulation_action_actor_create`](../../tu/networkinglibxbox/simulation_game_action.cpp#L972). On the eligible type 5 path the action requests object creation, obtains a slot and marks active control before requesting component bit 14. A remote peer still needs to receive and bind the controller. [Trace](actor-controls.md).

### Meaning of the controller update fields

**Understood** · [`simulation_game_units_set_predicted_controller`](../../tu/networkinglibxbox/simulation_game_units.cpp#L2521)

Component 14 carries slot, squad and starting location under generic packet field names. The receiver stores the slot in the player identifier field. A later local binding step still needs a free slot. [Trace](actor-controls.md).

### Sampling movement for replication

**Understood** · [`object_handle_update`](../../tu/networkinglibxbox/simulation_game_objects.cpp#L453)

The unit passes the low mask bits to the object sampler. Unparented velocity samples are limited and tested per component before encoding, which separately treats magnitudes below 0.03 as zero. A detected change can therefore arrive as zero. [Trace](position-corrections.md).
