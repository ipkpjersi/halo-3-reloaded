// Map the event world's weapon slot 2 to the firing world's slot 1.
void weapon_interrupt_reload_and_clear_timer(long i,int reason,bool clear) {
    assert(i==2);
    ++seen.interrupts;
    fire::weapon_interrupt_reload_and_clear_timer(fire::gun,reason,clear);
}
bool weapon_barrel_is_ready_to_fire(long i,short b,long *s,long *r,long *d,long *f,long *duration) {
    assert(i==2);
    ++seen.checks;
    return fire::weapon_barrel_is_ready_to_fire(fire::gun,b,s,r,d,f,duration);
}
void weapon_barrel_fire(long i,short b,bool predicted) {
    assert(i==2);
    ++seen.debits;
    fire::weapon_barrel_fire(fire::gun,b,predicted);
}
bool simulation_game_weapons_barrel_has_maximum_shots(long i,short b) {
    assert(i==2);
    return fire::simulation_game_weapons_barrel_has_maximum_shots(fire::gun,b);
}
void weapon_barrel_recover(long i,short b,bool force) {
    assert(i==2);
    fire::weapon_barrel_recover(fire::gun,b,force);
}
void simulation_game_weapons_barrel_set_recovery_delay(long i,short b) {
    assert(i==2);
    fire::simulation_game_weapons_barrel_set_recovery_delay(fire::gun,b);
}
void weapon_barrel_add_fire_error(long i,long b) {
    assert(i==2);
    ++seen.errors;
    fire::weapon_barrel_add_fire_error(fire::gun,b);
}
void weapon_fire_barrels(long i,s_predicted_weapon_fire_data *data,long count,bool replay,long forced) {
    assert(i==2 && replay && count>=0 && count<=4);
    ++seen.dispatches;
    seen.forced=forced;
    fire::s_predicted_weapon_fire_data hints[4]{};
    for (int j=0;j<count;++j) {
        auto &h=data[j];
        auto &p=h.impact_position;
        hints[j]={h.projectile_id,h.impact_valid,{p.x,p.y,p.z},h.conical_valid,h.conical_random_seed};
    }
    fire::weapon_fire_barrels(fire::gun,hints,count,replay,forced);
}
