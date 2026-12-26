// port/sdk/online/service_record_files.c: the offline Service Record's files (service_record.h), all under
// <data>/service-record:
//
//   games/<time>-<id>.json  each game a signed-in player of this PC finished, written once (durably) and never
//                           rewritten: the record itself. Everything in data/ is made from these files, and made again
//                           from them whenever it is missing, does not match or is of an older layout.
//   maps/<stem>.jpg         each map's thumbnail, the game's own picture, copied out of its BLF the first time.
//   index.html              the page (port/data/service_record/index.html, built in), laid out like Bungie.net's Career
//                           Stats. It holds no games: it loads data/ with <script> elements, which work for a page
//                           opened from disk.
//   data/state.bin          the running totals, read and written here alone: the players, maps, weapons, skill, and a
//                           bucket of numbers for each player, kind of game, map and game type.
//   data/summary.js         the totals for the page: Career Stats and the header, however many games there are.
//   data/rows-<n>.js        the game list, 500 games a file, oldest first: the histories page through it.
//   data/games-<n>.js       the carnage reports, up to 50 games a file, loaded when a game in a history is opened.
//
// After a game only the game's own JSON is new: the last file of each list gets its line, and the totals and summary
// are written again, none of them more than a few megabytes however many games came before, so a game is recorded as
// quickly at game 100,000 as at game 1. Kinds of game: 0 a Custom Game, 1 Social, 2 Ranked (only a matchmade game,
// as its results say, is Social or Ranked). data/ is written without flushing: the JSON is the record, and anything
// in data/ that a crash cut short no longer matches the totals and is made again.
//
// Host C with no C library (the Windows build has none): static buffers and the port's storage functions.
#include "service_record.h"
#include "live.h"
#include "../kernel/storage.h"
#include "../kernel/storage_host.h"
#include "../runtime/config_host.h"
#include "../runtime/port_config.h"
#include "../xam/xam_profile.h"

PORT_MS_ABI void port_write_error(const char *text);

#define SR_GAME_CAPACITY (128u * 1024u) // one game's JSON: about 3 KB with 16 players
#define SR_PATH PORT_STORAGE_PATH
#define SR_NAME PORT_SERVICE_RECORD_TEXT

// ---- the Live server a game was played on ----

// Each Live server gives a gamertag an xuid of its own, so one gamertag played on two servers is two players here, and
// the page names each one's server to tell them apart. The server is the one this run plays on: HALO3_LIVE_SERVER,
// which holds the launch's --live (run-halo3.sh's --ip gives it too) or, when the launch gave none, halo3.ini's
// live_server (port_config_init puts it there).
static char g_servers[PORT_SERVICE_RECORD_LOCAL][SR_NAME]; // the server of each signed-in player of the game being saved

static char sr_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}

// `url` without its scheme or a trailing '/' ("https://Host:8080/" -> "Host:8080"): where that starts, *length its size.
static const char *sr_server_address(const char *url, unsigned int *length)
{
    static const char *const schemes[2] = { "https://", "http://" };
    const char *p = url ? url : "";
    for (int s = 0; s < 2; s++) {
        unsigned int n = 0;
        while (schemes[s][n] && sr_lower(p[n]) == schemes[s][n])
            n++;
        if (!schemes[s][n]) {
            p += n;
            break;
        }
    }
    unsigned int n = 0;
    while (p[n])
        n++;
    while (n > 0 && p[n - 1] == '/')
        n--;
    *length = n;
    return p;
}

// The server the signed-in player with this xuid played on: "Halo 3 Online" for the default one, otherwise its address
// ("127.0.0.1:8080"); "Offline" when they were not signed in to one (Live off, or the sign-in failed).
static void sr_server_name(unsigned long long xuid, char *out, unsigned int size)
{
    int signed_in = 0;
    for (unsigned int user = 0; user < 4 && !signed_in; user++)
        signed_in = port_profile_signed_in(user) && port_profile_user_owns_xuid(user, xuid) &&
            port_live_user_signed_in(user);
    unsigned int length = 0, default_length = 0;
    const char *address = sr_server_address(port_config_host_getenv("HALO3_LIVE_SERVER"), &length);
    const char *standard = sr_server_address(port_config_default(PORT_SETTING_LIVE_SERVER), &default_length);
    int same = length == default_length;
    for (unsigned int i = 0; same && i < length; i++)
        same = sr_lower(address[i]) == sr_lower(standard[i]);
    if (!signed_in || length == 0) {
        address = "Offline";
        length = 7;
    } else if (same) {
        address = "Halo 3 Online";
        length = 13;
    }
    unsigned int n = 0;
    for (; n < length && n + 1 < size; n++)
        out[n] = address[n];
    if (size)
        out[n] = 0;
}

// ---- text into a fixed buffer ----

typedef struct sr_text {
    char *data;
    unsigned int length, capacity;
    int overflow;
} sr_text;

static void sr_put(sr_text *t, const char *s, unsigned int n)
{
    if (t->overflow || t->length + n >= t->capacity) {
        t->overflow = 1;
        return;
    }
    __builtin_memcpy(t->data + t->length, s, n);
    t->length += n;
    t->data[t->length] = 0;
}

static unsigned int sr_length(const char *s)
{
    unsigned int n = 0;
    while (s[n])
        n++;
    return n;
}

static void sr_str(sr_text *t, const char *s)
{
    sr_put(t, s, sr_length(s));
}

static void sr_u64(sr_text *t, unsigned long long v)
{
    char digits[24];
    int n = 0;
    do {
        digits[n++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    } while (v && n < 24);
    char out[24];
    for (int i = 0; i < n; i++)
        out[i] = digits[n - 1 - i];
    sr_put(t, out, (unsigned int)n);
}

static void sr_int(sr_text *t, int v)
{
    if (v < 0) {
        sr_put(t, "-", 1);
        sr_u64(t, (unsigned long long)(-(long long)v));
    } else {
        sr_u64(t, (unsigned long long)v);
    }
}

static void sr_hex16(sr_text *t, unsigned long long v)
{
    static const char k_hex[] = "0123456789ABCDEF";
    char out[16];
    for (int i = 15; i >= 0; i--) {
        out[i] = k_hex[v & 15u];
        v >>= 4;
    }
    sr_put(t, out, 16);
}

// A JSON string. Besides quotes, backslashes and control characters, < > & are written as \u escapes, so no name can
// end the page's <script> element.
static void sr_json_string(sr_text *t, const char *s)
{
    static const char k_hex[] = "0123456789abcdef";
    sr_put(t, "\"", 1);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            char esc[2] = { '\\', (char)c };
            sr_put(t, esc, 2);
        } else if (c < 0x20 || c == '<' || c == '>' || c == '&') {
            char esc[6] = { '\\', 'u', '0', '0', k_hex[c >> 4], k_hex[c & 15] };
            sr_put(t, esc, 6);
        } else {
            sr_put(t, (const char *)&c, 1);
        }
    }
    sr_put(t, "\"", 1);
}

static void sr_key(sr_text *t, const char *key)
{
    sr_put(t, "\"", 1);
    sr_str(t, key);
    sr_put(t, "\":", 2);
}

static void sr_int_array(sr_text *t, const int *values, int count)
{
    sr_put(t, "[", 1);
    for (int i = 0; i < count; i++) {
        if (i)
            sr_put(t, ",", 1);
        sr_int(t, values[i]);
    }
    sr_put(t, "]", 1);
}

// ---- one game as JSON ----

static void sr_game_json(sr_text *t, const port_service_record_game *g, const char *image)
{
    sr_put(t, "{", 1);
    sr_key(t, "time");
    sr_u64(t, g->time);
    sr_str(t, ",");
    sr_key(t, "id");
    sr_put(t, "\"", 1);
    sr_hex16(t, g->unique_id);
    sr_put(t, "\",", 2);
    sr_key(t, "map");
    sr_json_string(t, g->map);
    sr_str(t, ",");
    sr_key(t, "map_variant");
    sr_json_string(t, g->map_variant);
    sr_str(t, ",");
    sr_key(t, "gametype");
    sr_json_string(t, g->gametype);
    sr_str(t, ",");
    sr_key(t, "playlist");
    sr_json_string(t, g->playlist);
    sr_str(t, ",");
    sr_key(t, "matchmaking");
    sr_int(t, g->matchmaking);
    sr_str(t, ",");
    sr_key(t, "ranked");
    sr_int(t, g->ranked);
    sr_str(t, ",");
    sr_key(t, "image");
    sr_json_string(t, image);
    sr_str(t, ",");
    sr_key(t, "map_id");
    sr_int(t, g->map_id);
    sr_str(t, ",");
    sr_key(t, "engine");
    sr_int(t, g->engine);
    sr_str(t, ",");
    sr_key(t, "teams");
    sr_int(t, g->teams);
    sr_str(t, ",");
    sr_key(t, "seconds");
    sr_int(t, g->seconds);
    sr_str(t, ",");
    sr_key(t, "team_scores");
    sr_int_array(t, g->team_scores, 16);
    sr_str(t, ",");
    sr_key(t, "team_standings");
    sr_int_array(t, g->team_standings, 16);
    sr_str(t, ",");
    sr_key(t, "players");
    sr_put(t, "[", 1);
    for (int i = 0; i < g->roster_count && i < PORT_SERVICE_RECORD_PLAYERS; i++) {
        const port_service_record_roster *p = &g->roster[i];
        if (i)
            sr_put(t, ",", 1);
        sr_put(t, "{", 1);
        sr_key(t, "name");
        sr_json_string(t, p->name);
        sr_str(t, ",");
        sr_key(t, "team");
        sr_int(t, p->team);
        sr_str(t, ",");
        sr_key(t, "place");
        sr_int(t, p->standing);
        sr_str(t, ",");
        sr_key(t, "score");
        sr_int(t, p->score);
        sr_str(t, ",");
        sr_key(t, "kills");
        sr_int(t, p->kills);
        sr_str(t, ",");
        sr_key(t, "deaths");
        sr_int(t, p->deaths);
        sr_str(t, ",");
        sr_key(t, "assists");
        sr_int(t, p->assists);
        sr_str(t, ",");
        sr_key(t, "bot");
        sr_int(t, p->bot);
        sr_str(t, ",");
        sr_key(t, "me");
        sr_int(t, p->local);
        sr_put(t, "}", 1);
    }
    sr_str(t, "],");
    sr_key(t, "me");
    sr_put(t, "[", 1);
    for (int i = 0; i < g->local_count && i < PORT_SERVICE_RECORD_LOCAL; i++) {
        const port_service_record_player *p = &g->local[i];
        if (i)
            sr_put(t, ",", 1);
        sr_put(t, "{", 1);
        sr_key(t, "xuid");
        sr_put(t, "\"", 1);
        sr_hex16(t, p->xuid);
        sr_put(t, "\",", 2);
        sr_key(t, "name");
        sr_json_string(t, p->name);
        sr_str(t, ",");
        sr_key(t, "tag");
        sr_json_string(t, p->service_tag);
        sr_str(t, ",");
        sr_key(t, "server");
        sr_json_string(t, g_servers[i]);
        sr_str(t, ",");
        sr_key(t, "emblem");
        sr_str(t, "{");
        sr_key(t, "foreground");
        sr_int(t, p->emblem_foreground);
        sr_str(t, ",");
        sr_key(t, "background");
        sr_int(t, p->emblem_background);
        sr_str(t, ",");
        sr_key(t, "flags");
        sr_int(t, p->emblem_flags);
        sr_str(t, ",");
        sr_key(t, "colors");
        sr_int_array(t, p->emblem_colors, 3);
        sr_str(t, "},");
        sr_key(t, "armor");
        sr_int_array(t, p->armor_colors, 2);
        sr_str(t, ",");
        sr_key(t, "team");
        sr_int(t, p->team);
        sr_str(t, ",");
        sr_key(t, "place");
        sr_int(t, p->standing);
        sr_str(t, ",");
        sr_key(t, "score");
        sr_int(t, p->score);
        sr_str(t, ",");
        sr_key(t, "stats");
        sr_int_array(t, p->statistics, PORT_SERVICE_RECORD_STATISTICS);
        sr_str(t, ",");
        sr_key(t, "medals");
        sr_int_array(t, p->medals, PORT_SERVICE_RECORD_MEDALS);
        sr_str(t, ",");
        // [name, kills, deaths, betrayals, suicides, headshots] for each weapon or vehicle with something counted
        sr_key(t, "weapons");
        sr_put(t, "[", 1);
        int first = 1;
        for (int w = 0; w < PORT_SERVICE_RECORD_WEAPONS; w++) {
            const int *v = p->weapons[w];
            if (!v[0] && !v[1] && !v[2] && !v[3] && !v[4])
                continue;
            if (!first)
                sr_put(t, ",", 1);
            first = 0;
            sr_put(t, "[", 1);
            if (g->weapon_names[w][0]) {
                sr_json_string(t, g->weapon_names[w]);
            } else {
                sr_str(t, "\"Weapon ");
                sr_int(t, w);
                sr_str(t, "\"");
            }
            for (int k = 0; k < 5; k++) {
                sr_put(t, ",", 1);
                sr_int(t, v[k]);
            }
            sr_put(t, "]", 1);
        }
        sr_str(t, "]}");
    }
    sr_str(t, "]}");
}

// ---- the map's picture ----

static unsigned char g_image_buffer[1024u * 1024u]; // one map image BLF (the disc's are about 23 KB)

static unsigned int sr_be32(const unsigned char *p)
{
    return (unsigned int)p[0] << 24 | (unsigned int)p[1] << 16 | (unsigned int)p[2] << 8 | (unsigned int)p[3];
}

static unsigned int sr_le32(const unsigned char *p)
{
    return (unsigned int)p[0] | (unsigned int)p[1] << 8 | (unsigned int)p[2] << 16 | (unsigned int)p[3] << 24;
}

// maps/<stem>.jpg (or .png) for the map's thumbnail (`xbox_path`, the game's name of its _sm.blf), copied out of the
// BLF's "mapi" chunk the first time the map is played; `out` "" when there is none.
static void sr_map_image(const char *xbox_path, char *out, unsigned int out_size)
{
    out[0] = 0;
    unsigned int length = sr_length(xbox_path), start = length;
    while (start > 0 && xbox_path[start - 1] != '\\' && xbox_path[start - 1] != '/' && xbox_path[start - 1] != ':')
        start--;
    unsigned int stem = length - start;
    if (stem > 4 && __builtin_memcmp(xbox_path + length - 4, ".blf", 4) == 0)
        stem -= 4;
    if (stem == 0 || stem > 96)
        return;
    for (unsigned int i = 0; i < stem; i++) {
        char c = xbox_path[start + i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            return;
    }
    static const char *const k_extensions[2] = { ".jpg", ".png" };
    char name[128], host[SR_PATH];
    for (int e = 0; e < 2; e++) { // already copied
        sr_text n = { name, 0, sizeof(name), 0 };
        sr_str(&n, "service-record/maps/");
        sr_put(&n, xbox_path + start, stem);
        sr_str(&n, k_extensions[e]);
        if (!n.overflow && port_storage_data_file(name, host) && port_host_entry_kind(host) == PORT_HOST_FILE) {
            sr_text o = { out, 0, out_size, 0 };
            sr_str(&o, name + sizeof("service-record/") - 1);
            if (o.overflow)
                out[0] = 0;
            return;
        }
    }
    char source[SR_PATH];
    unsigned long error = 0;
    unsigned int size = 0;
    if (!port_storage_path(xbox_path, PORT_STORAGE_READ, source, &error) ||
        port_host_read_file(source, g_image_buffer, sizeof(g_image_buffer), &size) != 0 || size < 0x30 + 20)
        return;
    // Chunks: a 4-byte tag, a 32-bit size (the chunk's, its 12-byte header included) and a version; big-endian on the
    // disc ("_blf"), little-endian with the tags reversed in the port's own files ("flb_").
    const int big = __builtin_memcmp(g_image_buffer, "_blf", 4) == 0;
    if (!big && __builtin_memcmp(g_image_buffer, "flb_", 4) != 0)
        return;
    const char *tag = big ? "mapi" : "ipam";
    unsigned int offset = 0;
    while (offset + 20 <= size) {
        unsigned int chunk = big ? sr_be32(g_image_buffer + offset + 4) : sr_le32(g_image_buffer + offset + 4);
        if (chunk < 12 || chunk > size - offset)
            return;
        if (__builtin_memcmp(g_image_buffer + offset, tag, 4) == 0) {
            // The chunk's body: the image's type, its length, its bytes.
            const unsigned char *body = g_image_buffer + offset + 12;
            unsigned int bytes = big ? sr_be32(body + 4) : sr_le32(body + 4);
            if (bytes < 8 || bytes > chunk - 20)
                return;
            const unsigned char *image = body + 8;
            int e;
            if (image[0] == 0xff && image[1] == 0xd8)
                e = 0;
            else if (image[0] == 0x89 && image[1] == 'P' && image[2] == 'N' && image[3] == 'G')
                e = 1;
            else
                return;
            sr_text n = { name, 0, sizeof(name), 0 };
            sr_str(&n, "service-record/maps/");
            sr_put(&n, xbox_path + start, stem);
            sr_str(&n, k_extensions[e]);
            if (n.overflow || !port_storage_data_file(name, host) || port_host_write_file_atomic(host, image, bytes) != 0)
                return;
            sr_text o = { out, 0, out_size, 0 };
            sr_str(&o, name + sizeof("service-record/") - 1);
            if (o.overflow)
                out[0] = 0;
            return;
        }
        offset += chunk;
    }
}

// ---- what the totals and the game list take from a game ----

#define SR_STAT_WON 2 // e_game_results_statistic
#define SR_STAT_TIED 3
#define SR_STAT_KILLS 8
#define SR_STAT_ASSISTS 9
#define SR_STAT_DEATHS 10

typedef struct sr_local {
    unsigned long long xuid;
    char name[SR_NAME];
    char tag[16];
    char server[SR_NAME]; // "" in a game recorded before servers were
    int emblem_foreground, emblem_background, emblem_flags;
    int emblem_colors[3];
    int armor_colors[2];
    int team, place, score;
    int won, tied; // the game's own counts
    int kills, deaths, assists;
    int medals[PORT_SERVICE_RECORD_MEDALS];
    int weapon_count;
    char weapon_names[PORT_SERVICE_RECORD_WEAPONS][SR_NAME];
    int weapons[PORT_SERVICE_RECORD_WEAPONS][3]; // kills, deaths, headshots
} sr_local;

typedef struct sr_entry {
    unsigned long long time;
    int matchmaking, ranked, engine, teams;
    char map[SR_NAME], map_variant[SR_NAME], gametype[SR_NAME], playlist[SR_NAME];
    char image[160];        // maps/<stem>.jpg, "" none
    int team_standings[16]; // -1 for a team not in the game
    int roster_count;       // everyone in the game
    int roster_first;       // how many of them placed first
    int local_count;
    sr_local local[PORT_SERVICE_RECORD_LOCAL];
} sr_entry;

static sr_entry g_entry;

static int sr_same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

// `s` into `out` (always terminated), cut short on a character boundary.
static void sr_copy(char *out, unsigned int size, const char *s)
{
    unsigned int n = 0;
    while (s[n] && n + 1 < size)
        n++;
    if (s[n])
        while (n > 0 && ((unsigned char)s[n] & 0xc0) == 0x80)
            n--;
    __builtin_memcpy(out, s, n);
    out[n] = 0;
}

static void sr_entry_from_game(const port_service_record_game *g, const char *image, sr_entry *e)
{
    __builtin_memset(e, 0, sizeof(*e));
    e->time = g->time;
    e->matchmaking = g->matchmaking ? 1 : 0;
    e->ranked = e->matchmaking && g->ranked ? 1 : 0;
    e->engine = g->engine;
    e->teams = g->teams ? 1 : 0;
    sr_copy(e->map, sizeof(e->map), g->map);
    sr_copy(e->map_variant, sizeof(e->map_variant), g->map_variant);
    sr_copy(e->gametype, sizeof(e->gametype), g->gametype);
    if (e->matchmaking)
        sr_copy(e->playlist, sizeof(e->playlist), g->playlist);
    sr_copy(e->image, sizeof(e->image), image);
    for (int t = 0; t < 16; t++)
        e->team_standings[t] = g->team_standings[t];
    for (int i = 0; i < g->roster_count && i < PORT_SERVICE_RECORD_PLAYERS; i++) {
        e->roster_count++;
        if (g->roster[i].standing == 0)
            e->roster_first++;
    }
    for (int i = 0; i < g->local_count && i < PORT_SERVICE_RECORD_LOCAL; i++) {
        const port_service_record_player *p = &g->local[i];
        sr_local *m = &e->local[e->local_count++];
        m->xuid = p->xuid;
        sr_copy(m->name, sizeof(m->name), p->name);
        sr_copy(m->tag, sizeof(m->tag), p->service_tag);
        sr_copy(m->server, sizeof(m->server), g_servers[i]);
        m->emblem_foreground = p->emblem_foreground;
        m->emblem_background = p->emblem_background;
        m->emblem_flags = p->emblem_flags;
        for (int c = 0; c < 3; c++)
            m->emblem_colors[c] = p->emblem_colors[c];
        m->armor_colors[0] = p->armor_colors[0];
        m->armor_colors[1] = p->armor_colors[1];
        m->team = p->team;
        m->place = p->standing;
        m->score = p->score;
        m->won = p->statistics[SR_STAT_WON];
        m->tied = p->statistics[SR_STAT_TIED];
        m->kills = p->statistics[SR_STAT_KILLS];
        m->deaths = p->statistics[SR_STAT_DEATHS];
        m->assists = p->statistics[SR_STAT_ASSISTS];
        for (int k = 0; k < PORT_SERVICE_RECORD_MEDALS; k++)
            m->medals[k] = p->medals[k];
        for (int w = 0; w < PORT_SERVICE_RECORD_WEAPONS; w++) {
            const int *v = p->weapons[w];
            if (!v[0] && !v[1] && !v[4])
                continue;
            const int k = m->weapon_count++;
            if (g->weapon_names[w][0]) {
                sr_copy(m->weapon_names[k], SR_NAME, g->weapon_names[w]);
            } else { // named as the game's JSON names it
                sr_text n = { m->weapon_names[k], 0, SR_NAME, 0 };
                sr_str(&n, "Weapon ");
                sr_int(&n, w);
            }
            m->weapons[k][0] = v[0];
            m->weapons[k][1] = v[1];
            m->weapons[k][2] = v[4];
        }
    }
}

// ---- a game's JSON read back (to make the record again) ----

typedef struct sr_json {
    const char *p, *end;
    int bad;
    int depth;
} sr_json;

static void js_space(sr_json *j)
{
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\n' || *j->p == '\r' || *j->p == '\t'))
        j->p++;
}

static int js_take(sr_json *j, char c)
{
    js_space(j);
    if (j->p < j->end && *j->p == c) {
        j->p++;
        return 1;
    }
    return 0;
}

static int js_hex(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static unsigned int js_unit(sr_json *j)
{
    unsigned int v = 0;
    for (int i = 0; i < 4; i++) {
        const int h = j->p < j->end ? js_hex((unsigned char)*j->p) : -1;
        if (h < 0) {
            j->bad = 1;
            return '?';
        }
        v = v << 4 | (unsigned int)h;
        j->p++;
    }
    return v;
}

static unsigned int sr_utf8(unsigned int c, unsigned char bytes[4])
{
    if (c < 0x80) {
        bytes[0] = (unsigned char)c;
        return 1;
    }
    if (c < 0x800) {
        bytes[0] = (unsigned char)(0xc0 | (c >> 6));
        bytes[1] = (unsigned char)(0x80 | (c & 0x3f));
        return 2;
    }
    if (c < 0x10000) {
        bytes[0] = (unsigned char)(0xe0 | (c >> 12));
        bytes[1] = (unsigned char)(0x80 | ((c >> 6) & 0x3f));
        bytes[2] = (unsigned char)(0x80 | (c & 0x3f));
        return 3;
    }
    bytes[0] = (unsigned char)(0xf0 | (c >> 18));
    bytes[1] = (unsigned char)(0x80 | ((c >> 12) & 0x3f));
    bytes[2] = (unsigned char)(0x80 | ((c >> 6) & 0x3f));
    bytes[3] = (unsigned char)(0x80 | (c & 0x3f));
    return 4;
}

// A string, decoded into `out` as UTF-8 (cut short to fit, always terminated); `out` 0 to pass over it.
static void js_string(sr_json *j, char *out, unsigned int size)
{
    unsigned int used = 0;
    int full = 0;
    if (out && size)
        out[0] = 0;
    if (!js_take(j, '"')) {
        j->bad = 1;
        return;
    }
    while (j->p < j->end && *j->p != '"') {
        unsigned int c = (unsigned char)*j->p++;
        unsigned char bytes[4];
        unsigned int length = 1;
        bytes[0] = (unsigned char)c;
        if (c == '\\') {
            if (j->p >= j->end)
                break;
            c = (unsigned char)*j->p++;
            switch (c) {
            case 'b': c = 8; break;
            case 'f': c = 12; break;
            case 'n': c = 10; break;
            case 'r': c = 13; break;
            case 't': c = 9; break;
            case '"': case '\\': case '/': break;
            case 'u':
                c = js_unit(j);
                if (c >= 0xd800 && c < 0xdc00 && j->end - j->p >= 6 && j->p[0] == '\\' && j->p[1] == 'u') {
                    j->p += 2;
                    const unsigned int low = js_unit(j);
                    c = low >= 0xdc00 && low < 0xe000 ? 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00) : '?';
                } else if (c >= 0xd800 && c < 0xe000) {
                    c = '?';
                }
                break;
            default:
                j->bad = 1;
                return;
            }
            length = sr_utf8(c, bytes);
        }
        if (!out || full)
            continue;
        if (used + length >= size) {
            full = 1;
            continue;
        }
        __builtin_memcpy(out + used, bytes, length);
        used += length;
        out[used] = 0;
    }
    if (j->p >= j->end) {
        j->bad = 1;
        return;
    }
    j->p++; // the closing quote
    if (full) { // no character left cut in two
        while (used > 0 && ((unsigned char)out[used - 1] & 0xc0) == 0x80)
            used--;
        if (used > 0 && (unsigned char)out[used - 1] >= 0xc0)
            used--;
        out[used] = 0;
    }
}

static long long js_number(sr_json *j)
{
    js_space(j);
    int negative = 0;
    if (j->p < j->end && *j->p == '-') {
        negative = 1;
        j->p++;
    }
    if (j->p >= j->end || *j->p < '0' || *j->p > '9') {
        j->bad = 1;
        return 0;
    }
    unsigned long long v = 0;
    while (j->p < j->end && *j->p >= '0' && *j->p <= '9')
        v = v * 10u + (unsigned long long)(*j->p++ - '0');
    // a fraction or an exponent (none are written): passed over
    while (j->p < j->end && (*j->p == '.' || *j->p == 'e' || *j->p == 'E' || *j->p == '+' || *j->p == '-' ||
                                (*j->p >= '0' && *j->p <= '9')))
        j->p++;
    return negative ? -(long long)v : (long long)v;
}

static int js_int(sr_json *j)
{
    const long long v = js_number(j);
    return v > 0x7fffffff ? 0x7fffffff : v < -0x7fffffff ? -0x7fffffff : (int)v;
}

static void js_skip(sr_json *j)
{
    js_space(j);
    if (j->p >= j->end || j->depth > 32) {
        j->bad = 1;
        return;
    }
    const char c = *j->p;
    if (c == '"') {
        js_string(j, 0, 0);
    } else if (c == '{' || c == '[') {
        const char close = c == '{' ? '}' : ']';
        j->p++;
        j->depth++;
        if (!js_take(j, close)) {
            do {
                if (c == '{') {
                    js_string(j, 0, 0);
                    if (!js_take(j, ':'))
                        j->bad = 1;
                }
                js_skip(j);
            } while (!j->bad && js_take(j, ','));
            if (!js_take(j, close))
                j->bad = 1;
        }
        j->depth--;
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        js_number(j);
    } else { // true, false, null
        const char *start = j->p;
        while (j->p < j->end && *j->p >= 'a' && *j->p <= 'z')
            j->p++;
        if (j->p == start)
            j->bad = 1;
    }
}

// An object's members one at a time: 1 with the next key read (and its colon), 0 at the end. `first` starts at 1.
static int js_member(sr_json *j, int *first, char *key, unsigned int size)
{
    if (j->bad)
        return 0;
    if (*first) {
        *first = 0;
        if (!js_take(j, '{')) {
            j->bad = 1;
            return 0;
        }
        if (js_take(j, '}'))
            return 0;
    } else if (!js_take(j, ',')) {
        if (!js_take(j, '}'))
            j->bad = 1;
        return 0;
    }
    js_string(j, key, size);
    if (!js_take(j, ':'))
        j->bad = 1;
    return !j->bad;
}

// An array's elements the same way: 1 before each element, 0 at the end.
static int js_element(sr_json *j, int *first)
{
    if (j->bad)
        return 0;
    if (*first) {
        *first = 0;
        if (!js_take(j, '[')) {
            j->bad = 1;
            return 0;
        }
        return !js_take(j, ']');
    }
    if (js_take(j, ','))
        return 1;
    if (!js_take(j, ']'))
        j->bad = 1;
    return 0;
}

static void js_ints(sr_json *j, int *out, int count)
{
    int first = 1, n = 0;
    while (js_element(j, &first)) {
        const int v = js_int(j);
        if (n < count)
            out[n] = v;
        n++;
    }
}

static unsigned long long js_hex64(sr_json *j)
{
    char text[24];
    js_string(j, text, sizeof(text));
    unsigned long long v = 0;
    for (int i = 0; text[i]; i++) {
        const int h = js_hex((unsigned char)text[i]);
        if (h < 0)
            break;
        v = v << 4 | (unsigned int)h;
    }
    return v;
}

static void js_local(sr_json *j, sr_local *m)
{
    char key[32];
    int first = 1;
    while (js_member(j, &first, key, sizeof(key))) {
        if (sr_same(key, "xuid")) {
            m->xuid = js_hex64(j);
        } else if (sr_same(key, "name")) {
            js_string(j, m->name, sizeof(m->name));
        } else if (sr_same(key, "tag")) {
            js_string(j, m->tag, sizeof(m->tag));
        } else if (sr_same(key, "server")) {
            js_string(j, m->server, sizeof(m->server));
        } else if (sr_same(key, "emblem")) {
            char inner_key[32];
            int inner = 1;
            while (js_member(j, &inner, inner_key, sizeof(inner_key))) {
                if (sr_same(inner_key, "foreground"))
                    m->emblem_foreground = js_int(j);
                else if (sr_same(inner_key, "background"))
                    m->emblem_background = js_int(j);
                else if (sr_same(inner_key, "flags"))
                    m->emblem_flags = js_int(j);
                else if (sr_same(inner_key, "colors"))
                    js_ints(j, m->emblem_colors, 3);
                else
                    js_skip(j);
            }
        } else if (sr_same(key, "armor")) {
            js_ints(j, m->armor_colors, 2);
        } else if (sr_same(key, "team")) {
            m->team = js_int(j);
        } else if (sr_same(key, "place")) {
            m->place = js_int(j);
        } else if (sr_same(key, "score")) {
            m->score = js_int(j);
        } else if (sr_same(key, "stats")) {
            int stats[PORT_SERVICE_RECORD_STATISTICS];
            __builtin_memset(stats, 0, sizeof(stats));
            js_ints(j, stats, PORT_SERVICE_RECORD_STATISTICS);
            m->won = stats[SR_STAT_WON];
            m->tied = stats[SR_STAT_TIED];
            m->kills = stats[SR_STAT_KILLS];
            m->deaths = stats[SR_STAT_DEATHS];
            m->assists = stats[SR_STAT_ASSISTS];
        } else if (sr_same(key, "medals")) {
            js_ints(j, m->medals, PORT_SERVICE_RECORD_MEDALS);
        } else if (sr_same(key, "weapons")) {
            // [name, kills, deaths, betrayals, suicides, headshots] each
            int outer = 1;
            while (js_element(j, &outer)) {
                char name[SR_NAME];
                int v[5] = { 0, 0, 0, 0, 0 }, inner = 1, n = 0;
                name[0] = 0;
                while (js_element(j, &inner)) {
                    if (n == 0) {
                        js_string(j, name, sizeof(name));
                    } else {
                        const int value = js_int(j);
                        if (n <= 5)
                            v[n - 1] = value;
                    }
                    n++;
                }
                if (m->weapon_count >= PORT_SERVICE_RECORD_WEAPONS || (!v[0] && !v[1] && !v[4]))
                    continue;
                const int k = m->weapon_count++;
                sr_copy(m->weapon_names[k], SR_NAME, name);
                m->weapons[k][0] = v[0];
                m->weapons[k][1] = v[1];
                m->weapons[k][2] = v[4];
            }
        } else {
            js_skip(j);
        }
    }
}

// A game's file as sr_game_json wrote it; 0 when it is not one.
static int sr_entry_from_json(const char *text, unsigned int size, sr_entry *e)
{
    __builtin_memset(e, 0, sizeof(*e));
    for (int t = 0; t < 16; t++)
        e->team_standings[t] = -1;
    sr_json j = { text, text + size, 0, 0 };
    char key[32];
    int first = 1, kind_known = 0;
    while (js_member(&j, &first, key, sizeof(key))) {
        if (sr_same(key, "time")) {
            const long long v = js_number(&j);
            e->time = v > 0 ? (unsigned long long)v : 0;
        } else if (sr_same(key, "map")) {
            js_string(&j, e->map, sizeof(e->map));
        } else if (sr_same(key, "map_variant")) {
            js_string(&j, e->map_variant, sizeof(e->map_variant));
        } else if (sr_same(key, "gametype")) {
            js_string(&j, e->gametype, sizeof(e->gametype));
        } else if (sr_same(key, "playlist")) {
            js_string(&j, e->playlist, sizeof(e->playlist));
        } else if (sr_same(key, "image")) {
            js_string(&j, e->image, sizeof(e->image));
        } else if (sr_same(key, "matchmaking")) {
            e->matchmaking = js_int(&j) != 0;
            kind_known = 1;
        } else if (sr_same(key, "ranked")) {
            e->ranked = js_int(&j) != 0;
        } else if (sr_same(key, "engine")) {
            e->engine = js_int(&j);
        } else if (sr_same(key, "teams")) {
            e->teams = js_int(&j) != 0;
        } else if (sr_same(key, "team_standings")) {
            js_ints(&j, e->team_standings, 16);
        } else if (sr_same(key, "players")) {
            int outer = 1;
            while (js_element(&j, &outer)) {
                char inner_key[32];
                int inner = 1, place = -1;
                while (js_member(&j, &inner, inner_key, sizeof(inner_key))) {
                    if (sr_same(inner_key, "place"))
                        place = js_int(&j);
                    else
                        js_skip(&j);
                }
                e->roster_count++;
                if (place == 0)
                    e->roster_first++;
            }
        } else if (sr_same(key, "me")) {
            int outer = 1;
            while (js_element(&j, &outer)) {
                if (e->local_count < PORT_SERVICE_RECORD_LOCAL)
                    js_local(&j, &e->local[e->local_count++]);
                else
                    js_skip(&j);
            }
        } else {
            js_skip(&j);
        }
    }
    if (j.bad)
        return 0;
    // A file from before kinds were written: only a lobby playlist could name its playlist, so a Custom Game.
    if (!kind_known)
        e->matchmaking = 0;
    if (!e->matchmaking) {
        e->ranked = 0;
        e->playlist[0] = 0;
    }
    return e->local_count > 0;
}

// ---- a game's result, as Halo 3 counted it ----

static int sr_first_teams(const sr_entry *e)
{
    int n = 0;
    for (int t = 0; t < 16; t++)
        n += e->team_standings[t] == 0;
    return n;
}

// The game's own count, else its standings: the only first-placed team (or player).
static int sr_won(const sr_entry *e, const sr_local *m)
{
    if (m->won > 0)
        return 1;
    if (m->tied > 0)
        return 0;
    if (e->teams)
        return m->team >= 0 && m->team < 16 && e->team_standings[m->team] == 0 && sr_first_teams(e) == 1;
    return m->place == 0 && e->roster_first == 1;
}

static int sr_tied(const sr_entry *e, const sr_local *m)
{
    if (m->tied > 0)
        return 1;
    if (e->teams)
        return m->team >= 0 && m->team < 16 && e->team_standings[m->team] == 0 && sr_first_teams(e) > 1;
    return 0;
}

// Halo 3's EXP: 1 for a win; in a free-for-all, for finishing in the top half.
static int sr_exp(const sr_entry *e, const sr_local *m)
{
    if (e->teams)
        return sr_won(e, m);
    return m->place >= 0 && 2 * m->place < e->roster_count;
}

// ---- the totals (data/state.bin) ----

#define SR_STATE_MAGIC 0x52534833u // "3HSR"
#define SR_STATE_VERSION 2u        // made again from the games when this changes (2: each player's server)
#define SR_PLAYERS 16              // signed-in players of this PC, ever
#define SR_MAPS 128
#define SR_WEAPONS 128
#define SR_SKILLS 64
#define SR_BUCKETS 1024
#define SR_ROWS_PER_CHUNK 500u
#define SR_GAMES_PER_CHUNK 50u

typedef struct sr_player {
    unsigned long long xuid;
    unsigned long long last; // when their latest game was recorded: the name and emblem are that game's
    int games;
    int highest;             // the highest skill reached
    char name[SR_NAME];
    char tag[16];
    char server[SR_NAME];    // the Live server their xuid is from (sr_server_name), "" when no game of theirs says
    int emblem_foreground, emblem_background, emblem_flags;
    int emblem_colors[3];
    int armor_colors[2];
} sr_player;

// A ranked playlist's skill: from 1, up 1 for a win and down 1 for a loss, as far as 1 and 50.
typedef struct sr_skill {
    int player;
    int level;
    char playlist[SR_NAME];
} sr_skill;

// Everything counted for one player, kind of game, map and game type.
typedef struct sr_bucket {
    int player, kind, map, engine;
    int games, exp, kills, deaths, assists;
    int medals[PORT_SERVICE_RECORD_MEDALS];
    int weapons[SR_WEAPONS][3]; // kills, deaths, headshots, by sr_state::weapons
} sr_bucket;

// Only ints, 64-bit ints and chars: the same layout in the Linux and Windows builds, which share the data directory.
typedef struct sr_state {
    unsigned int magic, version;
    unsigned int header_size, bucket_size; // as built: a file of another layout is not used
    unsigned int games;                    // lines in the game list
    unsigned int game_chunk;               // the carnage reports' last file, games-<n>.js
    unsigned int game_chunk_count;         // and how many games it holds
    int player_count, map_count, weapon_count, skill_count, bucket_count;
    sr_player players[SR_PLAYERS];
    char maps[SR_MAPS][SR_NAME];
    char map_images[SR_MAPS][160];
    char weapons[SR_WEAPONS][SR_NAME];
    sr_skill skills[SR_SKILLS];
    sr_bucket buckets[SR_BUCKETS]; // the file holds bucket_count of them
} sr_state;

static sr_state g_state;
static int g_state_ready; // g_state holds the record's totals

static unsigned int sr_state_bytes(int buckets)
{
    return (unsigned int)__builtin_offsetof(sr_state, buckets) + (unsigned int)buckets * (unsigned int)sizeof(sr_bucket);
}

static int sr_data_path(const char *name, char path[SR_PATH])
{
    char full[96];
    sr_text t = { full, 0, sizeof(full), 0 };
    sr_str(&t, "service-record/data/");
    sr_str(&t, name);
    return !t.overflow && port_storage_data_file(full, path);
}

static void sr_state_reset(void)
{
    __builtin_memset(&g_state, 0, sizeof(g_state));
    g_state.magic = SR_STATE_MAGIC;
    g_state.version = SR_STATE_VERSION;
    g_state.header_size = sr_state_bytes(0);
    g_state.bucket_size = (unsigned int)sizeof(sr_bucket);
}

static int sr_state_load(void)
{
    char path[SR_PATH];
    unsigned int size = 0;
    if (!sr_data_path("state.bin", path) || port_host_read_file(path, &g_state, sizeof(g_state), &size) != 0)
        return 0;
    if (size < sr_state_bytes(0) || g_state.magic != SR_STATE_MAGIC || g_state.version != SR_STATE_VERSION ||
        g_state.header_size != sr_state_bytes(0) || g_state.bucket_size != sizeof(sr_bucket) ||
        g_state.player_count < 0 || g_state.player_count > SR_PLAYERS || g_state.map_count < 0 ||
        g_state.map_count > SR_MAPS || g_state.weapon_count < 0 || g_state.weapon_count > SR_WEAPONS ||
        g_state.skill_count < 0 || g_state.skill_count > SR_SKILLS || g_state.bucket_count < 0 ||
        g_state.bucket_count > SR_BUCKETS || size != sr_state_bytes(g_state.bucket_count))
        return 0;
    for (int i = 0; i < g_state.bucket_count; i++) {
        const sr_bucket *b = &g_state.buckets[i];
        if (b->player < 0 || b->player >= g_state.player_count || b->map < 0 || b->map >= g_state.map_count)
            return 0;
    }
    // Every name ends inside its field.
    for (int i = 0; i < SR_PLAYERS; i++) {
        g_state.players[i].name[SR_NAME - 1] = 0;
        g_state.players[i].tag[15] = 0;
        g_state.players[i].server[SR_NAME - 1] = 0;
    }
    for (int i = 0; i < SR_MAPS; i++) {
        g_state.maps[i][SR_NAME - 1] = 0;
        g_state.map_images[i][159] = 0;
    }
    for (int i = 0; i < SR_WEAPONS; i++)
        g_state.weapons[i][SR_NAME - 1] = 0;
    for (int i = 0; i < SR_SKILLS; i++)
        g_state.skills[i].playlist[SR_NAME - 1] = 0;
    return 1;
}

static int sr_state_save(void)
{
    char path[SR_PATH];
    return sr_data_path("state.bin", path) &&
        port_host_write_file_unflushed(path, &g_state, sr_state_bytes(g_state.bucket_count)) == 0;
}

// The player's index, counting the game for them; -1 when SR_PLAYERS others came first.
static int sr_player_add(const sr_local *m, unsigned long long time)
{
    int i = 0;
    while (i < g_state.player_count && g_state.players[i].xuid != m->xuid)
        i++;
    if (i == g_state.player_count) {
        if (i >= SR_PLAYERS)
            return -1;
        g_state.player_count++;
        __builtin_memset(&g_state.players[i], 0, sizeof(g_state.players[i]));
        g_state.players[i].xuid = m->xuid;
    }
    sr_player *p = &g_state.players[i];
    p->games++;
    // An xuid is one server's, so any game of theirs names it. The latest game's name wins, but "Offline" (a sign-in
    // that failed with the xuid kept) never replaces a server's name, and a game from before servers were names none.
    const int latest = time >= p->last;
    if (m->server[0] && (!p->server[0] || sr_same(p->server, "Offline") || (latest && !sr_same(m->server, "Offline"))))
        sr_copy(p->server, sizeof(p->server), m->server);
    if (latest) {
        p->last = time;
        sr_copy(p->name, sizeof(p->name), m->name);
        sr_copy(p->tag, sizeof(p->tag), m->tag);
        p->emblem_foreground = m->emblem_foreground;
        p->emblem_background = m->emblem_background;
        p->emblem_flags = m->emblem_flags;
        for (int c = 0; c < 3; c++)
            p->emblem_colors[c] = m->emblem_colors[c];
        p->armor_colors[0] = m->armor_colors[0];
        p->armor_colors[1] = m->armor_colors[1];
    }
    return i;
}

// The index of `name` in `names` (added when missing); -1 when the table is full.
static int sr_name_add(char (*names)[SR_NAME], int *count, int capacity, const char *name)
{
    for (int i = 0; i < *count; i++)
        if (sr_same(names[i], name))
            return i;
    if (*count >= capacity)
        return -1;
    sr_copy(names[*count], SR_NAME, name);
    return (*count)++;
}

static int sr_map_add(const char *name, const char *image)
{
    const int i = sr_name_add(g_state.maps, &g_state.map_count, SR_MAPS, name);
    if (i >= 0 && image[0] && !g_state.map_images[i][0])
        sr_copy(g_state.map_images[i], sizeof(g_state.map_images[i]), image);
    return i;
}

static sr_bucket *sr_bucket_for(int player, int kind, int map, int engine)
{
    for (int i = 0; i < g_state.bucket_count; i++) {
        sr_bucket *b = &g_state.buckets[i];
        if (b->player == player && b->kind == kind && b->map == map && b->engine == engine)
            return b;
    }
    if (g_state.bucket_count >= SR_BUCKETS)
        return 0;
    sr_bucket *b = &g_state.buckets[g_state.bucket_count++];
    __builtin_memset(b, 0, sizeof(*b));
    b->player = player;
    b->kind = kind;
    b->map = map;
    b->engine = engine;
    return b;
}

static void sr_skill_add(int player, const char *playlist, int up, int down)
{
    const char *name = playlist[0] ? playlist : "Ranked";
    sr_skill *s = 0;
    for (int i = 0; i < g_state.skill_count && !s; i++)
        if (g_state.skills[i].player == player && sr_same(g_state.skills[i].playlist, name))
            s = &g_state.skills[i];
    if (!s) {
        if (g_state.skill_count >= SR_SKILLS)
            return;
        s = &g_state.skills[g_state.skill_count++];
        s->player = player;
        s->level = 1;
        sr_copy(s->playlist, sizeof(s->playlist), name);
    }
    if (up && s->level < 50)
        s->level++;
    else if (!up && down && s->level > 1)
        s->level--;
    if (s->level > g_state.players[player].highest)
        g_state.players[player].highest = s->level;
}

// ---- the game list and the carnage reports (data/rows-<n>.js, data/games-<n>.js) ----

// The last file of a list, held in memory to grow: "SR.<kind>(<n>,[" and a line for each game, then k_chunk_end.
typedef struct sr_chunk {
    const char *kind;   // "rows" or "games"
    char *data;         // the text without its end
    unsigned int length, capacity;
    int number;         // the file it is, -1 none
    unsigned int count; // games in it
    int dirty;          // changed since it was written
} sr_chunk;

static char g_rows_text[1u << 20];  // 500 lines of about 100 bytes
static char g_games_text[4u << 20]; // 50 games of about 3 KB, and room for the largest
static sr_chunk g_rows = { "rows", g_rows_text, 0, sizeof(g_rows_text), -1, 0, 0 };
static sr_chunk g_games = { "games", g_games_text, 0, sizeof(g_games_text), -1, 0, 0 };
static const char k_chunk_end[] = "\n]);\n";
#define SR_CHUNK_END ((unsigned int)sizeof(k_chunk_end) - 1u)

static void sr_chunk_start(const sr_chunk *c, int number, sr_text *t)
{
    sr_str(t, "SR.");
    sr_str(t, c->kind);
    sr_put(t, "(", 1);
    sr_int(t, number);
    sr_str(t, ",[\n");
}

static int sr_chunk_path(const sr_chunk *c, int number, char path[SR_PATH])
{
    char name[48];
    sr_text t = { name, 0, sizeof(name), 0 };
    sr_str(&t, c->kind);
    sr_put(&t, "-", 1);
    sr_int(&t, number);
    sr_str(&t, ".js");
    return !t.overflow && sr_data_path(name, path);
}

static void sr_chunk_begin(sr_chunk *c, int number)
{
    sr_text t = { c->data, 0, c->capacity, 0 };
    sr_chunk_start(c, number, &t);
    c->length = t.length;
    c->number = number;
    c->count = 0;
    c->dirty = 1;
}

// File `number`, holding `count` games, back into memory; 0 when it is missing or not the one the totals counted.
static int sr_chunk_load(sr_chunk *c, int number, unsigned int count)
{
    char path[SR_PATH], start[48];
    unsigned int size = 0;
    c->number = -1;
    if (!sr_chunk_path(c, number, path) || port_host_read_file(path, c->data, c->capacity - 1, &size) != 0)
        return 0;
    sr_text t = { start, 0, sizeof(start), 0 };
    sr_chunk_start(c, number, &t);
    if (size < t.length + SR_CHUNK_END || __builtin_memcmp(c->data, start, t.length) != 0 ||
        __builtin_memcmp(c->data + size - SR_CHUNK_END, k_chunk_end, SR_CHUNK_END) != 0)
        return 0;
    // A line a game.
    unsigned int lines = 0;
    for (unsigned int i = t.length; i < size - SR_CHUNK_END; i++)
        lines += c->data[i] == '\n';
    if (size - SR_CHUNK_END > t.length)
        lines++;
    if (lines != count)
        return 0;
    c->length = size - SR_CHUNK_END;
    c->number = number;
    c->count = count;
    c->dirty = 0;
    return 1;
}

static int sr_chunk_fits(const sr_chunk *c, unsigned int length)
{
    return c->length + 2u + length + SR_CHUNK_END + 1u <= c->capacity;
}

// A game's line (a line break in it becomes a space: one line a game). 0 when it does not fit.
static int sr_chunk_append(sr_chunk *c, const char *text, unsigned int length)
{
    if (!sr_chunk_fits(c, length))
        return 0;
    if (c->count) {
        c->data[c->length++] = ',';
        c->data[c->length++] = '\n';
    }
    for (unsigned int i = 0; i < length; i++)
        c->data[c->length++] = text[i] == '\n' || text[i] == '\r' ? ' ' : text[i];
    c->count++;
    c->dirty = 1;
    return 1;
}

static int sr_chunk_write(sr_chunk *c)
{
    if (c->number < 0 || !c->dirty)
        return 1;
    char path[SR_PATH];
    if (!sr_chunk_path(c, c->number, path))
        return 0;
    __builtin_memcpy(c->data + c->length, k_chunk_end, SR_CHUNK_END);
    if (port_host_write_file_unflushed(path, c->data, c->length + SR_CHUNK_END) != 0)
        return 0;
    c->dirty = 0;
    return 1;
}

// ---- adding a game ----

static char g_row_buffer[16384];

// The game (`json`, its file's text) into the totals, the game list and the carnage reports, in memory: sr_flush writes
// them. 0 when the last files on disk are not the ones the totals counted (the record is then made again).
static int sr_add(const sr_entry *e, const char *json, unsigned int json_length)
{
    // Its carnage report.
    if (g_games.number != (int)g_state.game_chunk) {
        if (g_state.game_chunk_count == 0)
            sr_chunk_begin(&g_games, (int)g_state.game_chunk);
        else if (!sr_chunk_load(&g_games, (int)g_state.game_chunk, g_state.game_chunk_count))
            return 0;
    }
    if (g_state.game_chunk_count > 0 &&
        (g_state.game_chunk_count >= SR_GAMES_PER_CHUNK || !sr_chunk_fits(&g_games, json_length))) {
        if (!sr_chunk_write(&g_games))
            return 0;
        g_state.game_chunk++;
        g_state.game_chunk_count = 0;
        sr_chunk_begin(&g_games, (int)g_state.game_chunk);
    }
    int game_chunk = -1, game_index = -1;
    if (sr_chunk_append(&g_games, json, json_length)) {
        game_chunk = (int)g_state.game_chunk;
        game_index = (int)g_state.game_chunk_count++;
    }

    // Its line in the game list.
    const int row_chunk = (int)(g_state.games / SR_ROWS_PER_CHUNK);
    const unsigned int row_index = g_state.games % SR_ROWS_PER_CHUNK;
    if (g_rows.number != row_chunk) {
        if (!sr_chunk_write(&g_rows))
            return 0;
        if (row_index == 0)
            sr_chunk_begin(&g_rows, row_chunk);
        else if (!sr_chunk_load(&g_rows, row_chunk, row_index))
            return 0;
    }

    // [time, kind, playlist, game type, map variant (else map), map, game type's engine, teams, carnage report's file
    // and place in it, [[player, place, score, kills, deaths, assists, medals, result (0 lost, 1 won, 2 tied)], ...]]
    const int kind = e->matchmaking ? (e->ranked ? 2 : 1) : 0;
    const int map = sr_map_add(e->map[0] ? e->map : "Unknown map", e->image);
    sr_text row = { g_row_buffer, 0, sizeof(g_row_buffer), 0 };
    sr_put(&row, "[", 1);
    sr_u64(&row, e->time);
    sr_put(&row, ",", 1);
    sr_int(&row, kind);
    sr_put(&row, ",", 1);
    sr_json_string(&row, e->playlist);
    sr_put(&row, ",", 1);
    sr_json_string(&row, e->gametype);
    sr_put(&row, ",", 1);
    sr_json_string(&row, e->map_variant[0] ? e->map_variant : e->map);
    sr_put(&row, ",", 1);
    sr_int(&row, map);
    sr_put(&row, ",", 1);
    sr_int(&row, e->engine);
    sr_put(&row, ",", 1);
    sr_int(&row, e->teams);
    sr_put(&row, ",", 1);
    sr_int(&row, game_chunk);
    sr_put(&row, ",", 1);
    sr_int(&row, game_index);
    sr_str(&row, ",[");
    int listed = 0;
    for (int i = 0; i < e->local_count; i++) {
        const sr_local *m = &e->local[i];
        const int player = sr_player_add(m, e->time);
        if (player < 0)
            continue;
        const int won = sr_won(e, m), tied = !won && sr_tied(e, m), exp = sr_exp(e, m);
        int medals = 0;
        for (int k = 0; k < PORT_SERVICE_RECORD_MEDALS; k++)
            medals += m->medals[k];
        const int line[8] = { player, m->place, m->score, m->kills, m->deaths, m->assists, medals, won ? 1 : tied ? 2 : 0 };
        if (listed++)
            sr_put(&row, ",", 1);
        sr_int_array(&row, line, 8);

        sr_bucket *b = map >= 0 ? sr_bucket_for(player, kind, map, e->engine) : 0;
        if (b) {
            b->games++;
            b->exp += exp;
            b->kills += m->kills;
            b->deaths += m->deaths;
            b->assists += m->assists;
            for (int k = 0; k < PORT_SERVICE_RECORD_MEDALS; k++)
                b->medals[k] += m->medals[k];
            for (int k = 0; k < m->weapon_count; k++) {
                const int w = sr_name_add(g_state.weapons, &g_state.weapon_count, SR_WEAPONS, m->weapon_names[k]);
                if (w < 0)
                    continue;
                b->weapons[w][0] += m->weapons[k][0];
                b->weapons[w][1] += m->weapons[k][1];
                b->weapons[w][2] += m->weapons[k][2];
            }
        }
        if (kind == 2)
            sr_skill_add(player, e->playlist, exp, !tied);
    }
    sr_str(&row, "]]");
    if (row.overflow || !sr_chunk_append(&g_rows, g_row_buffer, row.length)) {
        port_write_error("service-record: a game could not be listed\n");
        return 1; // counted, but not in the list
    }
    g_state.games++;
    return 1;
}

// ---- the totals for the page (data/summary.js) ----

static char g_summary_text[4u << 20];

static int sr_summary_write(void)
{
    sr_text t = { g_summary_text, 0, sizeof(g_summary_text), 0 };
    sr_str(&t, "SR.summary({\"version\":1,\"games\":");
    sr_u64(&t, g_state.games);
    sr_str(&t, ",\"rows_per_chunk\":");
    sr_u64(&t, SR_ROWS_PER_CHUNK);
    sr_str(&t, ",\n\"players\":[");
    for (int i = 0; i < g_state.player_count; i++) {
        const sr_player *p = &g_state.players[i];
        if (i)
            sr_put(&t, ",", 1);
        sr_str(&t, "{\"xuid\":\"");
        sr_hex16(&t, p->xuid);
        sr_str(&t, "\",\"name\":");
        sr_json_string(&t, p->name);
        sr_str(&t, ",\"tag\":");
        sr_json_string(&t, p->tag);
        sr_str(&t, ",\"server\":");
        sr_json_string(&t, p->server);
        sr_str(&t, ",\"emblem\":{\"foreground\":");
        sr_int(&t, p->emblem_foreground);
        sr_str(&t, ",\"background\":");
        sr_int(&t, p->emblem_background);
        sr_str(&t, ",\"flags\":");
        sr_int(&t, p->emblem_flags);
        sr_str(&t, ",\"colors\":");
        sr_int_array(&t, p->emblem_colors, 3);
        sr_str(&t, "},\"armor\":");
        sr_int_array(&t, p->armor_colors, 2);
        sr_str(&t, ",\"games\":");
        sr_int(&t, p->games);
        sr_str(&t, ",\"last\":");
        sr_u64(&t, p->last);
        sr_str(&t, ",\"highest\":");
        sr_int(&t, p->highest);
        sr_put(&t, "}", 1);
    }
    sr_str(&t, "],\n\"maps\":[");
    for (int i = 0; i < g_state.map_count; i++) {
        if (i)
            sr_put(&t, ",", 1);
        sr_put(&t, "[", 1);
        sr_json_string(&t, g_state.maps[i]);
        sr_put(&t, ",", 1);
        sr_json_string(&t, g_state.map_images[i]);
        sr_put(&t, "]", 1);
    }
    sr_str(&t, "],\n\"weapons\":[");
    for (int i = 0; i < g_state.weapon_count; i++) {
        if (i)
            sr_put(&t, ",", 1);
        sr_json_string(&t, g_state.weapons[i]);
    }
    // [player, kind, map, engine, games, exp, kills, deaths, assists, [medals], [[weapon, kills, deaths, headshots], ...]]
    sr_str(&t, "],\n\"buckets\":[");
    for (int i = 0; i < g_state.bucket_count; i++) {
        const sr_bucket *b = &g_state.buckets[i];
        sr_str(&t, i ? ",\n" : "\n");
        const int head[9] = { b->player, b->kind, b->map, b->engine, b->games, b->exp, b->kills, b->deaths, b->assists };
        sr_put(&t, "[", 1);
        for (int k = 0; k < 9; k++) {
            sr_int(&t, head[k]);
            sr_put(&t, ",", 1);
        }
        sr_int_array(&t, b->medals, PORT_SERVICE_RECORD_MEDALS);
        sr_str(&t, ",[");
        int first = 1;
        for (int w = 0; w < g_state.weapon_count; w++) {
            const int *v = b->weapons[w];
            if (!v[0] && !v[1] && !v[2])
                continue;
            if (!first)
                sr_put(&t, ",", 1);
            first = 0;
            const int entry[4] = { w, v[0], v[1], v[2] };
            sr_int_array(&t, entry, 4);
        }
        sr_str(&t, "]]");
    }
    sr_str(&t, "\n]});\n");
    char path[SR_PATH];
    if (t.overflow || !sr_data_path("summary.js", path) ||
        port_host_write_file_unflushed(path, g_summary_text, t.length) != 0) {
        port_write_error("service-record: data/summary.js could not be written\n");
        return 0;
    }
    return 1;
}

// The lists' last files, the totals and the summary, in that order.
static int sr_flush(void)
{
    const int games = sr_chunk_write(&g_games);
    const int rows = sr_chunk_write(&g_rows);
    if (!games || !rows) {
        port_write_error("service-record: the game list could not be written\n");
        return 0;
    }
    if (!sr_state_save()) {
        port_write_error("service-record: data/state.bin could not be written\n");
        return 0;
    }
    return sr_summary_write();
}

// ---- making the record again from every game ----

typedef struct sr_listed {
    unsigned long long time, id;
} sr_listed;

#define SR_LIST_CAPACITY (1u << 20) // games
static sr_listed g_list[SR_LIST_CAPACITY];
static unsigned int g_list_count;
static int g_list_full;

// "<time>-<id>.json", the time in at least 12 digits and the id in 16 hex digits: a game's file.
static int sr_list_visit(void *context, const char *name, int is_directory)
{
    (void)context;
    if (is_directory)
        return 1;
    unsigned long long time = 0, id = 0;
    unsigned int i = 0;
    while (name[i] >= '0' && name[i] <= '9' && i < 20) {
        time = time * 10u + (unsigned long long)(name[i] - '0');
        i++;
    }
    if (i < 12 || name[i] != '-')
        return 1;
    i++;
    for (unsigned int k = 0; k < 16; k++, i++) {
        const int h = js_hex((unsigned char)name[i]);
        if (h < 0)
            return 1;
        id = id << 4 | (unsigned int)h;
    }
    if (!sr_same(name + i, ".json"))
        return 1;
    if (g_list_count >= SR_LIST_CAPACITY) {
        g_list_full = 1;
        return 0;
    }
    g_list[g_list_count].time = time;
    g_list[g_list_count].id = id;
    g_list_count++;
    return 1;
}

static int sr_listed_before(const sr_listed *a, const sr_listed *b)
{
    return a->time < b->time || (a->time == b->time && a->id < b->id);
}

static void sr_sift(sr_listed *list, unsigned int root, unsigned int end)
{
    for (;;) {
        unsigned int child = 2u * root + 1u;
        if (child >= end)
            return;
        if (child + 1u < end && sr_listed_before(&list[child], &list[child + 1u]))
            child++;
        if (!sr_listed_before(&list[root], &list[child]))
            return;
        const sr_listed swap = list[root];
        list[root] = list[child];
        list[child] = swap;
        root = child;
    }
}

// Oldest first (a heap sort: no memory beyond the list).
static void sr_sort(sr_listed *list, unsigned int count)
{
    if (count < 2)
        return;
    for (unsigned int start = count / 2u; start-- > 0;)
        sr_sift(list, start, count);
    for (unsigned int end = count - 1u; end > 0; end--) {
        const sr_listed swap = list[0];
        list[0] = list[end];
        list[end] = swap;
        sr_sift(list, 0, end);
    }
}

// The directory holding the data file `name` (made when missing).
static int sr_directory(const char *name, char out[SR_PATH])
{
    if (!port_storage_data_file(name, out))
        return 0;
    unsigned int n = sr_length(out);
    while (n > 0 && out[n - 1] != PORT_HOST_SEPARATOR)
        n--;
    if (n == 0)
        return 0;
    out[n - 1] = 0;
    return 1;
}

static char g_game_buffer[SR_GAME_CAPACITY]; // one game's JSON

// Everything in data/ made again from games/, oldest game first. Slow only with many games, and only after an update
// that changed data/'s layout, or when data/ was lost.
static int sr_rebuild(void)
{
    char games[SR_PATH], data[SR_PATH];
    g_state_ready = 0;
    sr_state_reset();
    g_rows.number = g_games.number = -1;
    g_rows.dirty = g_games.dirty = 0;
    if (!sr_directory("service-record/data/state.bin", data) || port_host_empty_directory(data) != 0 ||
        !sr_directory("service-record/games/x.json", games)) {
        port_write_error("service-record: data/ could not be made again\n");
        return 0;
    }
    g_list_count = 0;
    g_list_full = 0;
    port_host_list_directory(games, sr_list_visit, 0); // none yet: an empty record
    sr_sort(g_list, g_list_count);
    const unsigned int length = sr_length(games);
    unsigned int added = 0, unread = 0;
    for (unsigned int i = 0; i < g_list_count; i++) {
        char path[SR_PATH];
        sr_text p = { path, 0, sizeof(path), 0 };
        sr_put(&p, games, length);
        sr_put(&p, (const char[]){ PORT_HOST_SEPARATOR }, 1);
        char stamp[24];
        sr_text time_text = { stamp, 0, sizeof(stamp), 0 };
        sr_u64(&time_text, g_list[i].time);
        for (unsigned int k = time_text.length; k < 12; k++)
            sr_put(&p, "0", 1);
        sr_str(&p, stamp);
        sr_put(&p, "-", 1);
        sr_hex16(&p, g_list[i].id);
        sr_str(&p, ".json");
        unsigned int size = 0;
        if (p.overflow || port_host_read_file(path, g_game_buffer, SR_GAME_CAPACITY - 1, &size) != 0) {
            unread++;
            continue;
        }
        const char *text = g_game_buffer;
        while (size > 0 && (text[size - 1] == ' ' || text[size - 1] == '\n' || text[size - 1] == '\r' || text[size - 1] == '\t'))
            size--;
        while (size > 0 && (*text == ' ' || *text == '\n' || *text == '\r' || *text == '\t')) {
            text++;
            size--;
        }
        if (size < 2 || text[0] != '{' || text[size - 1] != '}' || !sr_entry_from_json(text, size, &g_entry) ||
            !sr_add(&g_entry, text, size)) {
            unread++;
            continue;
        }
        added++;
    }
    const int ok = sr_flush();
    char line[160];
    sr_text log = { line, 0, sizeof(line), 0 };
    sr_str(&log, "service-record: made data/ again from ");
    sr_u64(&log, added);
    sr_str(&log, added == 1 ? " game" : " games");
    if (unread) {
        sr_str(&log, " (");
        sr_u64(&log, unread);
        sr_str(&log, " unreadable left out)");
    }
    if (g_list_full)
        sr_str(&log, " (games/ holds more than can be counted: the newest left out)");
    sr_str(&log, "\n");
    if (!log.overflow)
        port_write_error(line);
    g_state_ready = ok;
    return ok;
}

// ---- index.html ----

static const char k_page[] = {
#embed "../../data/service_record/index.html"
};

// Written when it is not already the page built in (after an update of the game): it holds no games.
static void sr_write_page(void)
{
    char path[SR_PATH];
    unsigned int size = 0;
    if (!port_storage_data_file("service-record/index.html", path))
        return;
    if (port_host_read_file(path, g_game_buffer, SR_GAME_CAPACITY, &size) == 0 && size == sizeof(k_page) &&
        __builtin_memcmp(g_game_buffer, k_page, size) == 0)
        return;
    if (port_host_write_file_atomic(path, k_page, sizeof(k_page)) != 0)
        port_write_error("service-record: index.html could not be written\n");
}

// ---- the host functions (service_record.h) ----

PORT_MS_ABI void port_service_record_refresh(void)
{
    if (!g_state_ready) {
        if (sr_state_load())
            g_state_ready = 1;
        else
            sr_rebuild();
    }
    sr_write_page();
}

PORT_MS_ABI void port_service_record_save(const port_service_record_game *game)
{
    if (!game || game->local_count <= 0)
        return;
    char image[160];
    sr_map_image(game->map_image, image, sizeof(image));
    for (int i = 0; i < PORT_SERVICE_RECORD_LOCAL; i++) {
        g_servers[i][0] = 0;
        if (i < game->local_count)
            sr_server_name(game->local[i].xuid, g_servers[i], SR_NAME);
    }
    sr_text json = { g_game_buffer, 0, SR_GAME_CAPACITY, 0 };
    g_game_buffer[0] = 0;
    sr_game_json(&json, game, image);
    if (json.overflow) {
        port_write_error("service-record: the game was too large to record\n");
        return;
    }
    // games/<time>-<id>.json: the time first, so the files list in the order they were played.
    char name_buffer[96];
    sr_text name = { name_buffer, 0, sizeof(name_buffer), 0 };
    sr_str(&name, "service-record/games/");
    char stamp[24];
    sr_text time_text = { stamp, 0, sizeof(stamp), 0 };
    sr_u64(&time_text, game->time);
    for (unsigned int i = time_text.length; i < 12; i++)
        sr_put(&name, "0", 1);
    sr_str(&name, stamp);
    sr_put(&name, "-", 1);
    unsigned long long id = game->unique_id;
    if (!id) { // a game without an id: one from its numbers, so two games recorded the same second still differ
        id = 1469598103934665603ull;
        for (unsigned int i = 0; i < json.length; i++)
            id = (id ^ (unsigned char)g_game_buffer[i]) * 1099511628211ull;
    }
    sr_hex16(&name, id);
    sr_str(&name, ".json");
    char path[SR_PATH];
    if (name.overflow || !port_storage_data_file(name_buffer, path)) {
        port_write_error("service-record: no data directory to record the game in\n");
        return;
    }
    unsigned long error = port_host_write_file_atomic(path, g_game_buffer, json.length);
    if (error) {
        port_write_error("service-record: the game could not be recorded\n");
        return;
    }

    // The totals and lists: this game added to them, or (without them, or when they do not match) all made again from
    // games/, this game's file included.
    if (!g_state_ready && sr_state_load())
        g_state_ready = 1;
    if (!g_state_ready) {
        sr_rebuild();
    } else {
        sr_entry_from_game(game, image, &g_entry);
        if (sr_add(&g_entry, g_game_buffer, json.length))
            sr_flush();
        else
            sr_rebuild();
    }
    sr_write_page();

    char line[256];
    sr_text log = { line, 0, sizeof(line), 0 };
    sr_str(&log, "service-record: recorded ");
    sr_str(&log, game->gametype);
    sr_str(&log, " on ");
    sr_str(&log, game->map_variant[0] ? game->map_variant : game->map);
    sr_str(&log, " (service-record/index.html)\n");
    if (!log.overflow)
        port_write_error(line);
}
