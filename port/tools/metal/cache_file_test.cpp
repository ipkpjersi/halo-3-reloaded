// Pass a disposable file path.
#include "../../sdk/d3d/metal_cache_file.h"
#include <cassert>

int main(int argc, char **argv)
{
    assert(argc == 2);
    const char *path = argv[1];
    const metal_cache::Header header{1, 2, sizeof(uint32_t), 0};
    const uint32_t first = 123, second = 456;
    FILE *f = metal_cache::open_list(path, header);
    assert(f && metal_cache::write(f, &first, sizeof(first)));
    assert(metal_cache::write(f, &second, 2));
    fclose(f);
    f = metal_cache::open_list(path, header);
    assert(f && metal_cache::write(f, &second, sizeof(second)));
    rewind(f);
    uint32_t data[6] = {};
    assert(fread(data, sizeof(data), 1, f) == 1 && fgetc(f) == EOF);
    assert(metal_cache::matches(data, sizeof(data), header) && data[4] == first && data[5] == second);
    fclose(f);
    const metal_cache::Header other{1, 3, 8, 0};
    f = metal_cache::open_list(path, other);
    assert(f && ftell(f) == sizeof(other));
    fclose(f);
    puts("Metal cache recovery checks passed");
}
