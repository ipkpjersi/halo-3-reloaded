"""Which account an automatic sign-in uses, and what it tells the player, with a fake service and disk."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[3]
live = (root / "port/sdk/online/live.c").read_text()
header = (root / "port/sdk/online/live.h").read_text()


def section(start, end, source=live):
    at = source.index(start)
    return source[at:source.index(end, at)] + "\n"


def function(start):
    return section(start, "\n}") + "}\n"


src = """
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;
#define PORT_MS_ABI
#define PORT_PROFILE_GAMERTAG_MAX 15
#define PORT_SIGNIN_PROFILE 1
#define LIVE_ACCOUNT_PATH_MAX 512
#define LIVE_TOKEN_CAPACITY 129
#define LIVE_SECURE_ORIGIN "https://secure"
#define LIVE_LEGACY_ORIGIN "http://legacy"
"""
src += section("typedef enum port_live_auth_status", "int port_live_prepare_profile(", header)
src += "typedef port_live_account live_account;\n"
src += section("static unsigned int str_len(", "static void sb_json_str(")
src += function("static void sb_json_str(")
src += function("static int same_text_ci(")
src += r"""
typedef struct { char legacy_path[LIVE_ACCOUNT_PATH_MAX]; } live_user;
static struct { live_user users[4]; char server_origin[64], data_path[64]; int data_path_fits; } g_live =
    { .server_origin = LIVE_SECURE_ORIGIN, .data_path = "data", .data_path_fits = 1 };
typedef struct { int kind; char name[16]; } port_profile_user_info;
static live_account saved, elsewhere;
static const char *served_name = "";   // the service's name for the account
static int service_status, signed_in, connecting, logs, writes, locked;
static char sent_name[32], sent_token[LIVE_TOKEN_CAPACITY], last_log[512], last_json[512], last_path[512];
static port_live_auth_result last_auth;
static void live_host_lock(void) { assert(!locked); locked = 1; }
static void live_host_unlock(void) { assert(locked); locked = 0; }
static int live_host_startup(void) { return 0; }
static void lan_host_log(const char *t) { assert(!locked); ++logs; strcpy(last_log, t); }
static int live_host_write_file(const char *p, const char *d, unsigned n) {
    assert(!locked); ++writes; strcpy(last_path, p); memcpy(last_json, d, n); last_json[n] = 0; return (int)n;
}
static void account_path_begin(sbuf *p, char *out) { sb_init(p, out, LIVE_ACCOUNT_PATH_MAX); sb_str(p, "data/"); }
static int read_account(const char *path, live_account *a) {
    if (strcmp(path, "profile") || !saved.token[0]) return 0;
    *a = saved; return 1;
}
static void profile_account_path_for_origin(const char *p, const char *o, char *out) { (void)p; (void)o; strcpy(out, "old"); }
static int legacy_service(void) { return 1; }
static int read_shared_account(const char *n, live_account *a) { (void)n; (void)a; return 0; }
static int find_account_elsewhere(const char *n, const char *o, live_account *a) {
    (void)o;
    if (!same_text_ci(n, elsewhere.gamertag)) return 0;
    *a = elsewhere; return 1;
}
static void save_shared_account(const live_account *a, const char *n) { (void)a; (void)n; }
static int live_http_request_auth(const char *m, const char *u, const char *body, const char *token, char *out, unsigned cap) {
    (void)m; (void)u;
    sscanf(body, "{\"gamertag\":\"%31[^\"]", sent_name);
    strcpy(sent_token, token);
    if (service_status == 200)
        snprintf(out, cap, "{\"xuid\":\"0009000000000001\",\"gamertag\":\"%s\"%s}", served_name,
            token[0] ? "" : ",\"token\":\"new\"");
    else
        snprintf(out, cap, "{\"error\":\"taken\",\"detail\":\"That gamertag is taken.\"}");
    return service_status;
}
static const char *json_find_key(const char *j, const char *k) {
    char q[40]; snprintf(q, sizeof q, "\"%s\":", k);
    const char *p = strstr(j, q); return p ? p + strlen(q) : 0;
}
static int account_json_string(const char *j, const char *k, char *out, unsigned cap) {
    const char *p = json_find_key(j, k); unsigned n = 0;
    if (!p || *p++ != '"') return 0;
    while (*p != '"' && n + 1 < cap) out[n++] = *p++;
    out[n] = 0; return 1;
}
static int parse_hex_u64(const char *t, u64 *out) { return sscanf(t, "%llx", out) == 1; }
static int port_profile_user(unsigned u, port_profile_user_info *i) {
    if (u) return 0;
    i->kind = PORT_SIGNIN_PROFILE; strcpy(i->name, "Skorge"); return 1;
}
static int port_live_user_signed_in(unsigned u) { (void)u; return signed_in; }
static int port_live_user_connecting(unsigned u) { (void)u; return connecting; }
static u32 port_live_user_generation(unsigned u) { (void)u; return 1; }
static int port_live_user_auth_result(unsigned u, u32 g, port_live_auth_result *o) { (void)u; (void)g; *o = last_auth; return 1; }
"""
for name in ("static void auth_detail(", "static int contains_ci(", "static void account_error(", "static int account_auth_ok(",
             "static int valid_account_token(", "static int selected_player_matches(", "static void sign_in_account(",
             "const char *port_live_failure_notice(", "static const char *auth_status_name(", "static void note_signin(",
             "PORT_MS_ABI int port_live_signin_notice("):
    src += function(name)
src += r"""
static port_live_auth_result go(const char *player, live_account *account) {
    port_live_auth_result r = { 0 };
    memset(account, 0, sizeof(*account));
    sent_name[0] = sent_token[0] = 0;
    sign_in_account("profile", "Skorge", "Skorge", 1, player, account, &r);
    return r;
}
int main(void) {
    live_account a;
    port_live_auth_result r;
    service_status = 200;

    // The account this profile saved has another online name: it is used, never replaced by a new one.
    strcpy(saved.gamertag, "Sk0rge"); strcpy(saved.token, "secret"); saved.xuid = 0x0009000000000001ull;
    served_name = "Sk0rge";
    r = go("Skorge", &a);
    assert(r.status == PORT_LIVE_AUTH_OK && !strcmp(sent_name, "Sk0rge") && !strcmp(sent_token, "secret"));
    note_signin(0, "Skorge", a.gamertag, &r);
    assert(logs == 1 && writes == 1 && !strcmp(last_path, "data/signin.json"));
    assert(strstr(last_json, "\"profile\":\"Skorge\",\"online\":\"Sk0rge\",\"status\":\"ok\"") && !strstr(last_json, "secret"));
    assert(strstr(last_log, "as Sk0rge (profile Skorge)") && !strstr(last_log, "secret"));
    note_signin(0, "Skorge", a.gamertag, &r);
    assert(logs == 1 && writes == 1); // told once
    note_signin(1, "Skorge", a.gamertag, &r);
    assert(logs == 2 && writes == 1); // signin.json is the first player's

    // Renamed by the owner since: the saved account takes its new name.
    served_name = "Skorge";
    r = go("Skorge", &a);
    assert(r.status == PORT_LIVE_AUTH_RENAMED_SUFFIX && !strcmp(a.gamertag, "Skorge") && !strcmp(a.token, "secret"));

    // An account found by its name in another copy, renamed since, is this player's too.
    elsewhere = saved; strcpy(elsewhere.gamertag, "Skorge"); saved.token[0] = 0; served_name = "Skorge New";
    r = go("Skorge", &a);
    assert(r.status == PORT_LIVE_AUTH_RENAMED_SUFFIX && !strcmp(sent_token, "secret"));
    elsewhere.gamertag[0] = 0;

    // No saved account: one is never taken under another name than the launcher's player.
    served_name = "Skorge 2";
    r = go("Skorge", &a);
    assert(r.status == PORT_LIVE_AUTH_PROFILE_HAS_ACCOUNT && !sent_token[0]);
    assert(go("Somebody", &a).status == PORT_LIVE_AUTH_PROFILE_HAS_ACCOUNT && !sent_name[0]);
    served_name = "Skorge";
    assert(go("Skorge", &a).status == PORT_LIVE_AUTH_OK && !strcmp(a.token, "new"));

    // A refusal says why: in the log, to the launcher and in the lobby.
    service_status = 409;
    r = go("Skorge", &a);
    assert(r.status == PORT_LIVE_AUTH_GAMERTAG_TAKEN);
    note_signin(0, "Skorge", a.gamertag, &r);
    assert(writes == 2 && strstr(last_json, "\"online\":\"\",\"status\":\"taken\"") && strstr(last_log, "could not sign in"));
    unsigned short text[128];
    assert(!port_live_signin_notice(text, 128)); // no sign-in was tried
    last_auth = r;
    assert(port_live_signin_notice(text, 128) && text[0] == 'Y' && text[5] == 'g');
    assert(port_live_signin_notice(text, 4) && text[2] && !text[3]);
    connecting = 1;
    assert(port_live_signin_notice(text, 128) && text[0] == 'S');
    signed_in = 1;
    assert(!port_live_signin_notice(text, 128));
}
"""
with tempfile.TemporaryDirectory() as folder:
    exe = Path(folder) / "signin-account.exe"
    subprocess.run(["clang", "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wno-deprecated-declarations",
                    "-Wno-unused-function", "-x", "c", "-", "-o", exe], input=src, text=True, check=True)
    subprocess.run([exe], check=True)
print("sign-in account checks passed")
