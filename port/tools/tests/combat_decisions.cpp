// Fixtures for weapon eligibility, linear aim and damage acceleration inheritance.
#include <cassert>
#include <cmath>
#include <cstdio>

struct object_datum { int definition_index, physics_flags, parent_object_index, damage_flags; };
struct header { object_datum *datum; int object_type; };
object_datum objects[]={{0,0,1,0},{1,0,2,0},{2,0,-1,0}};
header headers[]={{objects,0},{objects+1,0},{objects+2,1}};
header *object_header_get(int i) { assert(i>=0 && i<3); return &headers[i]; }
struct unit_definition { float acceleration_scale; } units[]={{1},{2},{3}};
struct tag { unit_definition *definition; } global_tag_instances[]={{units},{units+1},{units+2}};
static unsigned rotate32(unsigned x, int n) { return (x<<n)|(x>>(32-n)); }
#define _rotl(x,n) rotate32(x,n)

struct real_point3d { float x,y,z; };
using real_vector3d = real_point3d;
struct { real_vector3d up; } k_real_math_identity_matrix_storage{{0,0,1}};
void vector_from_points3d(const real_point3d *a,const real_point3d *b,real_vector3d *v) {
    *v={b->x-a->x,b->y-a->y,b->z-a->z};
}
float normalize3d(real_vector3d *v) {
    float d=std::sqrt(v->x*v->x+v->y*v->y+v->z*v->z);
    if(d) { v->x/=d; v->y/=d; v->z/=d; }
    return d;
}

enum { _weapon_definition_cannot_fire_at_maximum_age,
       _weapon_definition_cannot_fire_if_parent_dead,
       _weapon_definition_cannot_fire_while_boosting };
bool bit_test(int word,int bit) { return (word & (1<<bit))!=0; }
struct bits { int value; bool test(int i) const { return bit_test(value,i); } };
struct weapon_datum {
    long definition_index,time_184;
    struct { struct { long parent_object_index; } object; } item;
    bits weapon_flags;
} weapon;
struct weapon_definition { int barrel_count,trigger_count,reload_interrupt_mode; bits m_flags; } def;
struct s_weapon_barrel { int flags; } barrel;
struct s_weapon_barrel_definition { short magazine_index,rounds_per_shot,minimum_rounds,flags; } barrel_def;
struct s_weapon_magazine { int state,fire_id,rounds_loaded; } mag;
struct trigger { int behavior,flags; } trigger;
bool recovering[2],boosting;
int interrupted;
weapon_datum *weapon_get(long) { return &weapon; }
weapon_definition *weapon_definition_get(long) { return &def; }
auto weapons_can_fire_barrel_get(const weapon_datum *,short) { return &barrel; }
auto weapons_can_fire_barrel_definition_get(weapon_definition *,short) { return &barrel_def; }
long weapon_owner_unit_index_get(long) { return 2; }
bool weapon_has_infinite_ammo(long) { return false; }
bool weapons_barrel_is_recovering(long,short i) { return recovering[i]; }
bool weapons_can_fire_unit_is_boosting(long) { return boosting; }
auto trigger_definition_get(weapon_definition *,int) { return &trigger; }
auto weapons_can_fire_trigger_get(const weapon_datum *,int) { return &trigger; }
auto weapons_can_fire_magazine_get(const weapon_datum *,short) { return &mag; }
void weapon_magazine_finish_reload(long,short index,bool cancel) {
    assert(index==0 && cancel);
    ++interrupted;
}

#include "decisions.inc"

int main() {
    def.barrel_count=1;
    barrel_def={0,1,2,0};
    auto allowed=[](bool ignore=false) { return weapon_barrel_can_fire(0,0,ignore); };
    assert(!weapon_barrel_can_fire(0,-1,false) && !weapon_barrel_can_fire(0,1,false));
    assert(allowed() && !allowed(true));
    mag.rounds_loaded=1;
    assert(!allowed(true));
    barrel_def.flags=4;
    assert(allowed(true));
    mag.fire_id=1;
    mag.state=1;
    assert(!allowed() && allowed(true) && interrupted==0);
    def.reload_interrupt_mode=1;
    assert(allowed() && interrupted==1);
    mag={};
    barrel_def.magazine_index=-1;
    assert(allowed(true));
    recovering[0]=true;
    assert(!allowed());
    recovering[0]=false;
    def.barrel_count=2;
    def.trigger_count=1;
    trigger.behavior=5;
    recovering[1]=true;
    assert(!allowed());
    recovering[1]=false;
    assert(allowed());
    boosting=true;
    def.m_flags.value=1<<_weapon_definition_cannot_fire_while_boosting;
    assert(!allowed());

    real_point3d origin{}, target{3,4,0}, aim{};
    float speed,time,distance;
    assert(projectile_aim_linear(2,&origin,&target,&aim,&speed,&time,&distance));
    assert(distance==5 && time==2.5f && speed==2 && aim.x==0.6f && aim.y==0.8f);
    assert(projectile_aim_linear(0.0001f,&origin,&target,&aim,nullptr,&time,nullptr) && time==0);
    assert(projectile_aim_linear(2,&origin,&origin,&aim,nullptr,&time,nullptr));
    assert(aim.z==1 && time==0);
    assert(damage_get_object_scale(0)==3);
    objects[1].physics_flags=1<<7;
    assert(damage_get_object_scale(0)==2);
    objects[0].physics_flags=1<<4;
    assert(damage_get_object_scale(0)==1);
    std::puts("Barrel gates, linear aim and parent acceleration scale passed");
}
