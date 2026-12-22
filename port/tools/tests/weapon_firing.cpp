// Real trigger, timing, consumption and dispatch. Each case starts with fresh data.
// weapon_update has unused padding locals for the target compiler.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-variable"
#include <initializer_list>
#include "decisions.inc"
#pragma clang diagnostic pop

constexpr unsigned short down = 2, held = 8;

void reset(long hz=30) {
    world = World{};
    ticks = {100,hz};
    world.headers[gun] = {&w,2};
    world.headers[partner] = {&world.other,2};
    world.headers[owner] = {&world.unit,0};
    world.headers[4] = {&world.parent,1};
    w.item.object.definition_index = 10;
    w.item.object.animation.offset = NONE;
    w.item.object.parent_object_index = owner;
    w.item.inventory_flags = 2;
    w.tracked_object_index = w.overheated_effect_index = NONE;
    world.unit.object.definition_index = 11;
    world.unit.object.parent_object_index = world.unit.unit.gunner_object_index = NONE;
    world.unit.unit.player_index = 6;
    world.unit.unit.actor_index = world.unit.unit.targeting.target_object_index = NONE;
    world.unit.unit.current_weapon_set.weapon_indices[1] = NONE;
    world.unit.unit.weapon_object_indices[0] = gun;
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
            assert(world.calls == 1 + i/(hz/10));
        }
        assert(mag.rounds_loaded==20);
        reset(hz);
        bd.shots_minimum = bd.shots_maximum = 3;
        step(down);
        for (int i=1; i<hz; ++i) step(0);
        assert(world.calls==3 && mag.rounds_loaded==27);
        reset(hz);
        trigger.behavior = 1;
        step(0); // arm
        for (int i=0; i<hz; ++i) step(down);
        assert(world.calls==1);
        step(0);
        step(down);
        assert(world.calls==2);
        reset(hz);
        w.ready_ticks = 2;
        step(down);
        assert(world.calls==0);
        step(down);
        assert(world.calls==1);
        reset(hz);
        step(down | 32);
        assert(world.calls==0);
        step(down | 64);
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
            assert(world.calls==1 && world.last_barrel==(depth>=127));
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
        assert(world.calls==(depth>20));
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
        assert(world.timers==(consume && count>0));
        int remaining = loaded - (consume ? minimum*count : 0);
        assert(mag.rounds_loaded==MAX(0,remaining));
        weapons_fire_barrels();
        assert(world.calls==(count>0));
    }
    reset();
    mag.rounds_loaded = 0;
    step(down);
    assert(world.empty==1 && (b.flags & 64) && world.effect==42 && !world.calls);
    assert(!weapon_barrel_can_fire(gun,0,false));
    step(down);
    assert(b.state_1==3 && world.empty==1);
    world.reserve = 1;
    step(0);
    assert(world.reloads==1 && !(b.flags & 64));
    reset();
    mag.rounds_loaded = 0;
    bd.prediction_type = 1;
    step(down);
    assert(!world.empty && (b.flags & 64) && !world.calls);
    reset();
    def.reload_interrupt_mode = 1;
    mag.state = mag.fire_id = 1;
    step(down);
    assert(world.calls==1 && mag.state==5 && mag.pending_reload==30 && world.interrupts==4);
    reset();
    bd.magazine_index = NONE;
    mag.rounds_loaded = 0;
    step(down);
    assert(world.calls==1 && world.timers==0);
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
        step(down);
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

int main() {
    check_dispatch();
    check_controls();
    check_commit();
    check_side_effects();
    std::puts("Trigger, timing, 1008 ammo combinations, side effects and dispatch passed");
}
