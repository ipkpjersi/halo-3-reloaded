// A guard or escort who crosses the outer boundary first closes the gap.
// Reconsider optional detours at the inner boundary, or on reassignment.
struct s_post_return {
    int kind, key;
    long object;
    bool closing;
};

static bool post_return_update(s_post_return &s, int kind, int key, long object,
    float radius, float distance)
{
    if (!kind || s.kind != kind || s.key != key || s.object != object)
        s = {kind, key, object, false};
    if (kind) {
        if (distance > radius) s.closing = true;
        else if (distance <= radius * .7f) s.closing = false;
    }
    return s.closing;
}

static bool post_allows_detour(bool closing, float radius, float pickup_distance)
{
    return !closing && pickup_distance <= radius * .9f;
}
