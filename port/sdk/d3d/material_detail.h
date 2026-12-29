#pragma once

// BC5_SNORM stores two independent signed BC4 blocks. Strengthen small
// slopes, tapering the gain to zero at the extremes. Never change the
// endpoint ordering that selects the decoder's interpolation mode.
static constexpr int material_detail_endpoint(int v, unsigned mip)
{
    const int a = v < 0 ? -v : v;
    if (a >= 127 || mip >= 4)
        return v;
    // A smooth shoulder leaves steep slopes alone. Round to nearest so
    // small normal variations survive quantisation at the closest mip.
    constexpr int strength[] = { 85, 55, 28, 10 };
    const int base = (a * (127 - a) * strength[mip] + 6350) / 12700;
    // Give shallow relief more contrast without further boosting steep
    // normals. With t = a / 127 the curve t + k*t*(1-t)^2 stays increasing
    // for k < 3. Keep the previous response where the curves cross.
    constexpr int shallow[] = { 240, 170, 100, 35 };
    const int fine = (a * (127 - a) * (127 - a) * shallow[mip] + 806450) / 1612900;
    const int gain = fine > base ? fine : base;
    return v < 0 ? v - gain : v + gain;
}

// A burst of new normal maps can contain millions of endpoints. The
// per-mip curve has only 256 inputs and fits in a single cache page.
struct material_detail_endpoints {
    signed char curve[4][256];
    constexpr material_detail_endpoints() : curve{}
    {
        for (unsigned mip = 0; mip < 4; ++mip)
            for (int a = -128; a < 128; ++a)
                curve[mip][static_cast<unsigned char>(a)] = static_cast<signed char>(material_detail_endpoint(a, mip));
    }
};

static inline void material_detail_bc5(unsigned char *data, unsigned width, unsigned height,
                                       unsigned pitch, unsigned mip)
{
    if (mip >= 4)
        return;
    static constexpr material_detail_endpoints endpoints;
    const auto &curve = endpoints.curve[mip];
    for (unsigned y = 0; y < height; y += 4) {
        unsigned char *block = data + (y / 4) * pitch;
        for (unsigned x = 0; x < width; x += 4, block += 16) {
            for (unsigned c = 0; c < 16; c += 8) {
                const int a = static_cast<signed char>(block[c]);
                const int b = static_cast<signed char>(block[c + 1]);
                int u = curve[block[c]];
                int v = curve[block[c + 1]];
                // Rounding can merge adjacent endpoints. Keep their order
                // with a one-code adjustment instead of dropping the gain
                // for the entire block (visible seams on smooth slopes).
                if (a > b && u == v) {
                    if (u > 0)
                        --v;
                    else
                        ++u;
                }
                block[c] = static_cast<unsigned char>(u);
                block[c + 1] = static_cast<unsigned char>(v);
            }
        }
    }
}

// Biased CTX1 has already been expanded to signed XY pairs by texture_convert.
// Use the same scale for both components to preserve the direction of the
// normal. Bound the gain by the remaining distance to the unit circle.
struct material_detail_xy {
    unsigned char x, y;
};

static inline material_detail_xy material_detail_normal(unsigned char x, unsigned char y, unsigned mip)
{
    const int u = static_cast<signed char>(x);
    const int v = static_cast<signed char>(y);
    const int au = u < 0 ? -u : u;
    const int av = v < 0 ? -v : v;
    // Conservative integer upper bound for length: max + min/2.
    const int radius = au > av ? au + (av + 1) / 2 : av + (au + 1) / 2;
    if (!radius || radius >= 127)
        return {x, y};
    const int scale = material_detail_endpoint(radius, mip);
    const int a = (au * scale + radius / 2) / radius;
    const int b = (av * scale + radius / 2) / radius;
    if (a * a + b * b > 127 * 127)
        return {x, y};
    return {static_cast<unsigned char>(u < 0 ? -a : a), static_cast<unsigned char>(v < 0 ? -b : b)};
}

// A zone can stream millions of pairs at once. Pay for the nonlinear
// remap and two integer divides once per possible input, on first use.
struct material_detail_normals {
    material_detail_xy xy[4][256][256];

    material_detail_normals()
    {
        for (unsigned mip = 0; mip < 4; ++mip)
            for (unsigned x = 0; x < 256; ++x)
                for (unsigned y = 0; y < 256; ++y)
                    xy[mip][x][y] = material_detail_normal(x, y, mip);
    }
};

static inline void material_detail_ctx1(unsigned char *data, unsigned width, unsigned height,
                                       unsigned pitch, unsigned mip)
{
    if (mip >= 4)
        return;
    static const material_detail_normals normals;
    const auto &table = normals.xy[mip];
    for (unsigned y = 0; y < height; ++y) {
        unsigned char *p = data + y * pitch;
        for (unsigned x = 0; x < width; ++x, p += 2) {
            const material_detail_xy value = table[p[0]][p[1]];
            p[0] = value.x;
            p[1] = value.y;
        }
    }
}
