// Exercise real table writes and selection, without instantiating collision agents.
// Callback values are inert integers. The test never invokes geometry routines.
#include <cassert>
#include <cstdio>
#ifndef _MSC_VER
#define __forceinline inline
#endif
using phys_bool = bool;
using phys_shape_type = int;
enum { PHYS_SHAPE_CONVEX = 1, PHYS_SHAPE_SPHERE = 3, PHYS_SHAPE_TRIANGLE = 5, PHYS_AGENT_TYPE_BRIDGE = 1 };
namespace phys_narrow_agent {
using narrow_agent_kind = int;
enum narrow_agent_symmetry { NARROW_AGENT_SYMMETRIC, NARROW_AGENT_ASYMMETRIC, NARROW_AGENT_ASYMMETRIC_FLIPPED };
}
namespace phys_string { void format_string_n(char *, int, const char *, ...) {} }
const char *phys_get_shape_type_name(int) { return ""; }
struct phys_dispatcher;
struct phys_process_collision_input { phys_dispatcher *m_agent_dispatcher; bool m_create_pred_agents; };
struct phys_collider {
    int kind;
    phys_collider *get_shape() { return this; }
    int get_type_id() const { return kind; }
};
struct phys_sphere_triangle_agent {
    static void register_agent(phys_dispatcher *);
    enum { create_tri_sphere_agent, create_sphere_tri_agent, static_penetrations, static_closest_points };
};
struct phys_sphere_capsule_agent {};
struct phys_iterative_linear_cast_agent { enum { static_sweep_cast }; };
template<class T> struct phys_symmetric_agent_linear_cast {
    enum { static_penetrations, static_closest_points, static_sweep_cast };
};
enum { create, process, compute_sep_normal, cleanup, bridge_remove_point,
       commit_potential, mark_zombie_entry, destroy };

struct phys_dispatcher {
    struct shape_inheritance { int m_primary_type, m_alternate_type; };
    struct {
        shape_inheritance items[2]{{PHYS_SHAPE_SPHERE, PHYS_SHAPE_CONVEX},
                                   {PHYS_SHAPE_TRIANGLE, PHYS_SHAPE_CONVEX}};
        int getSize() const { return 2; }
        shape_inheritance &operator[](int i) { return items[i]; }
    } m_shape_inheritance;
    struct agent_funcs {
        int m_create_fn, m_penetrations_fn, m_closest_points_fn, m_linear_cast_func;
        bool m_flipped, m_predictive;
    } m_agent2_funcs[8];
    struct narrow_agent_funcs {
        int create, process, compute_sep_normal, cleanup, bridge_remove_point;
        int commit_potential, mark_zombie_entry, destroy;
        bool agent_is_predictive = false, symmetric = false;
    };
    struct narrow_agent_funcs_internal : narrow_agent_funcs {
        enum { DISPATCH_SYMMETRIC, AGENT_ORDER_DIRECT, AGENT_ORDER_FLIPPED };
        int m_agent_symmetry;
    } m_narrow_agent_funcs[12];
    bool m_agent_registered, m_narrow_agent_registered, m_checks_enabled;
    int m_agent2_type_count = 1, m_narrow_agent_type_count = 2; // Reserve null and bridge.
    unsigned char m_agent2_types[32][32], m_agent2_types_pred[32][32];
    unsigned char m_narrow_agent_types[32][32], m_narrow_agent_types_pred[32][32];
    struct dispatch_debug_entry { unsigned char m_data[3]; };
    using debug_table = dispatch_debug_entry[32][32];
    debug_table *m_debug_table, *m_debug_table_pred, *m_debug_table3, *m_debug_table3_pred;
    void register_agent_internal(unsigned char (*)[32], int, int, int, int, int, debug_table *, int);
    void register_collision_agent(agent_funcs &, int, int);
    int register_narrow_agent(narrow_agent_funcs &, int, int);
    // The driver adds the three actual inline lookup methods and closes this type.
#include "decisions.inc"

int main() {
    phys_dispatcher d{};
    phys_collider sphere{PHYS_SHAPE_SPHERE}, triangle{PHYS_SHAPE_TRIANGLE};
    auto check = [&](phys_collider a, phys_collider b, bool predictive, int expected, int flip) {
        int id, flipped;
        phys_pair_agent_get_type(&a, &b, {&d, predictive}, id, flipped);
        assert(id == expected && flipped == flip);
    };

    // Replay only the relevant subsequence of register_all_agents. IDs are fixture-local.
    register_narrow_agent(&d, PHYS_SHAPE_CONVEX, PHYS_SHAPE_CONVEX);
    int generic = d.m_narrow_agent_type_count - 1;
    check(sphere, triangle, false, generic, 0);
    check(triangle, sphere, true, generic, 0);
    phys_sphere_triangle_agent::register_agent(&d);
    check(sphere, triangle, false, PHYS_AGENT_TYPE_BRIDGE, 0);
    check(triangle, sphere, false, PHYS_AGENT_TYPE_BRIDGE, 1);
    check(triangle, sphere, true, generic, 0);

    register_narrow_agent(&d, PHYS_SHAPE_TRIANGLE, PHYS_SHAPE_SPHERE);
    int first = d.m_narrow_agent_type_count - 1;
    check(triangle, sphere, true, first, 0);
    check(sphere, triangle, false, first, 1);
    register_narrow_agent(&d, PHYS_SHAPE_SPHERE, PHYS_SHAPE_TRIANGLE);
    int last = d.m_narrow_agent_type_count - 1;
    check(sphere, triangle, false, last, 0);
    check(triangle, sphere, false, last, 1);
    check(sphere, triangle, true, last, 0);
    check(triangle, sphere, true, last, 1);

    // Wildcards cover 1..31 and leave zero alone, even with an existing specialized match.
    d.register_agent_internal(d.m_narrow_agent_types, 9, -1, -1, -1, -1, nullptr, 0);
    assert(d.m_narrow_agent_types[0][1] == 0 && d.m_narrow_agent_types[1][0] == 0);
    assert(d.m_narrow_agent_types[3][5] == 9 && d.m_narrow_agent_types[31][31] == 9);
    check(sphere, triangle, true, last, 0);
    std::puts("Convex inheritance, sphere/triangle bridge, flipped order and predictive lookup passed");
}
