#ifndef RENDER_RENDER_QUALITY_SETTINGS_H
#define RENDER_RENDER_QUALITY_SETTINGS_H

// PC: the opt-in graphics settings the renderer reads (Start Menu > Settings > Graphics).
// The Xbox 360 build always uses the original values.

enum e_port_shadow_quality {
    _port_shadow_quality_original = 0,
    // smooth edges that widen with the distance from what casts them; shadows kept further out and on more objects
    _port_shadow_quality_soft = 1,
};

enum e_port_ambient_occlusion {
    _port_ambient_occlusion_off = 0,
    _port_ambient_occlusion_medium = 1,
    _port_ambient_occlusion_high = 2,
};

#if !defined(_XBOX) || defined(__clang__)
extern "C" {
float __cdecl port_config_draw_distance(void);
unsigned int __cdecl port_config_shadow_quality(void);
unsigned int __cdecl port_config_ambient_occlusion(void);
unsigned int __cdecl port_config_reflections(void);
}

static inline float render_quality_draw_distance(void)
{
    return port_config_draw_distance();
}

static inline unsigned int render_quality_shadow_mode(void)
{
    return port_config_shadow_quality();
}

static inline unsigned int render_quality_ambient_occlusion(void)
{
    return port_config_ambient_occlusion();
}

// Texels a side the stored reflection pictures are retaken at; 0: Bungie's own
static inline unsigned int render_quality_reflection_size(void)
{
    return port_config_reflections();
}
#else
static inline float render_quality_draw_distance(void) { return 1.0f; }
static inline unsigned int render_quality_shadow_mode(void) { return _port_shadow_quality_original; }
static inline unsigned int render_quality_ambient_occlusion(void) { return _port_ambient_occlusion_off; }
static inline unsigned int render_quality_reflection_size(void) { return 0; }
#endif

#endif // RENDER_RENDER_QUALITY_SETTINGS_H
