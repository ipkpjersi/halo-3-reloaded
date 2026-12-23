// 2 active (the default). HALO3_BOT_BRAIN picks another for comparisons, fixed for the
// lifetime of the process: 0 legacy, 1 shadow (no extra task chooser or RNG calls).
static int reason_mode()
{
    static int mode=-1;
    if (mode<0) {
        const char *v=getenv("HALO3_BOT_BRAIN");
        mode=v && (v[0]=='0'||v[0]=='1') && !v[1] ? v[0]-'0' : 2;
    }
    return mode;
}
static s_brain_signal g_reason_read[16], g_reason_write[16];
static s_horizon g_horizon[16];
static long g_reason_round=-1;
// Somebody at a pad or a keyboard, whose mind is not written on the board. In a simulation every player is a bot:
// HALO3_BOT_SIM_PERSON=<n> has the others treat that one as they would a person.
static bool reason_is_person(int p)
{
    static int stand_in=-2;
    if (stand_in==-2) {
        const char *v=bot_sim_enabled()?getenv("HALO3_BOT_SIM_PERSON"):nullptr;
        stand_in=v && *v>='0' && *v<='9' ? atoi(v) : -1;
    }
    return !g_obj_players[p].bot || p==stand_in;
}
struct s_person_track { long unit, hit_tick, since, last; float vitality; };
static s_person_track g_person_track[16];
static float reason_distance(int p,const real_point3d &from,const real_point3d &to,long now);

// The people on each side, as their teammates see them: who is shooting (the tracers), who is being hit (the marker
// over his head shows it), and the enemies the side has called out round him. Nothing he has not shown anybody.
static void reason_people(long now,bool reset)
{
    if (reset) memset(g_person_track,0,sizeof(g_person_track));
    for (int p=0;p<16;p++) {
        const auto &me=g_obj_players[p];
        if (!me.present || !reason_is_person(p)) continue;
        auto &track=g_person_track[p];
        const auto *u=me.alive ? (const unit_datum *)
            object_try_and_get_unsafe_and_verify_type(me.unit,_object_mask_unit) : nullptr;
        // (Riding in something: nobody on foot can keep up with him.)
        if (!u || u->object.parent_object_index!=NONE || me.side<0 || me.side>=16 || !game_engine_has_teams()) {
            track={};
            g_reason_write[p]={};
            continue;
        }
        const float vitality=u->object.shield_vitality+u->object.body_vitality;
        if (track.unit!=me.unit || now<track.last) {
            track={};
            track.unit=me.unit;
            track.vitality=vitality;
        }
        if (vitality<track.vitality-0.02f && u->object.damage_owner.player_index!=NONE) {
            const int by=(int)(u->object.damage_owner.player_index&0xFFFF);
            if (by<16 && by!=p && g_obj_players[by].present && g_obj_players[by].side!=me.side)
                track.hit_tick=now;
        }
        track.vitality=vitality;
        s_person_look look={};
        int enemy=-1;
        real_point3d at=me.pos;
        long seen=0;
        look.shooting=plan_fight_of(p,now,&enemy,&at,&seen) && now-seen<=30;
        look.hit=track.hit_tick>0 && now-track.hit_tick<=45;
        if (look.shooting || look.hit) {
            if (!track.since || now-track.last>60) track.since=now;
            track.last=now;
            look.lasted=now-track.since;
        }
        for (int e=0;e<16;e++) {
            const auto &s=g_plan_seen[me.side][e];
            if ((look.shooting && e==enemy) || (s.tick>0 && now>=s.tick && now-s.tick<=75 && plan_player_alive(e) &&
                vec_dist_sq(s.pos,me.pos)<14.f*14.f)) look.enemies++;
        }
        for (int m=0;m<16;m++)
            if (m!=p && g_obj_players[m].side==me.side && plan_player_alive(m) &&
                vec_dist_sq(g_obj_players[m].pos,me.pos)<6.f*6.f) look.mates++;
        for (int i=0;i<g_world.item_count;i++)
            if (g_world.items[i].carrier==p) look.carrying=true;

        s_brain_view view={};
        view.now=now; view.unit=me.unit; view.self=p; view.side=me.side;
        view.position=view.destination=me.pos;
        view.contact=look.shooting; view.vitality=u->object.shield_vitality;
        view.need=reason_person_needs(look);
        // (Nobody may count on him for anything: he is busy, and has promised nothing.)
        view.busy=view.armed=true;
        view.protected_job=look.carrying;
        for (int i=0;i<16;i++) {
            const auto &mate=g_reason_read[i];
            view.distance[i]=i!=p && mate.unit && mate.side==me.side && !reason_is_person(i) &&
                vec_dist_sq(me.pos,mate.position)<24.f*24.f ? reason_distance(p,me.pos,mate.position,now) : -1.f;
        }
        auto call=reason_decide(view,g_reason_read).signal;
        call.goal=_intent_engage;
        const auto &old=g_reason_read[p];
        if (call.kind!=old.kind || call.peer!=old.peer)
            tele_event(now,p,"person",call.kind,call.peer);
        g_reason_write[p]=call;
    }
}
static void reason_tick(long now,bool reset)
{
    if (!reason_mode()) return;
    if (reset || g_reason_round!=g_world.round_start_tick) {
        memset(g_reason_write,0,sizeof(g_reason_write));
        memset(g_horizon,0,sizeof(g_horizon));
        g_reason_round=g_world.round_start_tick;
    }
    for (int p=0;p<16;p++) {
        const auto &m=g_obj_players[p];
        const auto &sig=g_reason_write[p];
        g_reason_read[p]=m.present && m.alive && sig.unit==m.unit &&
            sig.side==m.side && reason_fresh(sig,now) ? sig : s_brain_signal{};
    }
    if (reason_mode()==2) reason_people(now,reset);
}
// Optimistic travel cost in world units. Keep an unknown map distinct from a known disconnection.
static float reason_distance(int p,const real_point3d &from,const real_point3d &to,long now)
{
    float d=vec_dist(from,to);
    if (!places_ready()) return d;
    int a=g_pic_player_place[p], b=picture_place_of_pos(to);
    if (a<0 || b<0 || a>=g_places.count || b>=g_places.count || a==b) return d;
    float walk=g_places.walk[a][b];
    if (walk>1e28f || now<g_pic_noway_until[p][b]) return -1;
    return walk>d ? walk : d;
}
// From here on, in the bots' turns: the board as each has heard it (mp_bots_moment.inl).
static s_brain_signal (&g_reason_read_live)[16]=g_reason_read;
static const s_brain_signal (*g_reason_read_seen)[16]=&g_reason_read_live;
#define g_reason_read (*g_reason_read_seen)
static bool reason_take_advice(int p,s_bot_task &mine,const s_bot_task &offer,
    const real_point3d &here,long now,float team)
{
    int claimed=0;
    for (const auto &m:g_reason_read)
        if (m.side==g_obj_players[p].side && m.unit && m.unit!=g_obj_players[p].unit &&
            m.task==mine.kind && m.goal==_intent_objective && vec_dist(m.destination,mine.pos)<3.f)
            claimed++;
    int role=g_director.order[p].role;
    bool critical=role==_dir_defuse || role==_dir_return;
    float proposal=reason_distance(p,here,offer.pos,now);
    float own=mine.kind==_bot_task_none?-1:reason_distance(p,here,mine.pos,now);
    bool wide=role==_dir_flank || role==_dir_cutoff || (role==_dir_search && g_director.order[p].slot!=0);
    bool join=role==_dir_support || role==_dir_help || role==_dir_screen;
    // Same objective area or heading. Don't turn a distant unrelated emergency
    // into a reason to rush the bot's existing job.
    float separation=vec_dist(mine.pos,offer.pos);
    float a=vec_dist(here,mine.pos), b=vec_dist(here,offer.pos);
    bool aligned=separation<6.f || (a>4.f && b>4.f && a*a+b*b-separation*separation>1.4f*a*b);
    auto fit=[&](const s_bot_task &task) {
        return horizon_fit(g_horizon[p],task.kind,task.key,
            task.kind==_bot_task_guard || task.kind==_bot_task_hunt || task.kind==_bot_task_stand,
            task.kind==_bot_task_escort,task.kind==_bot_task_take || task.kind==_bot_task_hunt);
    };
    int parts=reason_advice(own,proposal,critical,team_primary(role),mine.weight,offer.weight,
        claimed,team,wide,join,aligned,critical?0.f:fit(offer)-fit(mine));
    if (separation>=6.f || proposal<0) parts&=~ba_priority;
    bool take=(parts&ba_task)!=0;
    if (!take) mine.advice=(unsigned char)parts;
    // The next allocation can try a different volunteer. The board is read
    // only on the next shared tick and this player owns just its relief slot.
    int side=g_obj_players[p].side;
    if (!take && side>=0 && side<16) {
        auto &plan=g_director_live.strategy[side].plan;
        const auto &job=plan.jobs[p];
        if (plan.active && job.unit==g_obj_players[p].unit && job.order.role==role)
            plan.relief[p]={role,job.unit,job.object,now+90};
    }
    tele_event(now,p,"advice",role,parts);
    return take;
}
static void reason_publish(int p,s_brain_answer answer,int winner,int predicted,long now,bool live)
{
    if (reason_is_person(p)) return; // (the stand-in for one, in a simulation: what it shows is read, not told)
    auto &s=answer.signal;
    const auto &old=g_reason_read[p];
    reason_commit(answer,old,winner,predicted,now);
    bool exchange=s.kind!=old.kind || s.peer!=old.peer || old.peer_unit!=s.peer_unit;
    if (exchange || !old.unit || ((s.evidence^old.evidence)&128)) {
        tele_event(now,p,live?"brain":"shadow",s.kind,s.peer);
        tele_event(now,p,"reason",s.evidence,(long)(answer.assist_score*100.f));
    }
    if (s.kind==bm_refer && exchange) tele_event(now,p,"refer",s.peer,s.referral);
    if ((old.unit || s.relief>=0) && (s.relief!=old.relief || s.relief_unit!=old.relief_unit))
        tele_event(now,p,"handoff",s.relief,s.peer);
    if (exchange || s.goal!=old.goal || !old.unit || s.predicted!=old.predicted || s.task!=old.task) {
        tele_event(now,p,"priority",winner,s.task);
        if (!live) tele_event(now,p,"compare",winner,predicted);
    }
    // (Simulation log: how long a call had been out when it was answered.)
    if (exchange && (s.kind==bm_accept || s.kind==bm_decline || s.kind==bm_refer) && s.peer>=0)
        sense_late(p,_late_help,now-g_reason_read[s.peer].since,now);
    g_reason_write[p]=s;
}
