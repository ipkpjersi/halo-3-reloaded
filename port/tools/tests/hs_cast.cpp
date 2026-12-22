// Standalone HS dispatch check. No scenario, addresses or engine allocator needed.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "hs/hs_types.h"

// The TU ABI uses a four-byte long. Keep headers above this shim on LP64 hosts.
#if defined(__LP64__)
#define long int
#endif
// Substitute two string tokens for the engine's four-byte tag pointers.
struct fixture_string {
    unsigned long token;
    operator const char *() const { return token == 1 ? "" : "text"; }
};
#define TAG_FILES_TAG_TYPES_H
#define TAG_POINTER(t) fixture_string
#include "hs/hs_value_types.h"
static_assert(sizeof(hs_value) == 4 && sizeof(long) == 4);

using converter = long (*)(long);
converter g_hs_typecasting_table[k_hs_type_count][k_hs_type_count];
converter expected[k_hs_type_count][k_hs_type_count];
long g_object_name_list[2048];
constexpr long NONE = -1;
struct object_datum { unsigned flags; } object;
object_datum *object_get_and_verify_type(long index, long mask) {
    assert((index == 22 || index == 23 || index == 24) && mask == -1);
    return &object;
}

struct actor_datum { long unit_index, swarm_index; };
actor_datum actors[] = {{23, NONE}, {25, 1}};
struct ai_index_actor_iterator { int next; };
void ai_index_actor_iterator_new(long index, ai_index_actor_iterator *it) {
    it->next = index == 17 ? 0 : 2;
}
actor_datum *ai_index_actor_iterator_next(ai_index_actor_iterator *it) {
    return it->next < 2 ? actors + it->next++ : nullptr;
}
long object_get_type(long index) { return index == 24 ? 1 : 0; }
long script_root_object(long) { return 24; }
long script_ultimate_parent(long) { return NONE; }
struct script_swarm_iterator { long index; };
void script_swarm_new(long, script_swarm_iterator *it) { it->index = 25; }
bool script_swarm_next(script_swarm_iterator *it) { return ++it->index <= 27; }
long objects[4];
int count;
long object_list_new() { count = 0; return 31; }
void object_list_add(long list, long index) {
    assert(list == 31 && count < 4);
    objects[count++] = index;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

static long marker(long) { return 99; }

static void check_dispatch() {
    populate_expected();
    int entries = 0;
    for (int a = 0; a < k_hs_type_count; ++a) {
        for (int d = 0; d < k_hs_type_count; ++d) {
            auto &entry = g_hs_typecasting_table[d][a];
            assert(entry == expected[d][a]);
            entries += entry != nullptr;
            // Intercept every indirect call, including empty cells, before probing.
            entry = marker;
        }
    }
    for (int a = 0; a < k_hs_type_count; ++a) {
        for (int d = 0; d < k_hs_type_count; ++d) {
            object.flags = 0;
            long result = hs_cast(0, a, d, 17);
            long want = 17;
            switch (routes[a][d]) {
                case 'P': break;
                case 'T': want = 99; break;
                case 'N': want = 22; break;
                case 'A':
                    want = d == _hs_type_vehicle ? 24 :
                        (d == _hs_type_object || d == _hs_type_unit ? 23 : NONE);
                    break;
                default: assert(false);
            }
            assert(result == want);
            bool resolved = want == 22 || want == 23 || want == 24;
            assert(object.flags == (resolved ? 1u << 28 : 0));
        }
    }
    for (int d = 0; d < k_hs_type_count; ++d)
        for (int a = 0; a < k_hs_type_count; ++a)
            g_hs_typecasting_table[d][a] = expected[d][a];
    assert(entries == 118);
    std::printf("%d registered cells, %d dispatch paths checked\n",
                entries, k_hs_type_count * k_hs_type_count);
}

static long bits(float value) {
    long word;
    std::memcpy(&word, &value, sizeof(word));
    return word;
}

int main() {
    g_object_name_list[17] = 22;
    hs_initialize_type_conversion_table();
    check_dispatch();
    // Execute each registered pair with a suitable sample, using the restored table.
    for (int a = 0; a < k_hs_type_count; ++a)
        for (int d = 0; d < k_hs_type_count; ++d)
            if (expected[d][a]) {
                long sample = a == _hs_type_real ? bits(2.5f) : 17;
                long result = hs_cast(0, a, d, sample);
                if (d == _hs_type_void || d == _hs_type_boolean) assert(result == 0);
                if (d == _hs_type_real) assert(result == bits(a >= _hs_type_enum_first ? 18.f : 17.f));
                if (d == _hs_type_short_integer || d == _hs_type_long_integer)
                    assert(result == (a == _hs_type_real ? 2 : 17));
                if (d == _hs_type_object_list) {
                    assert(result == 31);
                    if (a == _hs_type_ai) {
                        assert(count == 4 && objects[0] == 23 && objects[1] == 25);
                        assert(objects[2] == 26 && objects[3] == 27);
                    } else {
                        assert(count == 1 && objects[0] == (a >= _hs_type_object_name ? 22 : 17));
                    }
                }
            }
    assert(hs_cast(0, _hs_type_long_integer, _hs_type_boolean, 0) == 1);
    assert(hs_cast(0, _hs_type_short_integer, _hs_type_boolean, 0x10000) == 1);
    assert(hs_cast(0, _hs_type_real, _hs_type_boolean, bits(0.f)) == 1);
    assert(hs_cast(0, _hs_type_real, _hs_type_boolean, bits(-0.f)) == 0);
    assert(hs_cast(0, _hs_type_string, _hs_type_boolean, 1) == 1);
    assert(hs_cast(0, _hs_type_short_integer, _hs_type_long_integer, 0xffff) == -1);
    assert(hs_cast(0, _hs_type_long_integer, _hs_type_short_integer, -1) == 0xffff);
    assert(hs_cast(0, _hs_type_real, _hs_type_long_integer, bits(-2.75f)) == -2);
    assert(hs_cast(0, _hs_type_team, _hs_type_real, 0xffff) == bits(0.f));
    assert(hs_cast(0, _hs_type_object_name, _hs_type_unit, 2048) == NONE);
    assert(hs_cast(0, _hs_type_object_name, _hs_type_object_list, -1) == NONE);
    assert(hs_cast(0, _hs_type_object, _hs_type_object_list, NONE) == NONE);
    assert(hs_cast(0, _hs_type_ai, _hs_type_object_list, NONE) == NONE);
    assert(hs_cast(0, _hs_type_ai, _hs_type_object_list, 18) == 31 && count == 0);
    actors[0].unit_index = NONE;
    assert(hs_cast(0, _hs_type_ai, _hs_type_unit, 17) == NONE);
    assert(hs_cast(0, _hs_type_ai, _hs_type_object_list, 17) == 31 && count == 3);
    std::puts("All registered samples and scalar, name, AI and list edge checks passed");
}
