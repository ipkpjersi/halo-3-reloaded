// Measure only the work done inside each survey step. A tick can include a
// long wait for the next frame and other bots also use the collision counter.
struct s_sv_budget {
    long rays_per_tick;
    long window_ticks, window_rays;
    double window_ms;
    float us_per_ray;

    void sample(long rays, double ms, bool seeded)
    {
        if (seeded || rays <= 0 || ms <= 0.0)
            return;
        window_ms += ms;
        window_rays += rays;
        if (++window_ticks < 30)
            return;
        us_per_ray = (float)(window_ms * 1000.0 / window_rays);
        const long fit = (long)(5000.0f / (us_per_ray > 0.05f ? us_per_ray : 0.05f));
        rays_per_tick = fit < 800 ? 800 : (fit > 20000 ? 20000 : fit);
        window_ticks = window_rays = 0;
        window_ms = 0;
    }
};
