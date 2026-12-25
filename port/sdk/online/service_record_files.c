// port/sdk/online/service_record_files.c: the offline Service Record's files (service_record.h). Each game a
// signed-in player of this PC finishes becomes one file, <data>/service-record/games/<time>-<id>.json, written once and
// never rewritten, so a crash can lose at most the game being written. The map's thumbnail, the game's own picture,
// is copied out of its BLF once into maps/. After each game, index.html beside games/ is made again from the page in
// port/data/service_record/index.html (built in) with every game in place of its marker: a page that opens from disk
// with nothing fetched and adds the games up in the browser into the record, laid out like Bungie.net's Career Stats.
//
// Host C with no C library (the Windows build has none): static buffers and the port's storage functions.
#include "service_record.h"
#include "../kernel/storage.h"
#include "../kernel/storage_host.h"

PORT_MS_ABI void port_write_error(const char *text);

#define SR_GAME_CAPACITY (128u * 1024u) // one game's JSON: about 3 KB with 16 players
#define SR_PATH 1024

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

// ---- index.html ----

// The page, with the games going in place of its marker.
static const char k_page[] = {
#embed "../../data/service_record/index.html"
};
static const char k_page_marker[] = "/*@GAMES@*/";

static char g_game_buffer[SR_GAME_CAPACITY]; // one game's JSON, written and then read back for the page

typedef struct sr_page {
    void *file;
    char directory[SR_PATH];
    unsigned int directory_length;
    unsigned long error;
    unsigned int games;
} sr_page;

// For each file of games/: its JSON into the page, then a comma.
static int sr_page_visit(void *context, const char *name, int is_directory)
{
    sr_page *page = (sr_page *)context;
    unsigned int length = sr_length(name);
    if (is_directory || length < 6 || __builtin_memcmp(name + length - 5, ".json", 5) != 0)
        return 1;
    if (page->directory_length + 1 + length >= SR_PATH)
        return 1;
    char path[SR_PATH];
    __builtin_memcpy(path, page->directory, page->directory_length);
    path[page->directory_length] = PORT_HOST_SEPARATOR;
    __builtin_memcpy(path + page->directory_length + 1, name, length + 1);
    unsigned int size = 0;
    if (port_host_read_file(path, g_game_buffer, SR_GAME_CAPACITY - 1, &size) != 0 || size < 2 ||
        g_game_buffer[0] != '{')
        return 1; // unreadable or not one of ours: left out
    unsigned long error = port_host_write(page->file, g_game_buffer, size);
    if (!error)
        error = port_host_write(page->file, ",\n", 2);
    if (error) {
        page->error = error;
        return 0;
    }
    page->games++;
    return 1;
}

// index.html again, from every file of games/ (`games_directory`). Written to index.html.tmp and renamed over it.
static void sr_write_page(const char *games_directory, unsigned int games_directory_length)
{
    const unsigned int marker_length = sizeof(k_page_marker) - 1;
    unsigned int marker = 0;
    while (marker + marker_length <= sizeof(k_page) && __builtin_memcmp(k_page + marker, k_page_marker, marker_length) != 0)
        marker++;
    if (marker + marker_length > sizeof(k_page))
        return; // a page without its marker: not built right
    static sr_page page;
    __builtin_memset(&page, 0, sizeof(page));
    if (!port_storage_data_file("service-record/index.html", page.directory))
        return;
    char final_path[SR_PATH], temporary[SR_PATH];
    unsigned int length = sr_length(page.directory);
    if (length + 5 >= SR_PATH)
        return;
    __builtin_memcpy(final_path, page.directory, length + 1);
    __builtin_memcpy(temporary, page.directory, length);
    __builtin_memcpy(temporary + length, ".tmp", 5);
    __builtin_memcpy(page.directory, games_directory, games_directory_length);
    page.directory[games_directory_length] = 0;
    page.directory_length = games_directory_length;
    unsigned long error = port_host_create(temporary, &page.file);
    if (error) {
        port_write_error("service-record: index.html could not be written\n");
        return;
    }
    error = port_host_write(page.file, k_page, marker);
    if (!error)
        error = port_host_list_directory(page.directory, sr_page_visit, &page);
    if (!error)
        error = page.error;
    if (!error)
        error = port_host_write(page.file, k_page + marker + marker_length, (unsigned long)sizeof(k_page) - marker - marker_length);
    unsigned long closed = port_host_close(page.file, 0);
    if (!error)
        error = closed;
    if (!error)
        error = port_host_rename_file(temporary, final_path);
    if (error) {
        port_host_remove_file(temporary);
        port_write_error("service-record: index.html could not be written\n");
    }
}

PORT_MS_ABI void port_service_record_save(const port_service_record_game *game)
{
    if (!game || game->local_count <= 0)
        return;
    char image[160];
    sr_map_image(game->map_image, image, sizeof(image));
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
    unsigned int directory_length = sr_length(path);
    while (directory_length > 0 && path[directory_length - 1] != PORT_HOST_SEPARATOR)
        directory_length--;
    if (directory_length > 0)
        directory_length--; // without the separator
    sr_write_page(path, directory_length);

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
