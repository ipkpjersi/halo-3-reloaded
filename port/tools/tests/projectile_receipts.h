// Only compiled by projectile_damage.py. Capture the call before the receiver
// changes its shot ID. Recreate the material and shooter in this two-player world.
void replay_contacts() {
    struct Case {
        const char *name;
        int contacts, requests;
        float low, high, shield_left, body_left;
    };
    const Case cases[]={
        {"shield only",1,1,0,80,20,100},
        {"exact break",1,1,0,80,0,100},
        {"spillover",1,1,0,80,0,80},
        {"spillover with floor",1,1,10,80,0,77.5f},
        {"zero scale",1,1,0,80,40,100},
        {"zero scale with floor",1,1,10,80,30,100},
        {"wall before target",1,0,0,80,40,100},
        {"predicted contact",1,0,0,80,40,100},
        {"blocked friendly fire",1,1,0,80,40,100},
        {"lethal",1,1,0,200,0,0},
        {"two rays one ID",2,2,0,40,0,80},
        {"open blast",1,1,0,100,0,90},
        {"narrow cover single line",1,0,0,100,40,100},
        {"narrow cover offset lines",1,1,0,100,0,90},
        {"wide cover offset lines",1,0,0,100,40,100},
    };
    std::puts("case\tcontacts\tobject_requests\tshot_id\timpact_x\tscale\tlower\tupper\tlanded_calls\tshield_left\tbody_left\tdead\tsame_team");
#ifdef _MSC_VER
    auto scan=::scanf_s;
#else
    auto scan=std::scanf;
#endif
    int index=0;
    for (const auto &c : cases) {
        int id,contacts,requests;
        assert(scan("%d %d %d",&id,&contacts,&requests)==3);
        assert(id==index && contacts==c.contacts && requests==c.requests);
        reset();
        effect.damage.damage_lower_bound=c.low;
        effect.damage.damage_upper_bound={c.high,c.high};
        float scale=-1, distance=-1;
        int shot_id=NONE;
        for (int i=0;i<requests;++i) {
            int target,node,region,material,definition,flags,owner,player,team;
            float direction,normal,radial,shield_scale,multiplier;
            int reporting;
            assert(scan("%d %d %d %d %d %d %d %d %d %d %f %f %f %f %d %f %f %f",
                              &target,&node,&region,&material,&definition,&flags,&shot_id,&owner,&player,&team,
                              &scale,&distance,&direction,&normal,&reporting,&radial,&shield_scale,&multiplier)==18);
            assert(target==3 && owner==2 && player==7 && shot_id==101);
            assert(direction==1 && reporting==0 && multiplier==1);
            bool area=id>=11;
            if (area) {
                assert(definition==31 && node==NONE && region==NONE && material==NONE && normal==0);
                assert(flags==0x10001 && near(radial,4) && near(scale,.5f) && near(shield_scale,.5f));
            } else {
                assert(definition==30 && node==2 && region==3 && material==4 && normal==-1);
                assert(flags==8 && radial==0 && shield_scale==1 && near(scale,MAX(0.f,1.f-distance/8)));
            }
            // Map the single source target, shooter, effect and surface into fixture slots.
            damage_data_new(&shot,0);
            assert(team==(id==8 ? 0 : 1));
            set_shooter_team(team);
            shot.shot_id=short(shot_id);
            shot.flags=flags;
            shot.scale[0]=scale;
            shot.scale[1]=shield_scale;
            shot.scale[2]=multiplier;
            shot.distance=radial;
            shot.position=shot.origin={distance,0,0};
            shot.direction={{direction,0,0}};
            shot.reporting_info=static_cast<unsigned char>(reporting);
            real_vector3d plane{{normal,0,0}};
            object_cause_damage(&shot,0,NONE,NONE,area ? NONE : 0,area ? nullptr : &plane);
            assert(shot.shot_id==NONE && seen.shots==i+1);
            assert(seen.shot_owner==1 && seen.shot_victim==0 && seen.shot_identifier==shot_id);
        }
        float shield=40*victim.shield_vitality,body=100*victim.body_vitality;
        assert(near(shield,c.shield_left) && near(body,c.body_left));
        assert(dead()==(id==9) && seen.shots==requests);
        if (id==8) {
            assert(seen.unit_requests==1 && seen.unit_target==0 && seen.unit_request.owner_team==0);
            assert(seen.unit_request.shield_damage==0 && seen.unit_request.body_damage==0);
            assert(!seen.stat_requests);
        }
        std::printf("%s\t%d\t%d\t%d\t%g\t%g\t%g\t%g\t%d\t%g\t%g\t%d\t%d\n",
                    c.name,contacts,requests,shot_id,distance,scale,c.low,c.high,seen.shots,shield,body,dead(),
                    players[1].configuration.host.team==players[0].configuration.host.team);
        ++index;
    }
    int extra;
    assert(scan("%d",&extra)==EOF);
}
