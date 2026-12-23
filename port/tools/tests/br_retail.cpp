// Disc-era receiver has neither PC queue telemetry nor the local spread guard.
#define BR_RETAIL
#include "br_trace.cpp"

int main() {
    fire::Profile p;
    unsigned alive,dead;
    assert(p.read() && (std::cin>>alive>>dead) && !(alive&4) && (dead&4));
    constexpr int hz=30;
    auto client=fire::local(p,hz,false,false);
    auto host=fire::local(p,hz,true,false,false);
    fire::start(p,hz,5);
    const float expected_host[]={.26666667f,.44166667f,.5f};
    const float expected_client[]={.20833333f,.325f,.44166667f};
    std::cout<<std::fixed<<std::setprecision(6);
    for(int i=0;i<3;++i) {
        if(i) for(int t=0;t<2;++t) fire::step(0);
        assert(fire::b.firing_error_fraction==0.f);
        client.shots[i].event.deliver();
        assert(events::seen.dispatches==1 && events::seen.errors==1);
        assert(fire::launch.updates==i+1 && fire::mag.rounds_loaded==35-i);
        constexpr float degrees=57.2957795f;
        float a=client.shots[i].limit*degrees;
        float b=host.shots[i].limit*degrees;
        float c=fire::launch.cone_max*degrees;
        assert(std::fabs(a-expected_client[i])<.00001f);
        assert(std::fabs(b-expected_host[i])<.00001f);
        assert(std::fabs(c-expected_client[0])<.00001f);
        std::cout<<"round "<<i+1<<" prediction "<<a<<" own "<<b<<" remote "<<c<<'\n';
    }
    // The queue record column is always zero on this receiver. Dispatch
    // is measured separately and checked against allocation attempts.
    fire::loss(p,hz,alive,dead);
}
