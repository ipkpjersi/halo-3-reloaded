// Real trigger, timing, consumption and dispatch. Each case starts with fresh data.
// The original bodies include target compiler padding locals and an unused reload argument.
#pragma clang diagnostic push
// The original plasma pistol conditions intentionally combine && and ||.
#pragma clang diagnostic ignored "-Wlogical-op-parentheses"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wunused-variable"
#include <initializer_list>
struct real_euler_angles2d { float yaw, pitch; };
struct real_point3d { float x,y,z; };
struct real_vector3d { float i,j,k; };
#include "decisions.inc"
#pragma clang diagnostic pop

constexpr unsigned short down = 1<<_weapon_control_trigger_down_0, held = 1<<_weapon_control_trigger_held_0;

void reset(long hz=30) {
    world = World{};
    launch = Launch{};
    projectile_def = {};
    vehicle_def = {};
    global_tag_instances[11].definition = &vehicle_def;
    game_globals->options.simulation_type = 1;
    ticks = {100,hz,1.f/hz};
    world.model_def.targets={1,&world.target};
    world.obj_def.model.index=1;
    trigger.charging_effect=trigger.charging_damage=trigger.charging_damage_response=NONE;
    trigger.release_effect=trigger.release_damage=NONE;
    g_network_configuration = {0,.75f,0,.1f};
    world.headers[gun] = {&w,2};
    world.headers[partner] = {&world.other,2};
    world.headers[owner] = {&world.unit,0};
    world.headers[4] = {&world.parent,1};
    w.item.object.definition_index = 10;
    w.item.object.animation.offset = NONE;
    w.item.object.parent_object_index = owner;
    w.item.inventory_flags = 2;
    w.item.owner_relation = 1;
    w.item.unit_object_index = owner;
    w.item.object.object_type = 2;
    w.tracked_object_index = w.overheated_effect_index = NONE;
    world.unit.object.definition_index = 11;
    world.unit.object.parent_object_index = world.unit.unit.gunner_object_index = NONE;
    world.unit.unit.player_index = 6;
    world.unit.unit.actor_index = world.unit.unit.targeting.target_object_index = NONE;
    world.unit.unit.current_weapon_set.weapon_indices[1] = NONE;
    for (auto &slot : world.unit.unit.weapon_object_indices) slot=NONE;
    world.unit.unit.weapon_object_indices[0] = gun;
    world.unit.unit.secondary_weapon_index = NONE;
    world.unit.unit.current_weapon_indices[1] = NONE;
    world.other.definition_index = w.definition_index;
    def.trigger_count = def.barrel_count = def.magazines.count = 1;
    def.magazines.data[0].rounds_loaded_maximum = 60;
    def.overheated_effect = NONE;
    def.overheated_threshold = 1;
    def.heat_detonation_threshold = 1;
    mag.rounds_loaded = 30;
    for (int i=0; i<2; ++i) {
        auto &d = def.barrels[i];
        d.rounds_per_second_lower = d.rounds_per_second_upper = 10;
        d.minimum_rounds = d.rounds_per_shot = d.projectile_count = 1;
        d.projectile_index = 20+i;
        d.crate_index = d.secondary_projectile_index = d.damage_effect_index = NONE;
        d.firing_effect_count = 1;
        d.firing_effects = &world.effects;
        w.triggers[i].charging_effect_index = NONE;
    }
    trigger.barrel_index = 1;
    world.effects.shot_count_lower_bound = world.effects.shot_count_upper_bound = 1;
    for (int i=0; i<4; ++i) {
        world.effects.effects[i].index = 40+i;
        world.effects.damage_effects[i].index = world.effects.rider_damage_effects[i].index = NONE;
    }
}

void update(unsigned short buttons, float analog=0) {
    ++ticks.time;
    weapon_owner_update(gun,{buttons},analog);
    weapon_update(gun);
}

void step(unsigned short buttons, float analog=0) {
    update(buttons,analog);
    weapons_fire_barrels();
}

void check_dispatch() {
    reset();
    assert(!weapons_is_stowed(gun) && !weapons_unit_is_dual_wielding(owner));
    w.item.owner_relation=3;
    assert(weapons_is_stowed(gun));
    world.unit.unit.current_weapon_indices[1]=1;
    assert(weapons_unit_is_dual_wielding(owner));
    world.unit.unit.current_weapon_indices[0]=NONE;
    assert(!weapons_unit_is_dual_wielding(owner));
    reset();
    update(down);
    assert(world.state_updates==1 && mag.rounds_loaded==29 && world.calls==0);
    assert(w.weapon_flags.test(0) && (b.flags & 2) && b.shot_count==1);
    weapons_fire_barrels();
    assert(world.calls==1 && !w.weapon_flags.test(0) && !(b.flags & 2));
    weapons_fire_barrels();
    assert(world.calls==1);
    step(held);
    assert(world.calls==1);
}

// The cadence assertions use real update calls, including the release/recovery path.
void check_controls() {
    for (int hz : {30,60}) {
        reset(hz);
        for (int i=0; i<hz; ++i) {
            step(i ? held : down);
            int expected=1+i/(hz/10);
            assert(world.calls==expected && launch.spawned==expected && launch.updates==expected);
        }
        assert(mag.rounds_loaded==20);
        reset(hz);
        bd.shots_minimum = bd.shots_maximum = 3;
        step(down);
        for (int i=1; i<hz; ++i) step(0);
        assert(launch.spawned==3 && launch.updates==3 && mag.rounds_loaded==27);
        reset(hz);
        trigger.behavior = 1;
        step(0); // arm
        for (int i=0; i<hz; ++i) step(down);
        assert(launch.spawned==1 && launch.updates==1);
        step(0);
        step(down);
        assert(launch.spawned==2 && launch.updates==2);
        reset(hz);
        w.ready_ticks = 2;
        step(down);
        assert(world.calls==0);
        step(down);
        assert(world.calls==1);
        reset(hz);
        step(down | (1<<_weapon_control_busy));
        assert(world.calls==0);
        step(down | (1<<_weapon_control_autofire));
        assert(world.calls==0);
        step(down);
        assert(world.calls==1);

        for (int depth : {126,127,249,250,255}) {
            reset(hz);
            def.barrel_count = 2;
            trigger.behavior = 2;
            trigger.autofire_threshold = .5f;
            trigger.autofire_time = .1f;
            for (int i=0; i<hz/10; ++i) {
                step(0,depth/255.f);
                assert(!world.calls);
            }
            step(0,depth/255.f);
            assert(launch.updates==1 && world.last_barrel==(depth>=127));
            for (int i=0; i<hz/2; ++i) step(0,depth/255.f);
            assert(world.calls==1);
        }
    }
    for (int depth : {20,21}) {
        reset();
        trigger.behavior = 2;
        trigger.autofire_time = 1;
        step(0,depth/255.f);
        step(0,0);
        assert(launch.updates==(depth>20));
    }
    reset();
    world.paired = true;
    world.other.barrels[0].state_1 = 1;
    step(down);
    assert(!world.calls);
    world.other.barrels[0].active = 1;
    step(held);
    assert(world.calls==1);
    reset();
    def.barrel_count = 2;
    bd.flags = 1<<10;
    w.barrels[1].state_1 = 2;
    w.barrels[1].ticks = 1;
    step(down);
    assert(!world.calls);
    step(held);
    assert(world.calls==1);
}

void check_commit() {
    // Try every combination at both gates. Vary the minimum separately from rounds_per_shot.
    for (int loaded=0; loaded<=6; ++loaded)
    for (int minimum=1; minimum<=3; ++minimum)
    for (int required=1; required<=3; ++required)
    for (int mask=0; mask<16; ++mask) {
        reset();
        const bool partial=mask&1, consume=mask&2, force=mask&4, catchup=mask&8;
        w.item.inventory_flags = consume ? 2 : 0;
        bd.flags = partial ? 4 : 0;
        bd.minimum_rounds = minimum;
        bd.rounds_per_shot = required;
        mag.rounds_loaded = loaded;
        b.fire_time = catchup ? 2.25f : 0.f;
        bool enough = loaded>=required && (partial || loaded>=minimum);
        assert(weapon_barrel_can_fire(gun,0,true)==enough);
        assert(weapon_barrel_can_fire(gun,0,false));
        weapon_barrel_fire(gun,0,force);
        int count = !enough && !force ? 0 : catchup && (force || loaded>=3*minimum || loaded<minimum) ? 3 : 1;
        assert(world.state_updates==(count>0) && world.empty==(count==0));
        assert(b.value==count && b.shot_count==(count>0));
        assert(b.extra_shots==(count ? count-1 : 0));
        assert(w.prediction_ticks==0);
        int remaining = loaded - (consume ? minimum*count : 0);
        assert(mag.rounds_loaded==MAX(0,remaining));
        weapons_fire_barrels();
        assert(world.calls==(count>0));
        assert(launch.spawned==count && launch.updates==count && b.extra_shots==0);
        assert(launch.notices==(count>0));
        for (int i=0; i<count; ++i) assert(launch.initial[i].shot_id==101);
    }
    reset();
    mag.rounds_loaded = 0;
    step(down);
    assert(world.empty==1 && (b.flags & 64) && world.effect==42 && !world.calls);
    assert(!weapon_barrel_can_fire(gun,0,false));
    step(down);
    assert(b.state_1==3 && world.empty==1);
    mag.rounds_inventory = 1;
    step(0);
    assert(world.reloads==1 && !(b.flags & 64));
    reset();
    mag.rounds_loaded = 0;
    bd.prediction_type = 1;
    step(down);
    assert(!world.empty && (b.flags & 64) && !world.calls);
    reset();
    def.reload_interrupt_mode = 1;
    mag.state = 1;
    mag.ticks = mag.fire_id = 3;
    step(down);
    assert(world.calls==1 && mag.state==5 && mag.pending_reload==30 && world.interrupts==4);
    reset();
    bd.magazine_index = NONE;
    mag.rounds_loaded = 0;
    step(down);
    assert(world.calls==1 && mag.rounds_loaded==0);
    reset();
    world.headers[owner].object_type = 1;
    def.m_flags.set(_weapon_definition_cannot_fire_while_boosting,true);
    world.boosting = true;
    assert(!weapon_barrel_can_fire(gun,0,false));
    weapon_barrel_fire(gun,0,true);
    assert(mag.rounds_loaded==30 && world.empty==1);
    reset();
    w.age = 1;
    def.m_flags.set(_weapon_definition_cannot_fire_at_maximum_age,true);
    assert(weapon_has_infinite_ammo(gun));
    step(down);
    assert(world.empty==1 && !world.calls);
    world.unlimited = true;
    assert(!weapon_has_infinite_ammo(gun) && weapon_get_age(gun)==0);
}

void check_side_effects() {
    for (float roll : {.49f,.5f}) {
        reset();
        def.misfire_start = .5f;
        def.misfire_chance = 1;
        w.age = .75f;
        bd.heat_recovery_threshold = .25f;
        world.roll = roll;
        update(down);
        // Check both launch requests before dispatch consumes them.
        bool queued=roll>=.5f;
        assert(w.weapon_flags.test(0)==queued && bool(b.flags&2)==queued);
        assert(!launch.attempts && !launch.notices);
        weapons_fire_barrels();
        assert(launch.notices==queued && launch.spawned==queued && launch.updates==queued);
        assert(!w.weapon_flags.test(0) && !(b.flags&2));
        assert(mag.rounds_loaded==29 && b.shot_count==1 && w.heat==.25f);
        assert(w.game_time_last_fired==ticks.time && world.state_updates==1);
        assert(world.message==(roll<.5f ? 3 : 1));
        assert(world.effect==(roll<.5f ? 41 : 40));
        assert(world.calls==(roll>=.5f));
    }
    reset();
    w.prediction_ticks = 2;
    w.predicted_age = .5f;
    mag.predicted_rounds_loaded = 17;
    mag.predicted_rounds_inventory = 90;
    step(0);
    assert(w.age==0 && mag.rounds_loaded==30);
    step(down);
    assert(w.age==.5f && mag.rounds_loaded==16 && mag.rounds_inventory==90);
    reset();
    w.heat = 1;
    def.heat_recovery_threshold = .5f;
    def.heat_loss_per_second = 7.5f;
    step(down);
    step(down);
    assert(w.heat==.5f && w.weapon_flags.test(1) && world.calls==0);
    step(down);
    assert(!w.weapon_flags.test(1) && world.calls==1);
    reset();
    bd.rounds_per_second_lower = 60;
    step(down);
    assert(b.value==3 && b.shot_count==1 && mag.rounds_loaded==27 && world.calls==1);
    reset();
    world.unit.object.parent_object_index = 4;
    world.parent.unit.gunner_object_index = 5;
    world.unit.unit.gunner_object_index = 6;
    assert(weapon_get_projectile_owner_unit_index(gun)==6);
    world.unit_def.flags = 1<<26;
    assert(weapon_get_projectile_owner_unit_index(gun)==5);
    world.parent.unit.gunner_object_index = NONE;
    assert(weapon_get_projectile_owner_unit_index(gun)==4);
}

void check_launch();
void check_network();
void check_reload();
void check_ready();
void check_charge();
void check_targeting();

#ifndef TRIGGER_TO_SCORE
int main() {
    check_dispatch();
    check_controls();
    check_commit();
    check_side_effects();
    check_launch();
    check_network();
    check_reload();
    check_ready();
    check_charge();
    check_targeting();
    std::puts("Trigger, reload, 1008 ammo combinations, timing, charge, targeting and launch passed");
}
#endif

void check_launch() {
    reset();
    bd.projectile_count=3;
    bd.flags=(1<<18);
    bd.tracer_frequency=1;
    bd.error_minimum=.125f;
    bd.error_lower=.25f;
    bd.error_upper=.75f;
    bd.error_rate_b=15;
    b.rate_fraction=1;
    launch.adjust_position=true;
    launch.motion={2,7,0};
    world.unit.object.physics_flags=8;
    launch.early={1,3,4};
    step(down);
    assert(launch.spawned==3 && launch.notices==1 && launch.updates==3);
    assert(mag.rounds_loaded==29 && launch.cone_calls==3 && launch.aim_calls==1);
    assert(launch.cone_min==.125f && launch.cone_max==.5f);
    for (int i=0; i<3; ++i) {
        auto &p=launch.placements[i];
        auto &shot=launch.projectiles[i];
        assert(p.definition==20 && p.owner==owner && p.source.index==owner);
        assert((p.flags&4) && p.position.x==9 && p.forward.i==1);
        assert(p.linear_velocity.i==2 && p.linear_velocity.j==3 && p.linear_velocity.k==4);
        assert(shot.weapon_index==gun && shot.damage_scale==1 && shot.shot_id==101);
        assert(launch.initial[i].shot_id==101 && launch.initial[i].damage_scale==1);
        assert(bool(shot.flags.m_storage&2)==(i==1));
    }
    reset();
    bd.flags=1<<5;
    world.paired=true;
    bd.dual_damage_scale=.75f;
    launch.motion={-5,0,0};
    step(down | 128);
    assert(launch.cone_calls==0 && launch.projectiles[0].damage_scale==.75f);
    assert(launch.placements[0].linear_velocity.i==0);
    reset();
    bd.flags=1;
    world.unit.unit.targeting={{4},{3},.5f};
    step(down);
    assert(launch.aim_calls==0 && launch.projectiles[0].targeting_data.object_index==4);
    assert(launch.projectiles[0].targeting_data.model_target_index==3);
    reset();
    world.headers[owner].object_type=1;
    vehicle_def.flags=1<<11;
    step(down);
    assert(launch.projectiles[0].parent_unit_index==gun);
    reset();
    world.unit.unit.player_index=NONE;
    world.unit.unit.actor_index=0;
    launch.aim_ok=false;
    step(down);
    assert(!launch.notices && !launch.spawned && mag.rounds_loaded==29);
    reset();
    launch.fail=true;
    step(down);
    assert(launch.notices==1 && launch.attempts==1 && !launch.updates && mag.rounds_loaded==29);
    assert(!w.weapon_flags.test(0));
    reset();
    bd.projectile_index=NONE;
    bd.damage_effect_index=88;
    step(down);
    assert(launch.areas==1 && !launch.notices && !launch.spawned);
    for (bool blocked : {false,true}) {
        reset();
        bd.projectile_index=NONE;
        bd.crate_index=27;
        bd.crate_velocity=8;
        launch.block_crate=blocked;
        step(down);
        assert(launch.spawned==!blocked && launch.replicated==!blocked && !launch.updates);
        if (!blocked) assert(launch.placements[0].definition==27 && launch.placements[0].linear_velocity.i==8);
    }
    reset();
    launch.markers=3;
    bd.flags=(1<<3)|(1<<12);
    step(down);
    assert(launch.spawned==1 && launch.placements[0].position.x==1);
    reset();
    launch.markers=2;
    bd.flags=1<<3;
    bd.projectile_count=2;
    b.fire_time=1;
    step(down);
    // The extra-shot multiplier is cleared when the first selected marker consumes it.
    assert(launch.spawned==6 && launch.notices==1 && mag.rounds_loaded==28);
    for (int i=0; i<6; ++i) assert(launch.placements[i].position.x==(i>=4));
    reset();
    def.barrel_count=2;
    w.queued_projectile_count=3;
    bd.projectile_count=2;
    def.barrels[1].secondary_projectile_index=22;
    step(down);
    assert(!w.queued_projectile_count && launch.spawned==6 && launch.placements[5].definition==21);
    bd.secondary_projectile_index=23;
    for (int i=0;i<3;++i) step(held);
    assert(launch.spawned==8 && launch.placements[6].definition==23);
    reset();
    b.flags=1<<5;
    bd.projectile_count=2;
    bd.distribution_function=1;
    bd.spread_angle=.2f;
    step(down);
    assert(std::fabs(launch.placements[0].forward.j+std::sin(.1f))<.00001f);
    assert(std::fabs(launch.placements[1].forward.j-std::sin(.1f))<.00001f);
}

void check_network() {
    for (int mode : {1,4,5})
    for (int type : {0,1,2})
    for (bool force : {false,true}) {
        reset();
        simulation.options.simulation_type=mode;
        bd.prediction_type=type;
        bd.damage_effect_index=90;
        weapon_fire_barrels(gun,nullptr,0,force,0);
        bool local=mode==1 || type==1 || (type==2 && (mode==4 || force)) || (mode==5 && force);
        bool event=mode!=1 && type!=1;
        assert(launch.spawned==local && launch.updates==local && launch.notices==local);
        assert(launch.events==event && launch.queued==(event && mode==5 && !force));
        assert(launch.replicated==(mode==5 && force && type==0));
        assert(launch.areas==(mode==1 || (mode==5 && force)));
    }
    reset();
    simulation.options.simulation_type=5;
    bd.prediction_type=2;
    step(down);
    assert(mag.rounds_loaded==29 && launch.queued && !launch.spawned && !w.weapon_flags.test(0));
    s_predicted_weapon_fire_data inputs[2]{};
    inputs[0].projectile_id=1;
    inputs[0].impact_valid=true;
    inputs[0].impact_position={3,4,0};
    inputs[1].projectile_id=0;
    inputs[1].conical_valid=true;
    inputs[1].conical_random_seed=123;
    bd.projectile_count=2;
    launch.return_seed=true;
    weapon_fire_barrels(gun,inputs,2,true,0);
    assert(mag.rounds_loaded==29 && launch.spawned==2 && launch.notices==1 && !launch.queued);
    assert(launch.placements[0].forward.i==1 && launch.placements[1].forward.i==.6f && launch.placements[1].forward.j==.8f);
    assert(launch.has_seed[0] && launch.seeds[0]==123 && !launch.has_seed[1]);
    assert(launch.results==2 && launch.reported[1].projectile_id==1 && launch.reported[1].conical_valid);
    assert(launch.reported[1].conical_random_seed==701 && !launch.reported[1].impact_valid);
    reset();
    simulation.options.simulation_type=4;
    bd.prediction_type=2;
    bd.projectile_count=18;
    launch.return_seed=true;
    step(down);
    assert(launch.updates==18 && launch.results==16 && launch.reported[15].projectile_id==15);
}

void check_reload() {
    auto &md = def.magazines.data[0];
    auto &other = world.other.magazines[0];
    for (int hz : {30,60}) {
        for (int offset : {-1,0,1}) {
            reset(hz);
            mag.rounds_loaded=0;
            mag.rounds_inventory=12;
            md.rounds_reload=9;
            assert(weapon_magazine_start_or_continue_reload(gun,0));
            const auto remaining=hz/10+offset;
            mag.fire_id=remaining;
            w.time_184=remaining;
            weapon_interrupt_reload_and_clear_timer(gun,1,true);
            assert(!weapon_reloading(gun,0,nullptr));
            assert(mag.rounds_loaded==(offset>0 ? 0 : 9));
            assert(mag.rounds_inventory==(offset>0 ? 12 : 3));
            assert(w.time_184==(offset>0 ? remaining : 0));
        }
        reset(hz);
        mag.rounds_loaded=0;
        md.rounds_recharged=7;
        for (int i=1; i<=hz; ++i) {
            step(0);
            assert(mag.rounds_loaded==7*i/hz);
        }
        reset(hz);
        simulation.options.simulation_type=4;
        bd.prediction_type=1;
        mag.predicted_rounds_loaded=25;
        step(down);
        assert(w.prediction_ticks==hz/10 && mag.rounds_loaded==29);
        for (int i=1; i<hz/10; ++i) step(0);
        assert(mag.rounds_loaded==29);
        step(0);
        assert(mag.rounds_loaded==25 && !w.prediction_ticks);
        g_network_configuration.weapon_ticks_seconds=20;
        weapon_set_state_update_timer(gun);
        assert(w.prediction_ticks==255);
    }

    reset();
    world.unit.unit.weapon_object_indices[1]=partner;
    mag.rounds_inventory=3;
    other.rounds_inventory=9;
    assert(weapon_get_rounds_inventory(gun,0,true)==3);
    assert(weapon_get_rounds_inventory(gun,0,false)==12);
    assert(!weapon_take_inventory_rounds(gun,0,13));
    assert(mag.rounds_inventory==3 && other.rounds_inventory==9);
    md.rounds_reload=8;
    mag.rounds_loaded=52;
    assert(weapon_magazine_start_or_continue_reload(gun,0));
    assert(mag.ticks==6 && mag.fire_id==3);
    step(0);
    step(0);
    assert(mag.rounds_loaded==52);
    step(0);
    assert(mag.rounds_loaded==60 && mag.rounds_inventory==0 && other.rounds_inventory==4);
    assert(w.time_184==2);
    world.other.definition_index=12;
    assert(weapon_get_rounds_inventory(gun,0,false)==0);
    for (int i=0;i<5;++i) step(0);
    assert(mag.state==0 && !weapon_reloading(gun,-1,nullptr));
    reset();
    world.unlimited=true;
    md.rounds_reload=20;
    mag.rounds_loaded=41;
    step(down);
    assert(mag.rounds_loaded==40);
    weapon_magazine_update_reload(gun,0);
    assert(mag.rounds_loaded==60 && mag.rounds_inventory==0);
    reset();
    mag.rounds_loaded=10;
    mag.rounds_inventory=5;
    md.flags=1;
    md.rounds_reload=9;
    weapon_magazine_update_reload(gun,0);
    assert(mag.rounds_loaded==5 && mag.rounds_inventory==0);

    reset();
    def.reload_interrupt_mode=1;
    mag.rounds_inventory=5;
    md.rounds_reload=1;
    assert(weapon_magazine_start_or_continue_reload(gun,0) && mag.state==2);
    for (int i=0; i<6; ++i) step(0);
    assert(mag.state==4 && world.reloads==1 && mag.rounds_loaded==30);
    assert(weapon_magazine_start_or_continue_reload(gun,0) && mag.state==3);
    for (int i=0; i<3; ++i) step(0);
    assert(mag.rounds_loaded==31);
    mag.pending_reload=2;
    mag.state=5;
    assert(!weapon_magazine_start_or_continue_reload(gun,0));
    reset();
    simulation.options.simulation_type=5;
    world.unit.unit.player_index=7;
    assert(!weapon_submit_reload_action(gun,0,false));
    assert(weapon_submit_reload_action(gun,0,true));
    world.unit.unit.player_index=6;
    assert(weapon_submit_reload_action(gun,0,false));
    reset();
    bd.amount_a=.125f;
    w.age=.875f;
    step(down);
    assert(w.age==1 && world.state_updates==2);
}

void check_ready() {
    for (int i=-128; i<=127; ++i) {
        reset();
        unsigned short controls=down;
        if (units_weapon_update_positive((signed char)i)) controls |= 1<<_weapon_control_autofire;
        step(controls);
        assert(launch.spawned==(i<=0));
        if (i>0) {
            step(down);
            assert(launch.spawned==1);
        }
    }
    for (int mode=0; mode<=7; ++mode) {
        reset();
        def.reload_interrupt_mode=mode;
        assert(units_weapon_update_can_interrupt_reload(gun)==(mode==1));
    }
    // Network initialiser values. A loaded configuration may replace these.
    for (int hz : {30,60}) {
        reset(hz);
        simulation.options.simulation_type=4;
        g_network_configuration={.1f,.66f,.1f,1.f};
        bd.prediction_type=2;
        step(down);
        assert(w.prediction_ticks==hz);
        auto ready=[] { return weapon_barrel_is_ready_to_fire(gun,0,nullptr,nullptr,nullptr,nullptr,nullptr); };
        assert(ready()); // 10/s is right at the 100 ms minimum
        bd.rounds_per_second_lower=5;
        int first=hz==30 ? 3 : 7;
        b.active=first-1;
        assert(!ready());
        b.active=first;
        assert(ready());
        bool fire=false, exhausted=false, blocked=false;
        assert(!weapon_barrel_can_fire_this_tick(gun,0,&fire,&exhausted,&blocked));
    }
    for (int hz : {30,60})
    for (int age : {0,1})
    for (int active=0; active<=12; ++active)
    for (int left=0; left<=8; ++left) {
        reset(hz);
        bd.recovery_time=.4f;
        bd.recovery_fraction=.5f;
        def.heat_rate_scale=2;
        w.age=age*.5f;
        b.value=2;
        b.state_1=2;
        b.active=active;
        b.ticks=left;
        long shots=-1, remaining=-1, recovery=-1, elapsed=-1, duration=-1;
        int interval=hz/10*(age+1);
        bool ready=weapon_barrel_is_ready_to_fire(gun,0,&shots,&remaining,&recovery,&elapsed,&duration);
        bool late=4*(active+1)<3*interval;
        bool recovering=4*left>=hz/5;
        assert(ready==(!late && !recovering) && shots==2);
        assert(remaining==(recovering ? left : -1) && recovery==(recovering ? hz/5 : -1));
        assert(elapsed==(late ? active : -1) && duration==(late ? interval : -1));
        g_network_configuration.weapon_ticks_minimum=.2f;
        assert(weapon_barrel_is_ready_to_fire(gun,0,nullptr,nullptr,nullptr,nullptr,nullptr));
    }
}

void start_charge(int hz, int behavior=3) {
    reset(hz);
    def.barrel_count=2;
    trigger.behavior=behavior;
    trigger.charging_time=.2f;
    trigger.charged_time=1;
    step(down);
    assert(w.triggers[0].state==1 && !world.calls);
}

void check_charge() {
    for (int hz : {30,60}) {
        start_charge(hz);
        for (int i=0; i<hz/10; ++i) step(down);
        assert(std::fabs(weapon_trigger_get_charged_fraction(gun,0)-.5f)<.0001f);
        step(0);
        assert(world.calls==1 && world.last_barrel==0 && mag.rounds_loaded==29);
        start_charge(hz);
        for (int i=1; i<hz/5; ++i) step(down);
        step(0); // release exactly when the timer reaches zero
        assert(w.triggers[0].state==2 && !launch.spawned && weapon_trigger_get_charged_fraction(gun,0)==1);
        step(0);
        assert(launch.spawned==1 && world.last_barrel==1 && launch.placements[0].definition==21);
        start_charge(hz);
        trigger.overcharged_action=2;
        trigger.charged_time=.1f;
        for (int i=0; i<hz/5+hz/10; ++i) step(down);
        assert(world.calls==1 && world.last_barrel==1);
        start_charge(hz);
        trigger.release_time=.1f;
        for (int i=0; i<hz/5; ++i) step(down);
        for (int i=0; i<hz; ++i) step(0);
        // Exercise each frame callback directly after the timer elapsed.
        w.weapon_state=7;
        weapon_handle_primary_frame_event(gun);
        weapon_handle_state_finished(gun,false);
        step(0);
        assert(w.triggers[0].state==4 && w.triggers[0].timer==0 && !world.calls && !launch.spawned);
        weapon_reset(gun);
        assert(w.triggers[0].state==0 && !world.calls);
    }
    for (int distance : {89,90,91})
    for (bool local : {false,true}) {
        start_charge(30,7);
        world.unit.unit.targeting={{4},{0},1};
        world.distance=distance/100.f;
        world.controlled=local;
        for (int i=0;i<6;++i) step(down);
        step(0);
        assert(world.action.type==60 && world.action.melee_player.target==4);
        assert(world.action.melee_player.type==(distance>90 ? 2 : 1));
        assert(world.action.melee_player.weapon_slot==(distance>90 && local ? 2 : 0));
    }
    reset();
    trigger.behavior=6;
    def.barrel_count=2;
    step(0);
    w.age=1;
    step(down);
    assert(world.calls==1 && world.last_barrel==1);
    for (bool zoom : {false,true}) {
        reset();
        trigger.behavior=4;
        def.barrel_count=2;
        step(0);
        step(down | (zoom ? 128 : 0));
        assert(world.calls==1 && world.last_barrel==zoom);
    }
}

void check_targeting() {
    for (int shield=0; shield<4; ++shield)
    for (int flags=0; flags<8; ++flags)
    for (int model : {0,2,16,18}) {
        reset();
        def.barrel_count=2;
        trigger.behavior=2;
        trigger.secondary_action=1;
        def.barrels[1].flags=1;
        world.unit.unit.targeting={{4},{0},.5f};
        world.parent.object.shield_vitality=shield&1;
        world.parent.object.maximum_shield_vitality=(shield>>1)&1;
        world.obj_def.autoaim_flags=flags;
        world.target.flags=model;
        weapon_fire_barrels(gun,nullptr,0,false,1);
        bool accepted=(flags&4) || (model&16) || (shield==3 && ((flags|model)&2));
        assert(launch.projectiles[0].targeting_data.object_index==(accepted ? 4 : NONE));
        assert(launch.aim_calls==0);
    }
    for (int hz : {30,60}) {
        reset(hz);
        def.barrel_count=2;
        trigger.behavior=5;
        trigger.tracking_time=.5f;
        trigger.locked_time=.1f;
        trigger.lock_time=.2f;
        def.barrels[1].flags=1<<13;
        world.target.flags=1;
        world.unit.unit.targeting={{4},{0},.99f};
        step(0);
        assert(w.tracked_object_index==NONE);
        world.unit.unit.targeting.primary_autoaim_level=1;
        step(down);
        assert(w.tracked_object_index==4 && w.triggers[0].state==5);
        for (int i=0; i<hz/10; ++i) step(down);
        assert(w.triggers[0].state==6 && !world.calls);
        step(0);
        assert(world.last_barrel==1 && launch.projectiles[0].targeting_data.object_index==4);
        long target=NONE;
        char model=-1;
        ticks.time=w.target_time+hz-1;
        assert(weapon_tracked_on_something_trackable(gun,&target,&model) && target==4 && model==0);
        ++ticks.time;
        assert(!weapon_tracked_on_something_trackable(gun,&target,&model));
        reset(hz);
        trigger.behavior=5;
        trigger.tracking_time=.5f;
        step(0);
        step(down);
        step(0);
        assert(world.calls==1 && world.last_barrel==0);
    }
    reset();
    trigger.behavior=2;
    trigger.secondary_action=2;
    step(0,1);
    step(0,1);
    assert(w.triggers[0].state==3 && !world.calls);
}
