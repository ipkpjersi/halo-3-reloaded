// Compare the dedicated DX12 UNORM transfers with pwl_convert.hlsl at
// every input code and the neighbouring floats a conversion can produce.
#include <assert.h>
#include <cmath>
#include <initializer_list>

static unsigned code(float x, float max_code)
{
    return unsigned(std::fmin(x, 1.f) * max_code + .5f);
}

static void encode(float x)
{
    const float scale = x >= 512.f/1023 ? .125f : x >= 128.f/1023 ? .25f : x >= 64.f/1023 ? .5f : 1.f;
    const float offset = x >= 512.f/1023 ? 128.f : x >= 128.f/1023 ? 64.f : x >= 64.f/1023 ? 32.f : 0.f;
    const float bias = 1.f / 64;
    const float reference = std::trunc(x * (1023.f * scale) + bias) * (1.f / 255) + offset / 255;
    const float v = x * 1023.f;
    const float a = std::fmin(std::trunc(v + bias), std::trunc(v * .5f + bias) + 32.f);
    const float b = std::fmin(std::trunc(v * .25f + bias) + 64.f, std::trunc(v * .125f + bias) + 128.f);
    assert(code(reference, 255) == code(std::fmin(a, b) * (1.f / 255), 255));
}

static void decode(float x)
{
    const float scale = x >= 192.f/255 ? 8.f : x >= 96.f/255 ? 4.f : x >= 64.f/255 ? 2.f : 1.f;
    const float offset = x >= 192.f/255 ? 1024.f : x >= 96.f/255 ? 256.f : x >= 64.f/255 ? 64.f : 0.f;
    const float v = x * (255.f * scale) - offset;
    const float reference = (v + std::trunc(v * (scale / 1024))) * (1.f / 1023);
    const float c = x * 255.f;
    const float y = std::fmax(std::fmax(c, 2*c - 64), std::fmax(4*c - 256, 8*c - 1024));
    const float result = (y + std::trunc(y * (y >= 512 ? 8.f/1024 : 4.f/1024))) * (1.f / 1023);
    assert(code(reference, 65535) == code(result, 65535));
}

int main()
{
    for (unsigned n : {255u, 65535u})
        for (unsigned i = 0; i <= n; ++i) {
            const float x = float(i) / n;
            for (float v : {x, i * (1.f / n), std::nextafter(x, 0.f), std::nextafter(x, 1.f)}) {
                if (n == 255) decode(v);
                else encode(v);
            }
        }
}
