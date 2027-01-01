"""Exercise the text parser's pair state and scaled glyph clipping without a GPU."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[3]
draw = (root / "tu/blamlibxbox/draw_string.cpp").read_text()
raster = (root / "tu/graphicslibxbox/rasterizer_text.cpp").read_text()
source = r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "port/sdk/runtime/hd_font.h"
#include "port/sdk/input/keycap.h"
#include "port/probe/extra/hd_text_atlas.h"
#include "include/text/font_character_types.h"

struct utf32 { long character; };
enum { _parsed_character = 7, _parsed_end_of_line = 1 };
struct s_parse_string_state {
    long string_index, result, previous_result;
    utf32 character, previous_character;
    int base_color, modifier_color;
    const unsigned *text;
};

// Feed plain characters through the actual token transition.
void parse_string(s_parse_string_state *parse_string_state) {
    utf32 character = { (long)parse_string_state->text[parse_string_state->string_index++] };
    int token = _parsed_character;
"""
start = draw.index("\n", draw.index("} while (token == _parsed_none);"))
source += draw[start:draw.index("\n}", start)+2]
source += r"""
struct c_font_cache_base {};
struct s_font_header { const char *debug_name; short ascending_height, descending_height; };
s_font_header header, *m_styled_font_header = &header;
s_font_header *font_get_header(long) { return &header; }
extern "C" PORT_MS_ABI const void *port_keycap_record(unsigned, int) { return nullptr; }
#define MIN std::min
#define MAX std::max
"""
start = raster.index("static int rasterizer_text_hd_strike(")
end = raster.index("\n}", raster.index("bool port_hd_text_spacing(")) + 2
source += raster[start:end]
source += r"""
union real_rectangle2d { struct { float x0, x1, y0, y1; }; };
struct { float x, y; } m_cursor;
real_rectangle2d m_bounds, m_clip;
int m_font_id, m_shadow_color;
enum { _draw_text_compute_bounds_only_bit, _text_flag_hud_line_bounds };
struct { bool test(int) const { return false; } } m_flags;
using real_argb_color = int;
void draw_string_real_argb_colors_multiply(int*, int*, int*) {}
int real_argb_color_to_pixel32(int*) { return 0; }
bool draw_string_utf32_isprint(long c) { return c >= 32; }
bool draw_string_utf32_ismonochrome(utf32) { return false; }
void text_bounds_draw_character(float, float, float, float) { assert(false); }
int font_get_kerning_pair_offset(s_font_header*, long, long) { assert(false); return 0; }

constexpr float strike = 16;
float scale_factor;
float get_scale_internal() { return scale_factor; }
bool precache_character(c_font_cache_base*, int font, utf32 c, const s_font_character **out) {
    *out = native_character(font, c.character);
    return *out != nullptr;
}

int count;
float pens[4];
bool near(float a, float b) { return std::fabs(a-b) < 0.001f; }
void draw_character(c_font_cache_base*, int font, utf32 c, unsigned long, unsigned long,
                    float x, float y, float tx, float ty, float w, float h) {
    const s_font_character &metrics = *native_character(font, c.character);
    float s = scale_factor;
    // Reconstruct the unclipped pen and baseline as port_hd_place_glyph does.
    float pen = x - (tx + metrics.initial_offset) * s;
    pens[count++] = pen;
    assert(near(y + (metrics.bitmap_origin_y - ty) * s, m_cursor.y));
    assert(near(x, std::max(m_clip.x0, pen + metrics.initial_offset * s)));
    assert(near(y, std::max(m_clip.y0, m_cursor.y - metrics.bitmap_origin_y * s)));
    assert(near(x + w*s, std::min(m_clip.x1, pen + (metrics.initial_offset + metrics.bitmap_width)*s)));
    assert(near(y + h*s, std::min(m_clip.y1, m_cursor.y + (metrics.bitmap_height - metrics.bitmap_origin_y)*s)));
}
struct c_draw_string { static void draw_partial(c_font_cache_base*, s_parse_string_state*, long); };
"""
start = draw.index("\n}", draw.index("void c_draw_string::text_bounds_draw_character(")) + 2
end = draw.index("\n}", draw.index("void c_draw_string::draw_partial("))+2
source += draw[start:end]
source += r"""
void run(const unsigned *text, int n) {
    count = 0;
    m_cursor = {726.5f, 412.f};
    s_parse_string_state state = {};
    state.text = text;
    c_draw_string::draw_partial(nullptr, &state, n);
}
int main() {
    m_bounds = {0, 1920, 0, 1080};
    for (float s : {0.75f, 1.f, 5.f/3.f, 10.f/3.f}) {
        scale_factor = s;
        for (auto family : {PORT_HD_FONT_CONDUIT, PORT_HD_FONT_TVNORD}) {
            header.debug_name = family == PORT_HD_FONT_CONDUIT ? "conduit-16" : "tvnord-16";
            int tested = 0;
            for (unsigned c = 32; c <= 0xffff; ++c) {
                s_port_hd_glyph g;
                float a;
                // The translucent checkboxes always use the retail bitmap.
                if (c == 0x2610 || c == 0x2611) {
                    assert(!native_character(m_font_id, c));
                    continue;
                }
                if (!port_hd_font_measure(family, c, strike, &g, &a) || !g.width || !g.height) continue;
                ++tested;
                m_clip = {726.5f, 1920, 0, 1080};
                run(&c, 1);
                if (g.bearing_x + g.width > 0) assert(count == 1 && near(pens[0], 726.5f));
                // Clip both ends of each axis at fractional texels, then hide the whole glyph.
                float left = 726.5f + g.bearing_x*s, top = 412.f - g.bearing_y*s;
                m_clip = {left + .25f*s, left + (g.width-.25f)*s, top + .25f*s, top + (g.height-.25f)*s};
                run(&c, 1);
                assert(count == 1 && near(pens[0], 726.5f));
                m_clip.x0 = left + (g.width + .5f)*s;
                m_clip.x1 = 1920;
                run(&c, 1);
                assert(count == 0);
            }
            assert(tested > 200);
        }
        header.debug_name = "conduit-16";
        const auto family = PORT_HD_FONT_CONDUIT;
        m_clip = {726.5f, 1920, 0, 1080};
        for (auto pair : {"Yo", "Jo", "AV", "TJ", "To"}) {
            unsigned text[] = {unsigned(pair[0]), unsigned(pair[1])};
            float a;
            assert(port_hd_font_advance(family, text[0], &a));
            float kern = port_hd_font_kerning(family, text[0], text[1]);
            assert(kern != 0);
            run(text, 2);
            assert(count == 2 && near(pens[0], 726.5f));
            assert(near(pens[1], 726.5f + (a + k_port_hd_conduit_tracking + kern)*strike*s));
        }
    }
    // Simulate the line builder backing up to a word break after lookahead.
    // Preserve the previous glyph in character, but mark the line boundary.
    unsigned line[] = {'A', 'Y', 'o'};
    s_parse_string_state state = {};
    state.text = line;
    parse_string(&state);
    state.result = _parsed_end_of_line;
    state.previous_result = _parsed_character;
    parse_string(&state);
    assert(!state.previous_character.character);
    parse_string(&state);
    assert(state.previous_character.character == 'Y');
    std::puts("HD text layout passed");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    obj = Path(tmp) / "hd_font.o"
    exe = Path(tmp) / "hd_text_layout"
    subprocess.run(["clang", "-std=c23", "-c", root / "port/sdk/runtime/hd_font.c", "-o", obj], check=True)
    subprocess.run(["clang++", "-std=c++17", "-fms-extensions", "-I", root, "-I", root / "port/sdk/include",
                    obj, "-x", "c++", "-", "-o", exe], input=source, text=True, check=True)
    subprocess.run([exe], check=True)
