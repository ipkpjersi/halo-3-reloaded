#pragma once
#if !defined(_XBOX) || defined(__clang__)
#ifdef PORT_MS_ABI
#define PERF_CALL PORT_MS_ABI
#else
#define PERF_CALL __cdecl
#endif
#ifdef __cplusplus
extern "C" {
#endif

enum port_profile_zone {
    pp_none, pp_sim, pp_ai, pp_objects, pp_physics, pp_effects, pp_network, pp_audio,
    pp_render, pp_commands, pp_bots, pp_wait_render, pp_wait_record, pp_wait_gpu, pp_acquire,
    pp_pacing, pp_lock, pp_mixer, pp_textures, pp_pipeline_wait, pp_interpolation,
    pp_visibility, pp_submit_visibility, pp_view_draw, pp_count
};
typedef struct port_profile_probe {
    unsigned long long wall, cpu, cycles, thread;
    unsigned zone, generation;
} port_profile_probe;
int PERF_CALL port_profile_enabled(void);
void PERF_CALL port_profile_step(port_profile_probe *probe, unsigned zone);
void PERF_CALL port_profile_world(int tick, int objects, int actors, int bodies);
void PERF_CALL port_profile_particles(int count);
#ifdef __cplusplus
}
#endif
#undef PERF_CALL
#endif
