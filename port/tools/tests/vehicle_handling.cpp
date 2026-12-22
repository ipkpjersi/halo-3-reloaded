// Execute original engine, brake, stop, drive and velocity updates in sequence.
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include "fixture_vectors.h"

#ifndef __forceinline
#define __forceinline inline
#endif
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define PIN(x,a,b) MIN(MAX(x,a),b)
#define TEST_BIT(x,b) (((x) >> (b)) & 1)
#define PD_EVENT(...) ((void)0)
#define OBJECT_GET(id,type,mask) object_get(id)
struct s_tag_block { int count; void *address; };
struct s_tag_reference { int index; };

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

s_vehicle_gear_definition gears[3];
bool near(float a, float b) { return std::fabs(a-b) < 0.0001f; }

void reset(int rate) {
    clock_state = {1.0f/rate,rate};
    linear = angular = platform = written_linear = written_angular = applied_force = {};
    moving = false;
    allow_damping = true;
    sounds = 0;
    jeep = {};
    tank = {};
    car = {};
    car.object.forward = forward_axis;
    car.unit.throttle_scale = 1;
    car.unit.driver_object_index = 7;
    world = {};
    world.mass = 2;
    world.world_matrix.rotation.up = up_axis;
    world.definition = &definition.havok_vehicle_physics;
    world.definition->friction_points = {4,points};
    for (auto &p : world.friction_points) p.grounded = true;
    for (auto &g : gears) {
        g = {};
        g.ratio = 0.1f;
        g.up_scale = 0.75f;
        g.up_time = 0.5f;
        g.down_scale = 0.2f;
    }
    gears[0].ratio = -0.1f;
    gears[2].ratio = 0.2f;
    jeep_def = {{1,100,{3,gears},{0}}, 5};
    tank_def = {jeep_def.engine,5,{4},{2}};
    jeep.engine.rpm = 50;
    jeep.engine.gear = 1;
    jeep.engine.desired_gear = _vehicle_gear_none;
    tank.m_engine = jeep.engine;
}

void drive() {
    // A fresh instance normally clears this flag before each jeep update.
    for (auto &p : world.friction_points) p.braking = false;
    jeep.update_physics(0,&world);
}

void torque(int rate) {
    reset(rate);
    auto &def = jeep_def.engine;
    s_toruqe_curve_definition curve{2,10,0.5f,2,4,-2};
    auto sample = [&](float rpm) { return vehicle_get_torque_from_torque_curve_definition(&def,rpm,&curve); };
    assert(near(sample(25),6) && near(sample(50),10));
    assert(near(sample(75),4.9f) && near(sample(100),4) && near(sample(150),1));
    gears[1].curves[0] = curve;
    jeep.engine.throttle = 0.5f;
    assert(near(vehicle_engine_get_torque(&jeep.engine,&def,1,50),5));
    gears[1].curves[0] = {};
    set_input(1,0);
    world.load_torque = -10*rate;
    drive();
    assert(jeep.engine.rpm == 50 && jeep.engine.load_torque == -10*rate);
    drive();
    assert(near(jeep.engine.rpm,49));
}

void reverse(int rate) {
    reset(rate);
    set_input(0,1);
    assert(vehicle_compute_throttle1d(0) == 0);
    set_input(-0.6f,0.8f);
    assert(near(vehicle_compute_throttle1d(0),-1));
    linear.i = 2;
    for (int tick = 1; tick < rate/2; ++tick) {
        drive();
        assert(jeep.engine.gear == 1 && world.friction_points[0].braking);
        assert(world.friction_points[0].forward_velocity == 0);
    }
    drive();
    assert(!world.friction_points[0].braking);
    assert(jeep.engine.gear == 0 && near(world.friction_points[0].forward_velocity,-5));
    assert(sounds == 1);
    car.unit.control_flags = 2;
    jeep.update_physics(0,&world);
    assert(world.friction_points[0].forward_velocity == 0);
    car.unit.control_flags = 0;
    linear.i = 1;
    jeep.update_physics(0,&world);
    assert(jeep.braking_counter.m_ticks == 0);
    assert(near(world.friction_points[0].forward_velocity,-5));
}

void shifts(int rate) {
    reset(rate);
    auto &engine = jeep.engine;
    engine.rpm = 80;
    set_input(1,0);
    for (int tick = 1; tick <= rate/2+1; ++tick) jeep.update_physics(0,&world);
    assert(engine.clutch_in_ticks == 0 && engine.up_ticks == rate/2+1);
    jeep.update_physics(0,&world);
    assert(engine.clutch_in_ticks == 1 && engine.desired_gear == 2);
    int delay = rate == 30 ? 1 : 3;
    for (int i = 0; i < delay; ++i) {
        assert(engine.gear == 1);
        jeep.update_physics(0,&world);
    }
    assert(engine.gear == 2 && engine.clutch_in_ticks == 0 && sounds == 1);
    assert(near(world.friction_points[0].forward_velocity,16));
    reset(rate);
    set_input(1,0);
    engine.rpm = 80;
    for (auto &p : world.friction_points) p.grounded = false;
    for (int i = 0; i < rate; ++i) jeep.update_physics(0,&world);
    assert(engine.gear == 1 && engine.up_ticks == 0 && car.vehicle.grounded == 15);

    reset(rate);
    // The fifth argument to the gear selector comes from the driver index.
    engine.idle_ticks = rate+1;
    jeep.update_physics(0,&world);
    assert(engine.gear == 1);
    car.unit.driver_object_index = -1;
    jeep.update_physics(0,&world);
    assert(engine.gear == -1 && near(engine.rpm,47.5f));
}

void stops(int rate) {
    reset(rate);
    auto &counter = jeep.stop_counter;
    linear = car.object.translational_velocity = {1,0,4};
    car.object.translational_velocity.k = 0;
    world.friction_points[0].sliding = true;
    world.friction_points[2].grounded = false;
    const int delay = rate == 30 ? 14 : 27;
    for (int i = 0; i <= delay; ++i) jeep.update_physics(0,&world);
    assert(car.vehicle.grounded == 5 && counter.m_ticks == delay+1);
    assert(written_linear.i == 1);
    jeep.update_physics(0,&world);
    assert(written_linear.i < 1 && written_linear.k == 4);
    car.object.translational_velocity.i = 1.75f;
    jeep.update_physics(0,&world);
    assert(counter.m_ticks == delay+3 && counter.calculate_fraction(0) == 0);
    for (auto &p : world.friction_points) p.sliding = true;
    jeep.update_physics(0,&world);
    assert(counter.m_ticks == 0 && car.vehicle.grounded == 15);
}

void velocity(int rate) {
    reset(rate);
    auto step = [] { havok_vehicle_physics_update(0,&world,1,true,nullptr,nullptr,nullptr); };
    linear = {13,0,4};
    angular = {0,0,3};
    moving = true;
    platform.i = 10;
    step();
    assert(near(written_linear.i,10) && written_linear.k == 4);
    assert(near(written_angular.k,3-18.0f/rate));
    moving = false;
    step();
    assert(near(written_linear.i,13-270.0f/rate));
    allow_damping = false;
    applied_force.i = 2*rate;
    step();
    assert(near(written_linear.i,14) && written_angular.k == 3);
}

void treads(int rate) {
    reset(rate);
    set_input(1,0);
    for (float turn : {-1.0f,0.0f,0.5f,1.0f}) {
        tank.m_differential = 4*turn;
        tank.update_physics(0,&world);
        for (int i = 0; i < 4; ++i) {
            float expected = (turn == 0 ? 5 : turn == 0.5f ? (i%2 ? 5 : 0) :
                              (i%2 ? 5 : -5)*turn);
            assert(near(world.friction_points[i].forward_velocity,expected));
        }
    }
    tank.m_engine.gear = 0;
    tank.m_differential = 1;
    tank.update_physics(0,&world);
    assert(near(world.friction_points[0].forward_velocity,-5));
    assert(near(world.friction_points[1].forward_velocity,0));
}

int main() {
    for (int rate : {30,60}) {
        torque(rate);
        reverse(rate);
        shifts(rate);
        stops(rate);
        velocity(rate);
        treads(rate);
    }
    std::puts("Jeep reversal, shifts, stopping, body velocity and tank treads passed at 30/60 Hz");
}
