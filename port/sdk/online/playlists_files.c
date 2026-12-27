// port/sdk/online/playlists_files.c: lobby playlists' host side (playlists.h): <data>/playlists.ini, and the game type
// and map variant files its names stand for. A name is looked for in the playlist's folder first (a playlist folder of
// the Halo 3 matchmaking archives: Gametypes/<name>/ and Maps/<name>/ each hold the Xbox 360 STFS package the variant
// came in), then among the player's saved game types and map variants (the packages of <data>/content, by display
// name or file name). Map variants are decoded to the native byte order on the way (forge_blf.h), as Forge's loose
// files are.
//
// Host C with no C library (the Windows build has none): static buffers and the port's storage functions.
#include "playlists.h"
#include "../kernel/storage.h"
#include "../kernel/storage_host.h"
#include "../kernel/stfs.h"
#include "../kernel/forge_blf.h"

PORT_MS_ABI void port_write_error(const char *text);

#define PL_PATH 1024
#define PL_FILE_CAPACITY (64u * 1024u)
#define PL_POOL 32768
#define PL_PLAYLISTS 32
#define PL_LINES 256
#define PL_TOKENS 2048
#define PL_DEPTH 4 // mixes within mixes

// ---- small text helpers ----

static unsigned int pl_length(const char *s)
{
    unsigned int n = 0;
    while (s[n])
        n++;
    return n;
}

static char pl_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}

static int pl_same(const char *a, const char *b)
{
    while (*a && pl_lower(*a) == pl_lower(*b)) {
        a++;
        b++;
    }
    return pl_lower(*a) == pl_lower(*b);
}

static int pl_starts(const char *text, const char *prefix)
{
    while (*prefix && pl_lower(*text) == pl_lower(*prefix)) {
        text++;
        prefix++;
    }
    return *prefix == 0;
}

static int pl_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static void pl_log(const char *a, const char *b, const char *c)
{
    char line[512];
    unsigned int n = 0;
    const char *parts[4] = { "playlists: ", a, b, c };
    for (int p = 0; p < 4; p++)
        for (const char *s = parts[p]; s && *s && n < sizeof(line) - 2; s++)
            line[n++] = *s;
    line[n++] = '\n';
    line[n] = 0;
    port_write_error(line);
}

// `out` (size bytes) = a + b + c, 0 when it does not fit.
static int pl_join(char *out, unsigned int size, const char *a, const char *b, const char *c)
{
    unsigned int n = 0;
    const char *parts[3] = { a, b, c };
    for (int p = 0; p < 3; p++)
        for (const char *s = parts[p]; s && *s; s++) {
            if (n + 1 >= size)
                return 0;
            out[n++] = *s;
        }
    out[n] = 0;
    return 1;
}

// ---- the playlists ----

typedef struct pl_line {
    int gametype;    // a token: the game type's name
    int weight;      // 0: as many as its maps
    int maps_first;  // tokens: the maps' names
    int maps_count;  // 0: the playlist's maps
} pl_line;

typedef struct pl_playlist {
    int name;        // pool offsets, -1 for none
    int folder;
    int key;
    int lines_first, lines_count;
    int gametypes_first, gametypes_count; // gametypes = (else the folder's)
    int maps_first, maps_count;           // maps = (else the folder's)
    int mix_first, mix_count;             // mix = (tokens: playlist names, with their weights)
    int last_gametype, last_map;          // pool offsets of the last pair picked, -1 none
} pl_playlist;

static char g_pool[PL_POOL];
static int g_pool_used;
static int g_tokens[PL_TOKENS];
static int g_token_weights[PL_TOKENS];
static int g_token_count;
static pl_line g_lines[PL_LINES];
static int g_line_count;
static pl_playlist g_playlists[PL_PLAYLISTS];
static int g_playlist_count;
static int g_stop_key;
static char g_data_directory[PL_PATH];
static char g_file[PL_FILE_CAPACITY + 1];

// The last picks, kept across reloads (by playlist name).
static char g_last_names[PL_PLAYLISTS][3][PORT_PLAYLIST_NAME];
static int g_last_count;

static int pl_intern(const char *text, unsigned int length)
{
    if (g_pool_used + (int)length + 1 > PL_POOL)
        return -1;
    int offset = g_pool_used;
    __builtin_memcpy(g_pool + offset, text, length);
    g_pool[offset + length] = 0;
    g_pool_used += (int)length + 1;
    return offset;
}

static const char *pl_text(int offset)
{
    return offset >= 0 ? g_pool + offset : "";
}

// Trims [*start, *end).
static void pl_trim(const char **start, const char **end)
{
    while (*start < *end && pl_space(**start))
        (*start)++;
    while (*end > *start && pl_space((*end)[-1]))
        (*end)--;
}

// "name * 3": the name and its weight (0 when none is given).
static int pl_token(const char *start, const char *end, int *weight)
{
    pl_trim(&start, &end);
    *weight = 0;
    const char *star = end;
    for (const char *p = start; p < end; p++)
        if (*p == '*')
            star = p;
    if (star < end) {
        int w = 0;
        const char *digits = star + 1;
        while (digits < end && pl_space(*digits))
            digits++;
        int any = 0;
        for (; digits < end && *digits >= '0' && *digits <= '9' && w < 100000; digits++, any = 1)
            w = w * 10 + (*digits - '0');
        while (digits < end && pl_space(*digits))
            digits++;
        if (any && digits == end) {
            *weight = w > 0 ? w : 1;
            end = star;
            pl_trim(&start, &end);
        }
    }
    if (start >= end)
        return -1;
    return pl_intern(start, (unsigned int)(end - start));
}

// A comma-separated list into tokens. Returns the first token's index, *count how many.
static int pl_list(const char *start, const char *end, int *count)
{
    int first = g_token_count;
    *count = 0;
    while (start < end) {
        const char *comma = start;
        while (comma < end && *comma != ',')
            comma++;
        int weight;
        int token = pl_token(start, comma, &weight);
        if (token >= 0 && g_token_count < PL_TOKENS) {
            g_tokens[g_token_count] = token;
            g_token_weights[g_token_count++] = weight;
            (*count)++;
        }
        start = comma + 1;
    }
    return first;
}

// "F5" -> 5; 0 when it is none.
static int pl_key(const char *start, const char *end)
{
    pl_trim(&start, &end);
    if (end - start < 2 || pl_lower(*start) != 'f')
        return 0;
    int n = 0;
    for (const char *p = start + 1; p < end; p++) {
        if (*p < '0' || *p > '9')
            return 0;
        n = n * 10 + (*p - '0');
    }
    return n >= 1 && n <= 12 ? n : 0;
}

static int pl_is(const char *start, const char *end, const char *word)
{
    pl_trim(&start, &end);
    unsigned int n = pl_length(word);
    if ((unsigned int)(end - start) != n)
        return 0;
    for (unsigned int i = 0; i < n; i++)
        if (pl_lower(start[i]) != word[i])
            return 0;
    return 1;
}

static const char k_default_playlists[] =
    "; Lobby playlists (Settings > Gameplay / HUD > Lobby Playlists). In a Custom Games lobby you host, press a\n"
    "; playlist's key and it picks the game type and map, as Halo 3's matchmaking playlists did. After each game it\n"
    "; picks the next one when the lobby comes back. The bots and every other lobby setting stay as you set them.\n"
    "; This file is read again at each key press.\n"
    ";\n"
    "; [Name]                     a playlist, named in the notice\n"
    "; key = F5                   its key, F2 to F12 (by default F1 opens the Start Menu, F8 records bots, F11\n"
    ";                            switches the window mode and F12 may be taken by Steam)\n"
    "; game type * 2 = map, map   a game type and the maps it is played on. Every game type and map pair is as\n"
    ";                            likely as any other, unless * N gives a line its own share (2 comes up twice as\n"
    ";                            often as 1). A line whose maps are * uses the playlist's maps.\n"
    "; folder = path              a playlist folder of the Halo 3 matchmaking archives (Gametypes/<name>/ and\n"
    ";                            Maps/<name>/, each holding an Xbox 360 package), absolute or relative to the data\n"
    ";                            folder. Its names are its subfolders'. A name it does not have, or every name\n"
    ";                            without a folder, is one of your game types or map variants (imported from an\n"
    ";                            Xbox 360 or saved in game), by its name or its file name.\n"
    "; gametypes = a, b           with a folder and no game type lines: the game types (all of the folder's)\n"
    "; maps = a, b                the maps of those game types and of * lines (all of the folder's)\n"
    "; mix = A * 2, B, C          each game comes from one of these playlists, by their shares\n"
    ";\n"
    "; [settings]\n"
    "; stop_key = F9              stops the playlist\n"
    "\n"
    "[settings]\n"
    "stop_key = F9\n"
    "\n"
    "; MLG v8, Major League Gaming's settings: needs the MLG v8 game types and map variants imported.\n"
    "[MLG]\n"
    "key = F5\n"
    "MLG TS 8 = MLG Amplified 8, MLG Narrows 8, MLG Heretic 8, MLG Pit 8\n"
    "MLG CStruct TS8 = MLG Cons TS 8\n"
    "MLG King 8 = MLG Cons King 8\n"
    "MLG Ball 8 = MLG Guardian 8\n"
    "MLG CTF Nar 8 = MLG Narrows 8, MLG Pit 8\n"
    "MLG CTF 5Flag 8 = MLG Onslaught 8, MLG Heretic 8\n"
    "\n"
    "; The playlists below read the playlist folders of the Halo 3 matchmaking archives (not included): put their\n"
    "; Matchmaking Playlists folder in the data folder, or change folder = to where it is. A folder holds a\n"
    "; playlist's game types and maps but not which went together, so each game type is played on each of its maps.\n"
    "\n"
    "; MLG's free-for-all playlist.\n"
    "[MLG FFA]\n"
    "key = F7\n"
    "folder = Matchmaking Playlists/MLG FFA\n"
    "\n"
    "; Social Slayer: 4 vs 4 team slayer (Team Slayer, Team BRs, Team Rockets, Team Duals) on its maps.\n"
    "[Social Slayer]\n"
    "key = F2\n"
    "folder = Matchmaking Playlists/Social Slayer\n"
    "\n"
    "; Rumble Pit: free-for-all. Its everyday game types, on its maps without the holiday ones.\n"
    "[Rumble Pit]\n"
    "key = F3\n"
    "folder = Matchmaking Playlists/Rumble Pit\n"
    "gametypes = Slayer, Slayer BRs, Swords, Oddball, Crazy King, Juggernaut\n"
    "maps = Assembly, Blackout, Citadel, Cold Storage, Construct, Epitaph, Foundry, Ghost Town, Guardian, Heretic, "
    "Isolation, Narrows, Pit Stop, Rat_s Nest, Sandbox, Snowbound, Standoff, The Pit\n"
    "\n"
    "; Social Skirmish: team objective games (flag, bomb, territories, VIP, oddball) on its maps.\n"
    "[Social Skirmish]\n"
    "key = F4\n"
    "folder = Matchmaking Playlists/Social Skirmish\n"
    "gametypes = Multi Flag CTF, 1 Flag CTF, One Bomb, Neutral Assault, Territories, Land Grab, VIP, Team Oddball\n"
    "\n"
    "; Social: a bit of everything, team slayer most often.\n"
    "[Social]\n"
    "key = F6\n"
    "mix = Social Slayer * 2, Rumble Pit, Social Skirmish\n";

// Enumerates a folder's subfolders (the names) into tokens.
typedef struct pl_names_walk {
    int first, count;
} pl_names_walk;

static int pl_names_visit(void *context, const char *name, int is_directory)
{
    pl_names_walk *walk = (pl_names_walk *)context;
    if (!is_directory || name[0] == '.' || g_token_count >= PL_TOKENS)
        return 1;
    int token = pl_intern(name, pl_length(name));
    if (token < 0)
        return 0;
    g_tokens[g_token_count] = token;
    g_token_weights[g_token_count++] = 0;
    walk->count++;
    return 1;
}

static void pl_folder_path(const pl_playlist *playlist, char *out, unsigned int size)
{
    const char *folder = pl_text(playlist->folder);
    char converted[PL_PATH];
    unsigned int n = 0;
    for (; folder[n] && n + 1 < sizeof(converted); n++)
        converted[n] = folder[n] == '/' || folder[n] == '\\' ? PORT_HOST_SEPARATOR : folder[n];
    converted[n] = 0;
    const int absolute = converted[0] == PORT_HOST_SEPARATOR || (converted[0] && converted[1] == ':');
    const char separator[2] = { PORT_HOST_SEPARATOR, 0 };
    if (absolute ? !pl_join(out, size, converted, 0, 0) : !pl_join(out, size, g_data_directory, separator, converted))
        out[0] = 0;
}

// The folder's names of `kind` ("Gametypes" or "Maps"), for a playlist that does not list them.
static void pl_folder_names(const pl_playlist *playlist, const char *kind, int *first, int *count)
{
    char folder[PL_PATH], path[PL_PATH];
    const char separator[2] = { PORT_HOST_SEPARATOR, 0 };
    pl_folder_path(playlist, folder, sizeof(folder));
    pl_names_walk walk = { g_token_count, 0 };
    if (folder[0] && pl_join(path, sizeof(path), folder, separator, kind))
        (void)port_host_list_directory(path, pl_names_visit, &walk);
    *first = walk.first;
    *count = walk.count;
}

static void pl_parse(void)
{
    g_pool_used = 0;
    g_token_count = 0;
    g_line_count = 0;
    g_playlist_count = 0;
    g_stop_key = 7;
    pl_playlist *current = 0;
    int in_settings = 0;
    const char *p = g_file;
    while (*p) {
        const char *start = p, *end;
        while (*p && *p != '\n')
            p++;
        end = p;
        if (*p)
            p++;
        // Comments: a line starting with ; or #, and the rest of a line after " ;" or " #".
        for (const char *q = start; q < end; q++)
            if ((*q == ';' || *q == '#') && (q == start || pl_space(q[-1]))) {
                end = q;
                break;
            }
        pl_trim(&start, &end);
        if (start >= end)
            continue;
        if (*start == '[' && end[-1] == ']') {
            const char *name_start = start + 1, *name_end = end - 1;
            pl_trim(&name_start, &name_end);
            in_settings = pl_is(name_start, name_end, "settings");
            current = 0;
            if (!in_settings && name_end > name_start && g_playlist_count < PL_PLAYLISTS) {
                current = &g_playlists[g_playlist_count++];
                __builtin_memset(current, 0, sizeof(*current));
                current->name = pl_intern(name_start, (unsigned int)(name_end - name_start));
                current->folder = -1;
                current->last_gametype = current->last_map = -1;
            }
            continue;
        }
        const char *equals = start;
        while (equals < end && *equals != '=')
            equals++;
        if (equals == end)
            continue;
        const char *value = equals + 1, *value_end = end;
        pl_trim(&value, &value_end);
        if (in_settings) {
            if (pl_is(start, equals, "stop_key"))
                g_stop_key = pl_key(value, value_end);
            continue;
        }
        if (!current)
            continue;
        int count;
        if (pl_is(start, equals, "key")) {
            current->key = pl_key(value, value_end);
        } else if (pl_is(start, equals, "ranked")) {
            // An earlier version's: a playlist's games are Custom Games, never ranked.
        } else if (pl_is(start, equals, "folder")) {
            current->folder = value < value_end ? pl_intern(value, (unsigned int)(value_end - value)) : -1;
        } else if (pl_is(start, equals, "gametypes")) {
            current->gametypes_first = pl_list(value, value_end, &count);
            current->gametypes_count = count;
        } else if (pl_is(start, equals, "maps")) {
            current->maps_first = pl_list(value, value_end, &count);
            current->maps_count = count;
        } else if (pl_is(start, equals, "mix")) {
            current->mix_first = pl_list(value, value_end, &count);
            current->mix_count = count;
        } else if (g_line_count < PL_LINES) {
            pl_line *line = &g_lines[g_line_count];
            line->gametype = pl_token(start, equals, &line->weight);
            if (line->gametype < 0)
                continue;
            line->maps_first = 0;
            line->maps_count = 0;
            if (!(value_end - value == 1 && *value == '*'))
                line->maps_first = pl_list(value, value_end, &line->maps_count);
            if (!current->lines_count)
                current->lines_first = g_line_count;
            if (current->lines_first + current->lines_count == g_line_count) {
                current->lines_count++;
                g_line_count++;
            }
        }
    }
    for (int i = 0; i < g_playlist_count; i++) {
        pl_playlist *playlist = &g_playlists[i];
        // The last pair picked, when the playlist was there before.
        for (int l = 0; l < g_last_count; l++)
            if (pl_same(g_last_names[l][0], pl_text(playlist->name))) {
                playlist->last_gametype = pl_intern(g_last_names[l][1], pl_length(g_last_names[l][1]));
                playlist->last_map = pl_intern(g_last_names[l][2], pl_length(g_last_names[l][2]));
            }
        // The folder's own names, for a playlist that leaves them out.
        if (playlist->folder < 0 || playlist->mix_count)
            continue;
        if (!playlist->maps_count)
            pl_folder_names(playlist, "Maps", &playlist->maps_first, &playlist->maps_count);
        if (!playlist->lines_count && !playlist->gametypes_count)
            pl_folder_names(playlist, "Gametypes", &playlist->gametypes_first, &playlist->gametypes_count);
    }
}

PORT_MS_ABI int port_playlists_load(void)
{
    char path[PL_PATH];
    if (!port_storage_data_file("playlists.ini", path)) {
        g_playlist_count = 0;
        return 0;
    }
    unsigned int length = pl_length(path);
    while (length > 0 && path[length - 1] != PORT_HOST_SEPARATOR)
        length--;
    __builtin_memcpy(g_data_directory, path, length ? length - 1 : 0);
    g_data_directory[length ? length - 1 : 0] = 0;
    unsigned int size = 0;
    unsigned long error = port_host_read_file(path, g_file, PL_FILE_CAPACITY, &size);
    if (error == 2 || error == 3) { // none yet: the default playlists, written for the player to change
        size = sizeof(k_default_playlists) - 1;
        __builtin_memcpy(g_file, k_default_playlists, size);
        if (port_host_write_file_atomic(path, k_default_playlists, size) == 0)
            pl_log("wrote the default playlists to playlists.ini", 0, 0);
    } else if (error) {
        pl_log("playlists.ini could not be read", 0, 0);
        size = 0;
    }
    g_file[size] = 0;
    for (unsigned int i = 0; i < size; i++)
        if (!g_file[i])
            g_file[i] = ' ';
    pl_parse();
    return g_playlist_count;
}

PORT_MS_ABI int port_playlists_info(int index, port_playlist_info *info)
{
    if (index < 0 || index >= g_playlist_count || !info)
        return 0;
    const pl_playlist *playlist = &g_playlists[index];
    const char *name = pl_text(playlist->name);
    unsigned int n = 0;
    for (; name[n] && n + 1 < sizeof(info->name); n++)
        info->name[n] = name[n];
    info->name[n] = 0;
    info->key = playlist->key;
    return 1;
}

PORT_MS_ABI int port_playlists_stop_key(void)
{
    return g_stop_key;
}

// ---- the variant files ----

static port_stfs g_package;
static unsigned char g_map_file[PORT_FORGE_MAX_SIZE];

static unsigned long pl_package_read(void *context, unsigned long long offset, void *buffer, unsigned long size)
{
    return port_host_read_at(context, offset, buffer, size);
}

static const char *const k_game_variant_files[] = { "variant.ctf", "variant.slayer", "variant.oddball", "variant.koth",
    "variant.jugg", "variant.terries", "variant.assault", "variant.vip", "variant.zombiez" };

// The variant `out` wants out of the bytes of one file: a game variant as it is, a map variant decoded.
static int pl_take(const unsigned char *bytes, unsigned int size, int map, port_playlist_pick *out)
{
    if (!map) {
        if (size < 0x40)
            return 0;
        unsigned int n = size < PORT_PLAYLIST_GAME_VARIANT ? size : PORT_PLAYLIST_GAME_VARIANT;
        __builtin_memcpy(out->game_variant, bytes, n);
        __builtin_memset(out->game_variant + n, 0, PORT_PLAYLIST_GAME_VARIANT - n);
        return 1;
    }
    if (size < PORT_FORGE_FILE_SIZE || size > PORT_FORGE_MAX_SIZE)
        return 0;
    if (bytes != g_map_file)
        __builtin_memcpy(g_map_file, bytes, size);
    if (!port_forge_blf_decode(g_map_file, size))
        return 0;
    port_forge_blf_prepare_play(g_map_file);
    __builtin_memcpy(out->map_variant, g_map_file, PORT_FORGE_FILE_SIZE);
    __builtin_memset(out->map_variant + PORT_FORGE_FILE_SIZE, 0, PORT_PLAYLIST_MAP_VARIANT - PORT_FORGE_FILE_SIZE);
    return 1;
}

// The first package file in `directory` (a playlist folder's Gametypes/<name> or Maps/<name>).
typedef struct pl_first_walk {
    char name[256];
} pl_first_walk;

static int pl_first_visit(void *context, const char *name, int is_directory)
{
    pl_first_walk *walk = (pl_first_walk *)context;
    if (is_directory || name[0] == '.' || pl_length(name) >= sizeof(walk->name))
        return 1;
    __builtin_memcpy(walk->name, name, pl_length(name) + 1);
    return 0;
}

static int pl_from_folder(const pl_playlist *playlist, const char *name, int map, port_playlist_pick *out)
{
    if (playlist->folder < 0)
        return 0;
    char folder[PL_PATH], directory[PL_PATH], path[PL_PATH];
    const char separator[2] = { PORT_HOST_SEPARATOR, 0 };
    pl_folder_path(playlist, folder, sizeof(folder));
    if (!folder[0] || !pl_join(directory, sizeof(directory), folder, separator, map ? "Maps" : "Gametypes") ||
        !pl_join(directory, sizeof(directory), directory, separator, name))
        return 0;
    pl_first_walk walk;
    walk.name[0] = 0;
    if (port_host_list_directory(directory, pl_first_visit, &walk) != 0 || !walk.name[0] ||
        !pl_join(path, sizeof(path), directory, separator, walk.name))
        return 0;
    void *file = 0;
    unsigned long long size = 0;
    if (port_host_open_read(path, &file, &size) != 0)
        return 0;
    int result = 0;
    if (port_stfs_open(&g_package, pl_package_read, file, size, 1) == 0) {
        long entry = -1;
        if (map)
            entry = port_stfs_find(&g_package, "sandbox.map");
        for (unsigned int i = 0; !map && entry < 0 && i < sizeof(k_game_variant_files) / sizeof(k_game_variant_files[0]); i++)
            entry = port_stfs_find(&g_package, k_game_variant_files[i]);
        if (entry >= 0) {
            unsigned long bytes = g_package.entries[entry].size;
            unsigned int done = 0;
            if (bytes <= sizeof(g_map_file) &&
                port_stfs_read(&g_package, (unsigned long)entry, 0, g_map_file, bytes, &done) == 0 && done == bytes)
                result = pl_take(g_map_file, done, map, out);
        }
    } else {
        pl_log("a package could not be read (damaged?): ", path, 0);
    }
    (void)port_host_close(file, 0);
    return result;
}

// The player's saved packages: <data>/content/<owner>/4D5307E6/00000001/<package>.header, matched by display name
// (without its " (... Variant)" ending) or file name. Of several with the name, the lowest file name, so the same one
// each time.
typedef struct pl_content_walk {
    const char *name;
    int map;
    char directory[PL_PATH]; // the type directory being listed
    char best[PL_PATH];      // the package directory found
    char best_file[48];
} pl_content_walk;

static int pl_content_visit(void *context, const char *entry, int is_directory)
{
    pl_content_walk *walk = (pl_content_walk *)context;
    unsigned int length = pl_length(entry);
    if (is_directory || length < 8 || !pl_same(entry + length - 7, ".header"))
        return 1;
    char path[PL_PATH];
    const char separator[2] = { PORT_HOST_SEPARATOR, 0 };
    if (!pl_join(path, sizeof(path), walk->directory, separator, entry))
        return 1;
    unsigned char header[336];
    unsigned int size = 0;
    if (port_host_read_file(path, header, sizeof(header), &size) != 0 || size != sizeof(header) ||
        header[0] != 'H' || header[1] != '3' || header[2] != 'C' || header[3] != 'H')
        return 1;
    char file_name[48], display[PORT_PLAYLIST_NAME * 2];
    unsigned int n = 0;
    for (; n < 42 && header[28 + n]; n++)
        file_name[n] = (char)header[28 + n];
    file_name[n] = 0;
    // The display name (UTF-16): only its ASCII matters for a match.
    n = 0;
    for (unsigned int i = 0; i < 128 && n + 1 < sizeof(display); i++) {
        unsigned int c = header[72 + 2 * i] | (unsigned int)header[73 + 2 * i] << 8;
        if (!c)
            break;
        display[n++] = c < 0x80 ? (char)c : '?';
    }
    display[n] = 0;
    if (n > 8 && pl_same(display + n - 8, "Variant)")) {
        while (n > 0 && display[n - 1] != '(')
            n--;
        while (n > 0 && (display[n - 1] == '(' || display[n - 1] == ' '))
            n--;
        display[n] = 0;
    }
    const int is_map = pl_starts(file_name, "usermap");
    if (is_map != walk->map || (!pl_same(display, walk->name) && !pl_same(file_name, walk->name)))
        return 1;
    // The lowest file name wins.
    if (walk->best[0]) {
        unsigned int i = 0;
        while (file_name[i] && file_name[i] == walk->best_file[i])
            i++;
        if ((unsigned char)file_name[i] >= (unsigned char)walk->best_file[i])
            return 1;
    }
    length = pl_length(path) - 7; // the package directory beside its header
    __builtin_memcpy(walk->best, path, length);
    walk->best[length] = 0;
    __builtin_memcpy(walk->best_file, file_name, pl_length(file_name) + 1);
    return 1;
}

typedef struct pl_owner_walk {
    pl_content_walk *content;
    char root[PL_PATH];
} pl_owner_walk;

static int pl_owner_visit(void *context, const char *entry, int is_directory)
{
    pl_owner_walk *walk = (pl_owner_walk *)context;
    const char separator[2] = { PORT_HOST_SEPARATOR, 0 };
    if (!is_directory || entry[0] == '.')
        return 1;
    char owner[PL_PATH];
    if (!pl_join(owner, sizeof(owner), walk->root, separator, entry) ||
        !pl_join(walk->content->directory, sizeof(walk->content->directory), owner, separator, "4D5307E6") ||
        !pl_join(walk->content->directory, sizeof(walk->content->directory), walk->content->directory, separator, "00000001"))
        return 1;
    (void)port_host_list_directory(walk->content->directory, pl_content_visit, walk->content);
    return 1;
}

static int pl_from_content(const char *name, int map, port_playlist_pick *out)
{
    static pl_content_walk content;
    static pl_owner_walk owners;
    __builtin_memset(&content, 0, sizeof(content));
    content.name = name;
    content.map = map;
    owners.content = &content;
    if (!port_storage_data_file("content", owners.root))
        return 0;
    (void)port_host_list_directory(owners.root, pl_owner_visit, &owners);
    if (!content.best[0])
        return 0;
    const char separator[2] = { PORT_HOST_SEPARATOR, 0 };
    char path[PL_PATH];
    for (unsigned int i = 0; i < (map ? 1u : sizeof(k_game_variant_files) / sizeof(k_game_variant_files[0])); i++) {
        if (!pl_join(path, sizeof(path), content.best, separator, map ? "sandbox.map" : k_game_variant_files[i]))
            return 0;
        unsigned int size = 0;
        unsigned long error = port_host_read_file(path, g_map_file, sizeof(g_map_file), &size);
        if (error == 0)
            return pl_take(g_map_file, size, map, out);
    }
    return 0;
}

static int pl_load(const pl_playlist *playlist, const char *name, int map, port_playlist_pick *out)
{
    return pl_from_folder(playlist, name, map, out) || pl_from_content(name, map, out);
}

// ---- the pick ----

static unsigned int g_random;

static unsigned int pl_random(unsigned int below)
{
    g_random ^= g_random << 13;
    g_random ^= g_random >> 17;
    g_random ^= g_random << 5;
    return below ? g_random % below : 0;
}

static int pl_find(const char *name)
{
    for (int i = 0; i < g_playlist_count; i++)
        if (pl_same(pl_text(g_playlists[i].name), name))
            return i;
    return -1;
}

// The playlist a game comes from: through its mix (by the shares) down to one with game types.
static int pl_resolve(int index, int depth)
{
    const pl_playlist *playlist = &g_playlists[index];
    if (!playlist->mix_count || depth >= PL_DEPTH)
        return index;
    int total = 0;
    for (int i = 0; i < playlist->mix_count; i++) {
        int w = g_token_weights[playlist->mix_first + i];
        total += w > 0 ? w : 1;
    }
    int roll = (int)pl_random((unsigned int)total);
    for (int i = 0; i < playlist->mix_count; i++) {
        int w = g_token_weights[playlist->mix_first + i];
        roll -= w > 0 ? w : 1;
        if (roll < 0) {
            int target = pl_find(pl_text(g_tokens[playlist->mix_first + i]));
            if (target < 0 || target == index) {
                pl_log("mix names a playlist there is none of: ", pl_text(g_tokens[playlist->mix_first + i]), 0);
                return -1;
            }
            return pl_resolve(target, depth + 1);
        }
    }
    return -1;
}

// A pair of a playlist with game types: its game type and map names (pool offsets).
static int pl_choose(const pl_playlist *playlist, int *gametype, int *map)
{
    int total = 0;
    const int lines = playlist->lines_count;
    const int count = lines ? lines : playlist->gametypes_count;
    for (int i = 0; i < count; i++) {
        if (lines) {
            const pl_line *line = &g_lines[playlist->lines_first + i];
            const int maps = line->maps_count ? line->maps_count : playlist->maps_count;
            total += maps ? (line->weight ? line->weight : maps) : 0;
        } else {
            const int w = g_token_weights[playlist->gametypes_first + i];
            total += playlist->maps_count ? (w ? w : playlist->maps_count) : 0;
        }
    }
    if (total <= 0)
        return 0;
    int roll = (int)pl_random((unsigned int)total);
    for (int i = 0; i < count; i++) {
        int first, maps, weight;
        if (lines) {
            const pl_line *line = &g_lines[playlist->lines_first + i];
            first = line->maps_count ? line->maps_first : playlist->maps_first;
            maps = line->maps_count ? line->maps_count : playlist->maps_count;
            weight = maps ? (line->weight ? line->weight : maps) : 0;
            *gametype = line->gametype;
        } else {
            const int w = g_token_weights[playlist->gametypes_first + i];
            first = playlist->maps_first;
            maps = playlist->maps_count;
            weight = maps ? (w ? w : maps) : 0;
            *gametype = g_tokens[playlist->gametypes_first + i];
        }
        roll -= weight;
        if (roll < 0) {
            *map = g_tokens[first + (int)pl_random((unsigned int)maps)];
            return 1;
        }
    }
    return 0;
}

static void pl_copy(char *out, const char *text)
{
    unsigned int n = 0;
    for (; text[n] && n + 1 < PORT_PLAYLIST_NAME; n++)
        out[n] = text[n];
    out[n] = 0;
}

PORT_MS_ABI int port_playlists_pick(int index, unsigned int seed, port_playlist_pick *pick)
{
    if (index < 0 || index >= g_playlist_count || !pick)
        return 0;
    g_random = seed ? seed : 0x9e3779b9u;
    for (int i = 0; i < 4; i++)
        (void)pl_random(0);
    pl_playlist *top = &g_playlists[index];
    for (int attempt = 0; attempt < 12; attempt++) {
        int from = pl_resolve(index, 0);
        if (from < 0)
            return 0;
        pl_playlist *playlist = &g_playlists[from];
        int gametype = -1, map = -1;
        if (!pl_choose(playlist, &gametype, &map)) {
            pl_log(pl_text(playlist->name), " has no game types and maps to pick from", 0);
            continue;
        }
        // Not the last pair again, when another may come up.
        if (attempt < 6 && top->last_gametype >= 0 && pl_same(pl_text(gametype), pl_text(top->last_gametype)) &&
            pl_same(pl_text(map), pl_text(top->last_map)))
            continue;
        if (!pl_load(playlist, pl_text(gametype), 0, pick)) {
            pl_log("no game type named ", pl_text(gametype), 0);
            continue;
        }
        if (!pl_load(playlist, pl_text(map), 1, pick)) {
            pl_log("no map variant named ", pl_text(map), 0);
            continue;
        }
        pl_copy(pick->gametype, pl_text(gametype));
        pl_copy(pick->map, pl_text(map));
        top->last_gametype = gametype;
        top->last_map = map;
        // Remembered across reloads.
        int slot = 0;
        while (slot < g_last_count && !pl_same(g_last_names[slot][0], pl_text(top->name)))
            slot++;
        if (slot < PL_PLAYLISTS) {
            if (slot == g_last_count)
                g_last_count++;
            pl_copy(g_last_names[slot][0], pl_text(top->name));
            pl_copy(g_last_names[slot][1], pick->gametype);
            pl_copy(g_last_names[slot][2], pick->map);
        }
        return 1;
    }
    return 0;
}
