#include "../../sdk/d3d/decorator_strips.h"
#include <assert.h>

int main()
{
    using namespace decorator_strips;
    assert(known_shader(0x3f978755u, 0x027bac9fu));
    assert(!known_shader(0x3f978755u, 0));
    pattern p;
    uint8_t mesh[2][6][16] = {};
    for (unsigned v = 0; v < 2; ++v)
        for (unsigned i = 0; i < 6; ++i)
            mesh[v][i][0] = uint8_t(i % 3);
    const uint8_t *data = &mesh[0][0][0];
    assert(!p.build(data, sizeof(mesh), 8, 6));
    assert(!p.build(data, sizeof(mesh) - 1, 16, 6));
    assert(!p.build(data, sizeof(mesh), 16, 0));
    assert(p.build(data, sizeof(mesh), 16, 6));
    assert(p.repeats == 3);
    // A difference in one variant prevents sharing in every variant.
    mesh[1][4][15] = 1;
    assert(p.build(data, sizeof(mesh), 16, 6));
    assert(p.repeats == 2);
    uint32_t indices[61] = {};
    indices[60] = 777;
    p.write(indices, 6, 60);
    assert(indices[60] == 777);
    for (unsigned i = 0; i < 60; ++i) {
        assert(indices[i] <= i && indices[i] / 6 == i / 6);
        for (unsigned v = 0; v < 2; ++v)
            assert(!__builtin_memcmp(mesh[v][i % 6], mesh[v][indices[i] % 6], 16));
    }
    assert(!p.build(nullptr, 0, 16, 6) && !p.repeats);
}
