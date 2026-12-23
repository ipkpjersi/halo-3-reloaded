// ---- Ground that touches is joined (included by mp_bots.cpp and the route lab) ----
//
// The bots know a level twice over: the floor itself, in rectangles with the edges walked over between them
// (mp_bots_surface.inl), and the waypoints routes are planned on. The two did not always agree. A waypoint is linked
// to the next only where the way between them is nearly straight, so two that share a bend or a doorway could have no
// link at all, and a route from one to the other went right round the building. A waypoint left with no link was taken
// off the map, and the floor round it with it. And in the maps that ship with the game some floor belongs to a
// waypoint on a ledge above it.
//
// People's own play showed what that costs: four in every hundred of the ways they took on foot, a bot would only
// have gone the long way round. So once the map is loaded, whatever made it (shipped, saved or surveyed just now):
//   - floor that belongs to a waypoint on another level goes to the one it is walked to from;
//   - two waypoints whose floor touches, walked over both ways, are linked when there is no short way between them;
//   - one that was taken off the map comes back when that link shows it can be walked to and from.
// Each link is walked with rays along the line the bot would take before it is made. Nothing here knows one map from
// another.

struct s_ground_pair {
    short a, b;
    float d;
};

struct s_ground_join {
    int phase;          // 0 to do, 1 joining, 2 done
    int count, cursor, pass;
    bool again;
    int linked, revived, refused, moved;
    s_ground_pair pair[6000];
};
static s_ground_join g_ground;

static void ground_reset(void)
{
    g_ground.phase = g_ground.linked = g_ground.revived = 0;
}

static bool ground_two_way(int from, int to)
{
    const s_surf_rect &r = g_surf.rects[to];
    for (int i = 0; i < r.portal_count; ++i) {
        if (g_surf.portals[r.portal_first + i].to == from)
            return true;
    }
    return false;
}

// Floor on another level than its waypoint: to the waypoint of a piece of floor beside it, on its own level.
static bool ground_owner(int id)
{
    s_surf_rect &r = g_surf.rects[id];
    if (r.owner < 0 || r.owner >= g_nav.count)
        return false;
    const real_point3d &old = g_nav.nodes[r.owner].pos;
    if (old.z >= r.zlo - 0.65f && old.z <= r.zhi + 0.65f)
        return false;
    const real_point3d centre = surf_rect_center(id);
    float best = 3.5f * 3.5f;
    int owner = -1;
    for (int i = 0; i < r.portal_count; ++i) {
        const int next = g_surf.portals[r.portal_first + i].to;
        const int n = g_surf.rects[next].owner;
        if (!surf_rect_alive(next) || n == r.owner)
            continue;
        const real_point3d &q = g_nav.nodes[n].pos;
        if (q.z < r.zlo - 0.5f || q.z > r.zhi + 0.5f)
            continue;
        const float d = vec_dist_sq(q, centre);
        if (d < best && ground_two_way(id, next)) {
            best = d;
            owner = n;
        }
    }
    if (owner < 0)
        return false;
    r.owner = (short)owner;
    return true;
}

static int ground_pair_order(const void *x, const void *y)
{
    const s_ground_pair &a = *(const s_ground_pair *)x, &b = *(const s_ground_pair *)y;
    if (a.a != b.a)
        return a.a < b.a ? -1 : 1;
    return a.b < b.b ? -1 : a.b > b.b ? 1 : 0;
}

static int ground_pair_nearest(const void *x, const void *y)
{
    const s_ground_pair &a = *(const s_ground_pair *)x, &b = *(const s_ground_pair *)y;
    if (a.d != b.d)
        return a.d < b.d ? -1 : 1;
    return ground_pair_order(x, y);
}

// Every two waypoints whose floor touches and that are not linked both ways, each once, nearest first.
static void ground_begin(void)
{
    s_ground_join &g = g_ground;
    memset(&g, 0, sizeof(g));
    g.phase = 2;
    if (!g_surf.ready)
        return;
    for (int pass = 0; pass < 2; ++pass) {
        for (int r = 0; r < g_surf.h.rect_count; ++r)
            g.moved += ground_owner(r) ? 1 : 0;
    }
    const int room = (int)(sizeof(g.pair) / sizeof(g.pair[0]));
    auto squeeze = [&]() {
        qsort(g.pair, (size_t)g.count, sizeof(g.pair[0]), ground_pair_order);
        int n = 0;
        for (int i = 0; i < g.count; ++i) {
            if (n == 0 || g.pair[n - 1].a != g.pair[i].a || g.pair[n - 1].b != g.pair[i].b)
                g.pair[n++] = g.pair[i];
        }
        g.count = n;
    };
    for (int r = 0; r < g_surf.h.rect_count; ++r) {
        const s_surf_rect &R = g_surf.rects[r];
        for (int k = 0; k < R.portal_count; ++k) {
            const int to = g_surf.portals[R.portal_first + k].to;
            const int a = R.owner, b = g_surf.rects[to].owner;
            if (a >= b || a < 0 || b >= g_nav.count)
                continue; // (the other way round comes up from the other side)
            const s_bot_waypoint &wa = g_nav.nodes[a], &wb = g_nav.nodes[b];
            if (wa.kind == 7 || wb.kind == 7 || (bot_map_has_link(wa, b) && bot_map_has_link(wb, a)) ||
                !ground_two_way(r, to))
                continue;
            const float d = vec_dist(wa.pos, wb.pos);
            if (d > 7.5f)
                continue;
            if (g.count >= room) {
                squeeze();
                if (g.count >= room)
                    break;
            }
            s_ground_pair &p = g.pair[g.count++];
            p.a = (short)a;
            p.b = (short)b;
            p.d = d;
        }
    }
    squeeze();
    qsort(g.pair, (size_t)g.count, sizeof(g.pair[0]), ground_pair_nearest);
    g.phase = 1;
}

// Along the floor from one to the other: the way there is, and rays down the middle of it at the knee and the chest.
// (The survey walked each cell of it for the width of a body. This is for what has been put there since.)
static bool ground_walk(int a, int b, float *length)
{
    const real_point3d &from = g_nav.nodes[a].pos, &to = g_nav.nodes[b].pos;
    real_point3d pts[10];
    short rects[64];
    int n = 0, m = 0;
    if (!surf_line(from, to, vec_dist_2d(from, to) * 1.7f + 3.0f, pts, &n, 10, rects, &m, 64, length, nullptr) || n < 1 ||
        vec_dist_sq(pts[n - 1], to) > 0.01f)
        return false;
    // (The way must stay on the floor of the two.)
    for (int i = 0; i < m; ++i) {
        const int o = g_surf.rects[rects[i]].owner;
        if (o != a && o != b)
            return false;
    }
    real_point3d at = from;
    for (int i = 0; i < n; ++i) {
        const real_vector3d d = { pts[i].x - at.x, pts[i].y - at.y, pts[i].z - at.z };
        if (d.i * d.i + d.j * d.j > 0.01f) {
            const real_point3d knee = { at.x, at.y, at.z + 0.30f }, chest = { at.x, at.y, at.z + 0.55f };
            if (bot_ray_static(chest, d, 0) || (fabsf(d.k) < 0.25f && bot_ray_static(knee, d, 0)))
                return false;
        }
        at = pts[i];
    }
    return true;
}

// Is there no way on the graph that is nearly as short? (Not by way of a waypoint that is off the map.)
static bool ground_far(int a, int b, float length)
{
    int way[3] = { -1, -1, -1 };
    if (bot_map_has_link(g_nav.nodes[a], b))
        return false;
    const int n = nav_short_way(a, b, length * 1.35f + 1.0f, way);
    for (int i = 0; i < n; ++i) {
        if (way[i] >= 0 && g_nav.nodes[way[i]].kind == 5)
            return true;
    }
    return n == 0;
}

// A few pairs a tick. `allowed` says whether a waypoint may be used at all (the edge of the map, things on it).
template<class Allowed> static bool ground_tick(int budget, Allowed allowed)
{
    s_ground_join &g = g_ground;
    if (g.phase == 0)
        ground_begin();
    while (g.phase == 1 && budget > 0) {
        if (g.cursor >= g.count) {
            // (One that came back can bring back the next.)
            if (g.again && ++g.pass < 6) {
                g.again = false;
                g.cursor = 0;
                continue;
            }
            g.phase = 2;
            break;
        }
        const s_ground_pair p = g.pair[g.cursor++];
        s_bot_waypoint &wa = g_nav.nodes[p.a], &wb = g_nav.nodes[p.b];
        const bool dead_a = wa.kind == 5, dead_b = wb.kind == 5;
        if ((dead_a && dead_b) || (g.pass > 0 && !dead_a && !dead_b) ||
            (bot_map_has_link(wa, p.b) && bot_map_has_link(wb, p.a)))
            continue;
        --budget;
        if (!allowed(p.a, p.b))
            continue;
        const unsigned char was_a = wa.kind, was_b = wb.kind;
        if (dead_a)
            wa.kind = 4;
        if (dead_b)
            wb.kind = 4;
        float there = 0.0f, back = 0.0f;
        if (!ground_walk(p.a, p.b, &there) || !ground_walk(p.b, p.a, &back)) {
            wa.kind = was_a;
            wb.kind = was_b;
            g.refused++;
            continue;
        }
        const bool full = wa.neighbor_count >= BOT_MAX_NEIGHBORS || wb.neighbor_count >= BOT_MAX_NEIGHBORS;
        if (full && (dead_a || dead_b)) {
            wa.kind = was_a;
            wb.kind = was_b;
            continue;
        }
        if (wa.neighbor_count < BOT_MAX_NEIGHBORS && ground_far(p.a, p.b, there)) {
            nav_add_edge(p.a, p.b);
            g.linked++;
        }
        if (wb.neighbor_count < BOT_MAX_NEIGHBORS && ground_far(p.b, p.a, back)) {
            nav_add_edge(p.b, p.a);
            g.linked++;
        }
        if (dead_a || dead_b) {
            g.revived++;
            g.again = true;
        }
    }
    return g.phase == 2;
}
