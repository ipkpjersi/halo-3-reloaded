# From driver input to the next physics tick

Run `python -B port/tools/tests/vehicle_handling.py` from the repository root. The [driver](../../port/tools/tests/vehicle_handling.py) extracts functions from five production files. The [cases](../../port/tools/tests/vehicle_handling.cpp) call jeep and tank physics updates at synthetic rates of 30 and 60 ticks per second. [Stand-ins](../../port/tools/tests/vehicle_stubs.h) provide the vehicle, time, gearing, straight wheel frames, identity inertia, contact state and forces. They capture velocity writes without simulating a world. Each rating applies only to the named decision.

## Starting the update

### Vehicle control and physics eligibility

**Understood** · [`vehicle_program_update`](../../tu/objectslibxbox/vehicle_motor_program.cpp#L963)

On the enabled physics path, a parent can send the vehicle to rest. For an eligible unparented vehicle the program runs [`update_control`](../../tu/objectslibxbox/vehicle_motor_program.cpp#L996) before deciding whether to take the resting path. The active path can clear throttle and restore facing. It needs a successful [`havok_vehicle_physics_instance_new`](../../tu/objectslibxbox/vehicle_motor_program.cpp#L1032) and vehicle flag bit 2 clear to dispatch [`update_physics`](../../tu/objectslibxbox/vehicle_motor_program.cpp#L1034). Engine scales, suspension and airborne accounting follow inside the successful initialization block. No resting or parented state is simulated here.

### Selecting a vehicle physics implementation

**Understood** · [`c_vehicle_type_component::update_physics`](../../tu/objectslibxbox/vehicle_type_component.cpp#L145)

The switch uses the runtime vehicle type and hands the same instance to the [`get_type_human_tank`](../../tu/objectslibxbox/vehicle_type_component.cpp#L150) path for 0 or [`get_type_human_jeep`](../../tu/objectslibxbox/vehicle_type_component.cpp#L153) for 1. The implementations below write different wheel requests before entering a shared physics update. The fixture starts inside those implementations and supplies the prior control state.

## Driving

### Opposing input, braking and delay before damping

**Verified** · [`c_vehicle_braking_counter::update`](../../tu/objectslibxbox/vehicle_utilities.cpp#L336)

The jeep calls [`vehicle_compute_throttle1d`](../../tu/objectslibxbox/vehicle_utilities.cpp#L298). It takes the planar input magnitude, caps it at one, supplies the sign from the forward axis, then applies throttle scale. Pure lateral input gives zero. With scale one, (−0.6, 0.8) gives −1.

The counter sees opposing motion only above speed 1 with a nonzero forward input. While velocity stays forward at 2, the [`is_braking`](../../tu/objectslibxbox/vehicle_utilities.cpp#L367) test holds on updates 1–14 at 30 Hz and 1–29 at 60 Hz. The next update reaches half a second and allows reverse. Control mask 2 holds the brake beyond that time. At speed exactly 1 the opposing-input counter clears. This is distinct from the jeep's [`e_braking`](../../tu/objectslibxbox/vehicle_type_human_jeep.cpp#L57) mask 0x800. A slowing vehicle can reverse sooner than this constant-speed example.

The [`c_vehicle_stop_counter::update`](../../tu/objectslibxbox/vehicle_utilities.cpp#L309) path uses the stored translational speed, unlike the brake counter's velocity getter. With no input or forced braking, at least one gripping point and speed at most 1.75, the count advances. At speed exactly 1.75 and nonzero throttle scale, [`calculate_fraction`](../../tu/objectslibxbox/vehicle_utilities.cpp#L322) still gives zero. Below that boundary the count must exceed the rounded 0.45-second delay. The jeep reads it before incrementing. With a fresh counter the first observed reduction was on update 16 at 30 Hz and 29 at 60 Hz.

### Torque curve, gear timing and load feedback

**Verified** · [`vehicle_engine_update`](../../tu/objectslibxbox/vehicle_engine.cpp#L146)

The [`vehicle_engine_get_desired_gear`](../../tu/objectslibxbox/vehicle_engine.cpp#L78) upshift requires elapsed time strictly above the configured delay, normalized RPM strictly above the upshift fraction and enough throttle. In the fixture, 80% RPM, full throttle, a 75% threshold and a half-second delay first start the clutch on update 17 at 30 Hz or 32 at 60 Hz. The 0.05-second clutch interval truncates to 1 or 3 ticks, respectively, with the shift completing on update 18 or 35. A change from first to reverse bypasses that clutch wait.

The [`vehicle_get_torque_from_torque_curve_definition`](../../tu/objectslibxbox/vehicle_engine.cpp#L47) test uses maximum RPM 100, peak torque 10 at 50 RPM and exponent 2. At 75 RPM the descending curve yields 4.9. At 150 RPM the overrun line yields 1. A separate zero-curve case supplies wheel load on update one and observes RPM drop from 50 to 49 on update two. These are controlled inputs, independent of map tuning.

### Jeep wheel requests and contact feedback

**Verified** · [`c_vehicle_type_human_jeep::update_physics`](../../tu/objectslibxbox/vehicle_type_human_jeep.cpp#L88)

The gearbox gets signed input for direction and absolute input for engine update. Braking requests zero wheel speed. Otherwise the request is RPM times the selected ratio. The fourth wheel receives the same forward speed request as the first before contact resolution. After the shared update the jeep stores [`load_torque`](../../tu/objectslibxbox/vehicle_type_human_jeep.cpp#L130) and clears [`up_ticks`](../../tu/objectslibxbox/vehicle_type_human_jeep.cpp#L138) if no point touched ground. Continuous loss of all contacts prevented the tested upshift.

The selector parameter named `airborne` receives [`driver_object_index`](../../tu/objectslibxbox/vehicle_type_human_jeep.cpp#L100) compared with −1. At half RPM with more than one second on the idle counter, zero input retained first gear with a driver and selected neutral without one. The low-RPM branch can still select neutral. This describes the current call and leaves the original intent open.

### Tank differential and tread direction

**Verified** · [`c_vehicle_type_human_tank::update_physics`](../../tu/objectslibxbox/vehicle_type_human_tank.cpp#L270)

The tank supplies throttle magnitude and locks the selector's powered gear choice. Its control pass already sets [`m_engine.gear`](../../tu/objectslibxbox/vehicle_type_human_tank.cpp#L228). The test supplies that gear and differential. [`compute_tread_speeds`](../../tu/objectslibxbox/vehicle_type_human_tank.cpp#L67) uses the direction-specific limit. With wheel speed 5, positive half turn gives left 0 and right 5. Full turn gives −5 and 5. Reversing turn swaps the signs. Reverse gear at −5 and positive half turn gives −5 and 0. Even point indices receive left speed, odd indices right speed. Actual rotation depends on traction.

## Shared physics

### Wheel status bits, platform velocity and damping

**Verified** · [`havok_vehicle_physics_update`](../../tu/blamlibxbox/havok_vehicle_physics.cpp#L782)

The game clears the [`friction_points`](../../tu/blamlibxbox/havok_vehicle_physics.cpp#L286) array during initialization. The fixture supplies fresh contact decisions. The output [`grounded`](../../tu/blamlibxbox/havok_vehicle_physics.cpp#L855) mask has a **clear** bit for a touching, non-sliding point. Point 0 sliding and point 2 off the ground produced mask 5. Four sliding points produced 15 and cleared the stop counter. The individual point's `grounded` field has a different meaning. A wheel can touch the ground and slide at the same time.

With damping enabled, the update subtracts mover velocity, integrates force and torque, applies horizontal linear damping and yaw damping, then restores mover motion. With a supplied platform speed of 10 and vehicle speed of 13, full damping left 10 and preserved vertical speed 4. Without a platform the horizontal reduction was capped at 270 times the tick length. The yaw reduction was capped at 18 times the tick length. The test separately rejected damping through the compute result and observed the force contribution alone.

**Boundary.** The actual [`havok_vehicle_physics_compute`](../../tu/blamlibxbox/havok_vehicle_physics.cpp#L419) return requires [`grounded_count`](../../tu/blamlibxbox/havok_vehicle_physics.cpp#L737) above half the active count, enough upright orientation, friction points and no moving-object veto. The synthetic platform case isolates the velocity calculation by forcing acceptance. It cannot establish that a particular moving surface permits damping. Surface queries, friction coefficients, steering geometry, body activation and motion over a map remain open.
