// Whole trips on a level's own collision, without the game: from a spot to a spot, however long the way.
// The route planner, the crossing controller and the floor search are the game's. They plan again at every stop
// and after every failure, as a bot does. The body is the kinematic stand-in of collision_trial.h. Nothing placed
// on the level is here (crates, doors, vehicles): only the level itself.
//
// Input after the graph: the collision polygons, the physics, then a line per trip: from x y z, to x y z.
// Output per trip: trip <index> <result> <ticks> <walked> <planned> <tries> <x y z it ended at> <from node> <to node>

static bool trip_scene(const char *floor) {
    std::ifstream stream(floor,std::ios::binary|std::ios::ate);
    auto size=stream.tellg();
    if(size<=0 || size>SURF_MAX_BYTES) return false;
    std::vector<unsigned char> bytes((size_t)size);
    stream.seekg(0);
    if(!stream.read((char*)bytes.data(),size) ||
       !surf_file_read(bytes.data(),(unsigned)size,g_nav.count) || !g_surf.ready) return false;
    if(!collision_scene::read()) return false;
    g_phys.read=true;
    g_phys.gravity_scale=g_phys.trait_speed=g_phys.trait_gravity=1;
    if(scanf("%f%f%f%f%f%f%f%f%f",&g_phys.gravity,&g_phys.jump_velocity,&g_phys.run_speed,
           &g_phys.stand_height,&g_phys.crouch_height,&g_phys.radius,&g_phys.walk_k,
           &g_phys.soft_fall,&g_phys.safe_fall)!=9) return false;
    g_phys.slope_tan=sqrtf(1-g_phys.walk_k*g_phys.walk_k)/g_phys.walk_k;
    g_phys.jump_height=g_phys.jump_velocity*g_phys.jump_velocity/(2*g_phys.gravity);
    return true;
}

struct WholeTrip {
    const char *result="no_path";
    int ticks=0,tries=0,from=-1,to=-1;
    float walked=0,planned=0;
    real_point3d end={};
};

static WholeTrip whole_trip(real_point3d origin,real_point3d dest,s_route_prefs prefs,const s_motion_tx_phys &phys,bool trace) {
    WholeTrip out;
    ContactTrial tr={};
    tr.phys=phys;
    tr.pos=origin;
    tr.dest=dest;
    s_bot_brain bot={};
    prefs.who=&bot;
    memset(g_lane_losses,0,sizeof(g_lane_losses));
    memset(g_leg_history,0,sizeof(g_leg_history));
    const long start=prefs.now_tick;
    // About twice what a person needs, and a few seconds to get going.
    const float straight=vec_dist_2d(origin,dest);
    const int goal=nav_find_nearest(dest,true);
    int limit=0;
    for(int part=0;part<40;++part) {
        prefs.now_tick=start+out.ticks;
        g_route_stamp[prefs.self]=0;
        const int node=nav_find_nearest_reachable(tr.pos,0,&bot,prefs.now_tick);
        const char *how="no_path";
        std::vector<int> route,ids;
        bool last=true;
        if(goal<0 || node<0) {
            out.result=node<0?"no_node":"no_goal";
            out.from=node; out.to=goal;
            break;
        }
        if(node==goal || (vec_dist_2d(tr.pos,dest)<3.5f && fabsf(tr.pos.z-dest.z)<.7f && nav_walk_clear(tr.pos,dest,0,1.7f))) {
            route={node};
            ids={0};
        } else {
            path.clear();
            if(nav_next_step(node,goal,0,&prefs)<0 || path.size()<2) {
                out.result="no_path";
                out.from=node; out.to=goal;
                break;
            }
            // Go as far as half of what the planner hands over, then look again.
            const int known=std::min((int)path.size()-1,(int)g_route_ahead_count);
            last=known==(int)path.size()-1 && known<=6;
            const int take=last?known:std::min(known,6);
            route.assign(path.begin(),path.begin()+take+1);
            ids.push_back(0);
            for(int k=0;k<take;++k) ids.push_back(g_route_lanes[k]);
            if(!part) {
                for(int k=1;k<(int)path.size();++k) out.planned+=vec_dist_2d(g_nav.nodes[path[k-1]].pos,g_nav.nodes[path[k]].pos);
                limit=(int)(std::max(out.planned,straight)/phys.run_speed*60.f)+150;
            }
        }
        if(!limit) limit=(int)(straight/phys.run_speed*60.f)+150;
        tr.on_floor=true;
        tr.exact_goal=last;
        tr.vx=tr.vy=tr.vz=0;
        tr.grounded=true;
        tr.controls={};
        const auto before=tr.pos;
        how=tr.run(route,ids,trace);
        out.ticks+=tr.steps+1;
        out.walked+=vec_dist_2d(before,tr.pos);
        out.from=tr.failed_from; out.to=tr.failed_to;
        if(trace) printf("part %d %s %d nodes %d steps %d at %.2f %.2f %.2f failed %d>%d\n",part,how,(int)last,(int)route.size(),tr.steps,
                         tr.pos.x,tr.pos.y,tr.pos.z,out.from,out.to);
        const bool arrived=!strcmp(how,"arrived");
        if(arrived && last) { out.result="arrived"; break; }
        if(!strcmp(how,"device")) { out.result=how; break; }
        if(!arrived) {
            ++out.tries;
            out.result=how;
            // What a bot remembers of a leg it could not do.
            if(tr.failed_from>=0 && tr.failed_to>=0)
                motion_delay_leg(bot.motion,tr.failed_from,tr.failed_to,prefs.now_tick+tr.steps);
            if(out.tries>=6 || !strcmp(how,"fell") || !strcmp(how,"no_start") || !strcmp(how,"obstructed_start")) break;
        }
        if(out.ticks>limit) {
            if(arrived) out.result="late";
            break;
        }
    }
    out.end=tr.pos;
    return out;
}

// A picture of the floor map against the level, to see where they disagree: # the body does not fit, . no floor in the
// map, o both agree, x floor in the map where the body does not fit, + the body fits and the map has no floor.
static void trip_picture(real_point3d at,const s_motion_tx_phys &phys) {
    ContactTrial tr={};
    tr.phys=phys;
    for(int y=16;y>=-16;--y) {
        char line[40]={};
        for(int x=-16;x<=16;++x) {
            real_point3d p={at.x+.1f*x,at.y+.1f*y,at.z};
            const bool floor=tr.floor(p,.45f,.45f,p.z),fits=floor && !tr.touches(p,false);
            const bool known=surf_find_support(p,.02f,.35f,.35f)>=0;
            line[x+16]=!x&&!y?'@':fits?(known?'o':'+'):known?'x':floor?'#':'.';
        }
        printf("pic %s\n",line);
    }
}

static int whole_trips(const char *floor,int joined) {
    if(!trip_scene(floor)) return 17;
    if(joined) {
        ground_begin();
        while(!ground_tick(64,[](int,int) {return true;})) {}
        printf("joined %d pairs %d linked %d revived %d refused %d moved\n",g_ground.count,g_ground.linked,g_ground.revived,
               g_ground.refused,g_ground.moved);
    }
    s_route_prefs p={};
    p.gravity=g_phys.gravity; p.jump_velocity=g_phys.jump_velocity;
    p.tuck_height=g_phys.stand_height-g_phys.crouch_height;
    p.run_speed=g_phys.run_speed;
    p.jump_reach=g_phys.jump_height+.8f*p.tuck_height;
    p.gap_reach=1.7f*p.run_speed*p.jump_velocity/p.gravity;
    p.now_tick=10000;
    p.caution=1.f;
    p.self=0;
    const s_motion_tx_phys phys={p.gravity,p.jump_velocity,p.run_speed,p.tuck_height};
    const char *only=getenv("BOT_TRIP_TRACE");
    if(const char *spot=getenv("BOT_TRIP_PICTURE")) {
        real_point3d at={};
        if(sscanf(spot,"%f,%f,%f",&at.x,&at.y,&at.z)==3) trip_picture(at,phys);
        return 0;
    }
    real_point3d a,b;
    for(int i=0;scanf("%f%f%f%f%f%f",&a.x,&a.y,&a.z,&b.x,&b.y,&b.z)==6;++i) {
        const bool trace=only && atoi(only)==i;
        const auto t=whole_trip(a,b,p,phys,trace);
        printf("trip %d %s %d %.1f %.1f %d %.2f %.2f %.2f %d %d\n",i,t.result,t.ticks,t.walked,t.planned,t.tries,
               t.end.x,t.end.y,t.end.z,t.from,t.to);
        fflush(stdout);
    }
    return 0;
}
