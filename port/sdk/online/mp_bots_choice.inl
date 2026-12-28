// What a bot does, one thing at a time. (Included by mp_bots.cpp inside its anonymous namespace.)
//
// Staying alive comes before a fight, and a fight before an errand: the objective, a teammate's call, a job from the
// team, a weapon, a hunt, a place to watch from. An errand is chosen once, by what each is worth, and then seen through.
// It is looked at again only when there is a reason to:
//   - there is none in hand, it is done, or it gets nowhere;
//   - a fight or a dash to cover is over;
//   - something clearly better has turned up;
//   - it has been a few seconds.
// The one in hand counts for a little extra each time, so it takes a better reason than a coin's toss to drop it.
// This file is the rule and nothing else: no engine, no map, no dice. What there is to choose from: mp_bots_step_decide.inl.

struct s_offer {
    int kind;          // _intent_*
    int sub;           // which sort of it (a plan's kind, a task's kind)
    long key;          // who or what it is about. The same kind and key is the same errand, wherever that has got to
    real_point3d where;
    float worth;
    int mode;          // _bot_mode_*
    bool stay;         // be there, rather than get there
    bool must;         // the game asks it: never given up as hopeless, only gone about another way
    long news;         // when what it goes by was last seen or heard, 0 when that is not the point
};

enum e_look {
    _look_none, _look_idle, _look_done, _look_hopeless, _look_fight_over, _look_better, _look_review,
};

struct s_errand : s_offer {
    long since, review;
    long progress;     // when it last got nearer
    float best;        // how near that was
    real_point3d ground;
    long ground_tick;  // when it last covered some ground
    long noway;        // since when there has been no way there, 0: there is one
    int failures;      // times it got nowhere, for one that cannot be given up
};

struct s_shunned { int kind; long key; real_point3d where; long from, until; };

struct s_choice {
    long unit, last;
    long asked_since;  // since when it has had the task it has (brain.task)
    unsigned long asked_moment; // and how the game stood when it was given it
    s_errand now;
    bool busy;         // in a fight or on the way to cover: the errand waits
    long busy_since;
    long looked;       // when it last looked at everything
    s_shunned shunned[4];
    long contact;      // the enemy it has decided to stop for, or not
    bool passing;
    long contact_until;
    int seen_kind[8];  // what was on offer without looking for it, the last time it looked
    long seen_key[8];
    int seen;
};

static const long k_choice_review = 120;
static const float k_choice_stay = 0.9f;
static const float k_choice_unavailable = -1e6f;

// The game or the team asks for something else than it is doing. Changes over at once when what it is doing makes no more
// sense, when the game has moved on (a flag taken, a hill gone), or for something more urgent. Otherwise it finishes what
// it is at for a while: there is always somebody a step nearer, and turning round for every one of them gets nobody there.
static bool choice_keeps_task(const s_choice &c, unsigned long moment, int kind, int weight, bool shy, int new_weight, bool new_shy,
    float patient, long now)
{
    return kind && c.asked_since && moment == c.asked_moment && new_weight <= weight && shy == new_shy &&
        now - c.asked_since < 240 + (long)(60.0f * patient);
}

static bool offer_same(const s_offer &a, const s_offer &b)
{
    return a.kind == b.kind && a.key == b.key;
}

static bool choice_shunned(const s_choice &c, const s_offer &o, long now)
{
    for (const s_shunned &s : c.shunned) {
        if (now < s.until && o.news <= s.from && s.kind == o.kind && (s.key == o.key || vec_dist_sq(s.where, o.where) < 9.0f))
            return true;
    }
    return false;
}

// Leaves it alone until then, unless there is news of it.
static void choice_shun(s_choice &c, const s_offer &o, long now, long until)
{
    s_shunned *slot = &c.shunned[0];
    for (s_shunned &s : c.shunned) {
        if (s.until < slot->until)
            slot = &s;
    }
    *slot = { o.kind, o.key, o.where, now, until };
}

static void choice_take(s_choice &c, const s_offer &o, const real_point3d &at, long now, float patient)
{
    const bool same = c.now.kind && offer_same(c.now, o);
    static_cast<s_offer &>(c.now) = o;
    c.now.review = now + k_choice_review + (long)(45.0f * patient);
    if (same)
        return;
    c.now.since = c.now.progress = c.now.ground_tick = now;
    c.now.best = vec_dist(at, o.where);
    c.now.ground = at;
    c.now.noway = 0;
    c.now.failures = 0;
}

// Is it getting there? False once it has got nowhere for too long: three seconds on the spot, ten seconds no nearer, or a
// second and a half with no way there at all. `waiting`: it is there, or standing about on purpose, or busy.
static bool choice_gets_on(s_errand &e, const real_point3d &at, bool waiting, bool noway, long now)
{
    if (waiting) {
        e.progress = e.ground_tick = now;
        e.ground = at;
        e.best = vec_dist(at, e.where);
        e.noway = 0;
        return true;
    }
    const float d = vec_dist(at, e.where);
    if (d < e.best - 0.7f) {
        e.best = d;
        e.progress = now;
        e.failures = 0;
    }
    if (vec_dist(at, e.ground) > 3.0f) {
        e.ground = at;
        e.ground_tick = now;
    }
    if (!noway)
        e.noway = 0;
    else if (!e.noway)
        e.noway = now;
    if ((now - e.progress < 90 || now - e.ground_tick < 90) && now - e.progress < 300 && !(e.noway && now - e.noway > 45))
        return true;
    e.progress = e.ground_tick = now;
    e.ground = at;
    e.best = d;
    e.noway = 0;
    return false;
}

// The best of them, -1 for none. `going`: which way it is moving, not at all when still.
static int choice_pick(const s_choice &c, const s_offer *o, int n, const float *lean, const real_point3d &at,
    const real_vector3d &going, float patient, long now, float *values)
{
    const float speed = sqrtf(going.i * going.i + going.j * going.j);
    int best = -1;
    float most = -1e9f;
    for (int i = 0; i < n; i++) {
        float v = o[i].worth + (lean ? lean[i] : 0.0f);
        if (c.now.kind && offer_same(c.now, o[i])) {
            v += k_choice_stay + 0.2f * patient;
        } else if (!o[i].must && !o[i].stay && speed > 0.65f) {
            // Turning right round takes a better reason than going on.
            const float x = o[i].where.x - at.x, y = o[i].where.y - at.y, d = sqrtf(x * x + y * y);
            if (d > 3.0f && x * going.i + y * going.j < -0.5f * d * speed)
                v -= 0.6f;
        }
        if (!o[i].must && choice_shunned(c, o[i], now))
            v -= 4.0f;
        if (values)
            values[i] = v;
        // A failed destination stays in the recording, but cannot win again even if it was the only offer.
        if (o[i].worth != k_choice_unavailable && v > most) {
            most = v;
            best = i;
        }
    }
    return best;
}

// Has something turned up that was not there the last time it looked, and is it clearly better than what it is doing?
static bool choice_better(const s_choice &c, const s_offer *o, int n, long now)
{
    for (int i = 0; i < n; i++) {
        bool known = c.now.kind && offer_same(c.now, o[i]);
        for (int k = 0; k < c.seen && !known; k++)
            known = c.seen_kind[k] == o[i].kind && c.seen_key[k] == o[i].key;
        if (!known && o[i].worth > c.now.worth + k_choice_stay && !choice_shunned(c, o[i], now) &&
            (o[i].must || now - c.looked >= 30))
            return true;
    }
    return false;
}

static void choice_looked(s_choice &c, const s_offer *o, int n, long now)
{
    c.looked = now;
    c.seen = n < 8 ? n : 8;
    for (int i = 0; i < c.seen; i++) {
        c.seen_kind[i] = o[i].kind;
        c.seen_key[i] = o[i].key;
    }
}
