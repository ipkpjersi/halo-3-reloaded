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
    };
    std::puts("case\tcontacts\tdirect_requests\tshot_id\tdistance\tscale\tlower\tupper\tlanded_calls\tshield_left\tbody_left\tdead");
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
        if (id==8) players[1].configuration.host.team=0;
        effect.damage.damage_lower_bound=c.low;
        effect.damage.damage_upper_bound={c.high,c.high};
        float scale=-1, distance=-1;
        int shot_id=NONE;
        for (int i=0;i<requests;++i) {
            int target,node,region,material,definition,flags,owner,player;
            float direction,normal,reporting;
            assert(scan("%d %d %d %d %d %d %d %d %d %f %f %f %f %f",
                              &target,&node,&region,&material,&definition,&flags,&shot_id,&owner,&player,
                              &scale,&distance,&direction,&normal,&reporting)==14);
            assert(target==3 && owner==2 && player==7 && definition==30);
            assert(node==2 && region==3 && material==4 && flags==8 && shot_id==101);
            assert(direction==1 && normal==-1 && reporting==0);
            assert(near(scale,MAX(0.f,1.f-distance/8)));
            // Map the single source target, shooter, effect and surface into fixture slots.
            damage_data_new(&shot,0);
            shot.owner_data.set(1,1,1);
            shot.shot_id=short(shot_id);
            shot.flags=flags;
            shot.scale[0]=scale;
            shot.position=shot.origin={distance,0,0};
            shot.direction={{direction,0,0}};
            shot.reporting_info=static_cast<unsigned char>(reporting);
            real_vector3d plane{{normal,0,0}};
            object_cause_damage(&shot,0,NONE,NONE,0,&plane);
            assert(shot.shot_id==NONE);
        }
        float shield=40*victim.shield_vitality,body=100*victim.body_vitality;
        assert(near(shield,c.shield_left) && near(body,c.body_left));
        assert(dead()==(id==9) && seen.shots==requests);
        std::printf("%s\t%d\t%d\t%d\t%g\t%g\t%g\t%g\t%d\t%g\t%g\t%d\n",
                    c.name,contacts,requests,shot_id,distance,scale,c.low,c.high,seen.shots,shield,body,dead());
        ++index;
    }
    int extra;
    assert(scan("%d",&extra)==EOF);
}
