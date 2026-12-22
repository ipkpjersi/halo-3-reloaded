#include <cassert>
#include <cstdio>
struct real_point3d { float x,y,z; };
static float vec_dist_sq(real_point3d a,real_point3d b) {
    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return x*x+y*y+z*z;
}
enum { _intent_objective=4, _intent_hold=9, _intent_support=12 };
#include "../../sdk/online/mp_bots_reason.inl"

struct Pair {
    s_brain_signal board[16]{};
    s_brain_view v[2]{};
    s_brain_answer a[2]{};
    Pair() {
        for(int i=0;i<2;i++){
            v[i].self=i; v[i].unit=100+i; v[i].side=1;
            v[i].armed=true; v[i].vitality=1;
            for(float &d:v[i].distance) d=-1;
            v[i].distance[1-i]=10;
        }
        tick(1);
    }
    void tick(long now) {
        for(int i=1;i>=0;i--){
            v[i].now=now;
            a[i]=reason_decide(v[i],board);
        }
        for(int i=0;i<2;i++) board[i]=a[i].signal;
    }
    void request() {
        v[0].need=true;
        tick(2); assert(board[0].kind==bm_request && board[1].kind==bm_idle);
        tick(3);
    }
};
static void negotiation() {
    // Pit: the same pair used to exchange requests and declines every second.
    Pair pit;
    pit.v[1].protected_job=true;
    pit.request();
    for(int t=4;t<154;t++) {
        pit.tick(t);
        assert(pit.board[0].kind!=bm_request);
    }
    pit.tick(154);
    assert(pit.board[0].kind==bm_idle);
    pit.v[1].protected_job=false;
    pit.tick(155); pit.tick(156);
    assert(pit.board[0].kind==bm_request);

    Pair post;
    post.v[1].protected_job=post.v[1].flexible=post.v[1].local_guard=true;
    post.v[0].position.x=3; post.v[1].position.x=-2;
    post.v[0].distance[1]=post.v[1].distance[0]=5;
    post.tick(2); post.v[0].need=true; post.tick(3); post.tick(4);
    assert(post.a[1].assist && post.a[1].assist_score>8.f);
    post.v[0].position.x=5; post.tick(5); post.tick(6);
    assert(post.board[1].kind==bm_cancel);

    // A protected player suggests a third bot. The caller checks that
    // player's current availability instead of inheriting a commitment.
    Pair relay;
    relay.v[1].protected_job=true;
    relay.v[0].need=true; relay.tick(2);
    s_brain_view third=relay.v[1];
    third.self=2; third.unit=102; third.protected_job=false;
    third.distance[0]=12; third.distance[1]=5;
    relay.v[1].distance[2]=5; relay.v[0].distance[2]=12;
    for(int t=3;t<=8;t++){
        relay.board[2].unit=102; relay.board[2].side=1; relay.board[2].sent=t-1;
        relay.tick(t);
        if(t==3) assert(relay.board[1].kind==bm_refer && relay.board[1].referral==2);
        if(t==7) {
            assert(relay.board[0].kind==bm_request && relay.board[0].peer==2);
            third.now=8;
            assert(reason_decide(third,relay.board).signal.kind==bm_accept);
        }
    }
    // One missed observation no longer kills an agreed approach.
    Pair lapse; lapse.request(); lapse.v[0].need=false;
    lapse.tick(4); assert(lapse.board[0].kind==bm_request);
    for(int t=5;t<=16;t++) lapse.tick(t);
    assert(lapse.board[0].kind==bm_complete);
    lapse.tick(17); assert(lapse.board[1].kind==bm_complete);
    Pair approach;
    approach.request();
    for(int t=4;t<=135;t++) {
        approach.v[0].need=t<110;
        approach.v[0].distance[1]=approach.v[1].distance[0]=10.f-.04f*t;
        approach.tick(t);
    }
    assert(approach.board[0].kind==bm_request && approach.board[1].kind==bm_moving);
    for(int t=136;t<=146;t++) approach.tick(t);
    assert(approach.board[0].kind==bm_complete);
}

static void relief_cases() {
    Pair p;
    p.v[0].need=true; p.tick(2);
    auto &escort=p.v[1];
    escort.protected_job=escort.flexible=true;
    escort.task=5; escort.duty_object=301; escort.distance[2]=6;
    escort.position.x=6; escort.now=3;
    auto &standby=p.board[2];
    standby.side=1; standby.unit=102; standby.sent=2; standby.task=5;
    standby.goal=_intent_hold; standby.duty_object=301; standby.can_hold=true;
    auto accept=reason_decide(escort,p.board);
    assert(accept.assist && accept.signal.relief==2);
    standby.position.x=5;
    assert(!reason_decide(escort,p.board).assist);
    standby.position.x=0; standby.duty_object=302;
    assert(!reason_decide(escort,p.board).assist);
    standby.duty_object=301; escort.flexible=false;
    assert(!reason_decide(escort,p.board).assist);
    escort.flexible=true; p.board[1]=accept.signal; standby={};
    p.tick(4); assert(p.board[1].kind==bm_cancel);
}
// A call is not heard on the tick it is made, nor is the answer.
static void hearing()
{
    s_brain_signal heard{}, live{};
    s_reason_ear ear{};
    int drawn=0;
    auto react=[&]() {drawn++; return 12L;};
    live.unit=5; live.side=1; live.peer=-1;
    reason_hear(heard,ear,live,10,react);
    assert(heard.unit==5 && !drawn);
    live.kind=bm_request; live.peer=3; live.peer_unit=30; live.since=11;
    for (long t=11;t<23;t++) {
        live.sent=t; live.position.x=(float)t;
        reason_hear(heard,ear,live,t,react);
        // (Where he is can be seen all along.)
        assert(heard.kind==bm_idle && heard.sent==t && heard.position.x==(float)t);
    }
    live.sent=23;
    reason_hear(heard,ear,live,23,react);
    assert(heard.kind==bm_request && heard.peer==3 && heard.since==11 && drawn==1);
    // Said and taken back before it was heard: both are heard, one after the other.
    live.kind=bm_complete;
    reason_hear(heard,ear,live,30,react);
    live.kind=bm_idle; live.peer=-1; live.peer_unit=0;
    for (long t=31;t<42;t++) {
        reason_hear(heard,ear,live,t,react);
        assert(heard.kind==bm_request);
    }
    reason_hear(heard,ear,live,42,react);
    assert(heard.kind==bm_complete);
    for (long t=43;t<=54;t++) reason_hear(heard,ear,live,t,react);
    assert(heard.kind==bm_idle && drawn==3);
    // A new life, or a match starting over, waits for nothing.
    live.kind=bm_request; live.unit=6;
    reason_hear(heard,ear,live,60,react);
    assert(heard.kind==bm_request && !ear.due);

    // Two bots who both take their time still come to an agreement.
    Pair p;
    s_brain_signal ears[2][16]{};
    s_reason_ear due[2][16]{};
    long asked=0, answered=0, moving=0;
    for (long now=2;now<200 && !moving;now++) {
        if (now==20) p.v[0].need=true;
        for (int i=0;i<2;i++) {
            for (int j=0;j<16;j++) {
                if (i==j) ears[i][j]=p.board[j];
                else reason_hear(ears[i][j],due[i][j],p.board[j],now,[&]() {return i?20L:16L;});
            }
            p.v[i].now=now;
            p.a[i]=reason_decide(p.v[i],ears[i]);
        }
        for (int i=0;i<2;i++) p.board[i]=p.a[i].signal;
        if (!asked && p.board[0].kind==bm_request) asked=now;
        if (!answered && p.board[1].kind==bm_accept) answered=now;
        if (answered) p.v[0].distance[1]=p.v[1].distance[0]-=0.1f;
        if (p.board[1].kind==bm_moving && ears[0][1].kind==bm_moving) moving=now;
    }
    assert(asked==20 && answered>=asked+20 && answered<=asked+23 && moving);
}
int main(){
    hearing();
    negotiation(); relief_cases();
    Pair p;
    p.request();
    assert(p.a[1].assist && p.board[1].kind==bm_accept);
    auto lost=p.a[1];
    reason_commit(lost,{},3,3,3);
    assert(lost.signal.kind==bm_decline);
    auto accepted=p.a[1];
    reason_commit(accepted,{},12,12,3);
    assert(accepted.signal.kind==bm_accept);
    reason_commit(accepted,p.board[1],1,1,4);
    assert(accepted.signal.kind==bm_cancel);
    p.tick(4); assert(!p.a[0].supported);
    p.v[0].distance[1]=p.v[1].distance[0]=6;
    p.tick(5); assert(!p.a[0].supported && p.board[1].kind==bm_moving);
    p.tick(6); assert(p.a[0].supported);
    p.v[1].distance[0]=3;
    p.tick(7); assert(p.board[1].kind==bm_arrived && !p.a[1].assist);
    p.tick(8); assert(p.board[0].kind==bm_complete);
    Pair guard;
    guard.v[1].protected_job=true; guard.request();
    assert(guard.board[1].kind==bm_decline);
    guard.tick(4); assert(guard.board[0].kind==bm_cancel);
    Pair stalled; stalled.request();
    for(int i=4;i<=49;i++) stalled.tick(i);
    assert(stalled.board[1].kind==bm_cancel);
    Pair dead; dead.request(); dead.board[0]={}; dead.tick(4); assert(!dead.a[1].assist);
    Pair changed; changed.request(); changed.v[1].side=2; changed.tick(4); assert(!changed.a[1].assist);
    Pair respawn; respawn.request(); respawn.v[1].unit=400; respawn.tick(4); assert(!respawn.a[1].assist);
    Pair isolated; isolated.v[1].side=-1; isolated.v[0].side=-1; isolated.v[0].need=true; isolated.tick(2); assert(isolated.board[0].kind==bm_idle);
    Pair expire; expire.request(); expire.tick(80); assert(!expire.a[1].assist);
    Pair busy; busy.request(); busy.v[1].busy=true; busy.tick(4); assert(busy.board[1].kind==bm_cancel);
    Pair duplicate; duplicate.v[1].task=duplicate.board[0].task=1; duplicate.board[0].goal=4;
    duplicate.tick(2); assert(duplicate.a[1].split_with==0 && duplicate.a[0].split_with==-1);
    Pair cover; auto &v=cover.v[0];
    v.escaping=v.contact=v.weak=true; v.vitality=.06f; v.cover_seconds=3;
    cover.tick(2); assert(cover.a[0].cover_delta<0 && cover.a[0].fight_delta>0);
    v.cover_seconds=.25f; cover.tick(3); assert(cover.a[0].cover_delta>0);
    v.cover_seconds=3; v.armed=false; cover.tick(4); assert(cover.a[0].fight_delta==0);
    assert(!reason_advice(2,30,false,false,1,1,0,0));
    assert(reason_advice(2,15,false,false,1,1,1,0));
    assert(!reason_advice(1,-1,true,true,1,1,0,0));
    assert(reason_advice(1,40,true,true,1,2,0,0));
    assert(!reason_advice(1,90,true,true,1,2,0,0));
    assert(reason_advice(3,30,false,false,1,1,0,0,true,false,true)==ba_lane);
    assert(reason_advice(3,30,false,false,1,2,0,0,false,true,true)==(ba_converge|ba_priority));
    assert(reason_advice(3,7,false,true,2,2,0,0,false,false,true)==ba_priority);
    assert(reason_advice(3,7,true,true,2,2,0,0,false,false,true)==ba_task);
    assert(reason_advice(3,30,false,false,1,2,0,0,false,true,false)==0);
    puts("Bot reasoning checks passed");
}
