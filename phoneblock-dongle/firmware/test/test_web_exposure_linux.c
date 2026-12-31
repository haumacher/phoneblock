#define _GNU_SOURCE   // strcasestr

// The once-a-day report of a request from the internet that the gate refused
// (#476), through the real Linux web server, log sink and error ring. The
// test client connects over loopback, so an internet client is simulated the
// way a local reverse proxy forwards one: with X-Forwarded-For. Addresses
// from the documentation ranges stand in for public ones.
//
// And the levels of the access protection (#890): which route answers whom at
// "Off", "Settings only" (also read-only) and "Everything", with and without a
// session, from the home network and from outside (always refused, #896); the
// fields of the reduced /api/status; the stored level after an update, a
// downgrade and with a broken entry; and the activation, against a fake
// phoneblock.net.

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "api.h"
#include "call_rec.h"
#include "cJSON.h"
#include "config.h"
#include "linux_test_util.h"
#include "log_capture.h"
#include "platform.h"
#include "stats.h"
#include "web.h"

static const char k_report[] = "request from the internet refused: "
                               "check the port forwarding in your router";

static void request(uint16_t port, const char *headers,
                    char *response, size_t capacity)
{
    char message[512];
    int length = snprintf(message, sizeof(message),
        "GET /api/status HTTP/1.1\r\nHost: localhost\r\n%s"
        "Connection: close\r\n\r\n", headers);
    REQUIRE(length > 0 && (size_t)length < sizeof(message));

    int client = socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(client >= 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(port),
    };
    REQUIRE(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(send(client, message, (size_t)length, 0) == length);

    size_t received = 0;
    while (received + 1 < capacity) {
        ssize_t count = recv(client, response + received,
                             capacity - received - 1, 0);
        if (count == 0) break;
        REQUIRE(count > 0);
        received += (size_t)count;
    }
    response[received] = '\0';
    close(client);
    REQUIRE(received > 0);
}

// Number of ERROR entries with the report text; no ring entry may carry the
// client's address.
static int reports(void)
{
    static stats_error_t errs[STATS_MAX_ERRORS];
    int n = stats_snapshot_errors(errs, STATS_MAX_ERRORS);
    int found = 0;
    for (int i = 0; i < n; i++) {
        REQUIRE(strstr(errs[i].message, "203.0.113") == NULL);
        REQUIRE(strstr(errs[i].message, "/api/status") == NULL);
        if (errs[i].level == STATS_LOG_LEVEL_ERROR
                && strcmp(errs[i].tag, "web_auth") == 0
                && strcmp(errs[i].message, k_report) == 0) {
            found++;
        }
    }
    return found;
}

// --- access protection levels (#890) --------------------------------------

#define SESSION "0123456789abcdef0123456789abcdef"
#define COOKIE  "Cookie: pb_session=" SESSION "\r\n"
#define OWNER   "owner@example.org"

// Who may use a route without a session at the level "Settings only".
enum { VIEW, ACTION, SETTING, HTML, PUBLIC, STICK };

// Every route of web.c's table (checked against the source below). SETTING
// and HTML need the session; HTML routes redirect instead of a 401. STICK:
// not in the Linux build, so only listed.
static const struct { const char *method, *uri; int kind; const char *body; } k_routes[] = {
    { "GET",  "/api/status",               VIEW,    NULL },
    { "GET",  "/api/calls",                VIEW,    NULL },
    { "GET",  "/api/recording",            VIEW,    NULL },
    { "POST", "/api/rate",                 ACTION,  "number=x&rating=G_FRAUD" },
    { "POST", "/api/whitelist",            ACTION,  "number=x" },
    { "GET",  "/api/phonebook/search",     ACTION,  NULL },
    { "POST", "/api/phonebook/add",        ACTION,  "number=x&name=Jane" },
    { "POST", "/api/calls/clear",          ACTION,  "" },
    { "POST", "/api/recording/delete",     ACTION,  "" },
    { "POST", "/api/device-name",          SETTING, "name=x" },
    { "GET",  "/api/errors",               SETTING, NULL },
    { "GET",  "/api/log/stream",           STICK,   NULL },
    { "POST", "/api/errors/clear",         SETTING, "" },
    { "POST", "/api/counters/reset",       SETTING, "" },
    { "POST", "/api/display/wake",         STICK,   "" },
    { "POST", "/api/factory-reset",        SETTING, "confirm=0" },
    { "POST", "/api/dev/crash",            STICK,   "confirm=0" },
    { "POST", "/api/dev/heap-smash",       STICK,   "confirm=0" },
    { "POST", "/api/firmware",             SETTING, "x" },
    { "POST", "/api/firmware/check",       SETTING, "" },
    { "POST", "/api/firmware/install",     SETTING, "" },
    { "GET",  "/api/announcement",         SETTING, NULL },
    { "POST", "/api/announcement",         SETTING, "x" },
    { "POST", "/api/announcement/reset",   SETTING, "" },
    { "GET",  "/api/announcement-anon",    SETTING, NULL },
    { "POST", "/api/announcement-anon",    SETTING, "x" },
    { "POST", "/api/announcement-anon/reset", SETTING, "" },
    { "GET",  "/api/recording-notice",     SETTING, NULL },
    { "POST", "/api/recording-notice",     SETTING, "x" },
    { "POST", "/api/recording-notice/reset", SETTING, "" },
    { "GET",  "/api/dialog",               SETTING, NULL },
    { "POST", "/api/dialog",               SETTING, "x" },
    { "POST", "/api/dialog/reset",         SETTING, "" },
    { "GET",  "/api/dialog/speakers",      SETTING, NULL },
    { "POST", "/api/sync/run",             SETTING, "" },
    { "GET",  "/api/phonebooks",           SETTING, NULL },
    { "POST", "/api/dev/i18n",             SETTING, "x" },
    { "POST", "/api/blocklist-sync/run",   SETTING, "" },
    { "POST", "/api/carddav/book",         SETTING, "url=x" },
    { "POST", "/api/mail/test",            SETTING, "" },
    { "POST", "/api/webhook/test",         SETTING, "index=0" },
    { "POST", "/api/config",               SETTING, "auth_level=settings&auth_readonly=0" },
    { "POST", "/api/fritzbox-setup",       SETTING, "host=x" },
    { "GET",  "/api/fritzbox-2fa-status",  SETTING, NULL },
    { "POST", "/api/token-test",           SETTING, "" },
    { "POST", "/api/link/start",           SETTING, "" },
    { "GET",  "/api/link/status",          SETTING, NULL },
    { "POST", "/auth/disable",             SETTING, "" },
    { "GET",  "/register-start",           HTML,    NULL },
    { "GET",  "/token-callback",           HTML,    NULL },
    { "GET",  "/auth/login-link",          HTML,    NULL },
    { "GET",  "/health",                   PUBLIC,  NULL },
    { "GET",  "/",                         PUBLIC,  NULL },
    { "GET",  "/favicon.ico",              PUBLIC,  NULL },
    { "GET",  "/ab-logo-bot.svg",          PUBLIC,  NULL },
    { "GET",  "/display.js",               STICK,   NULL },
    { "GET",  "/rec.js",                   PUBLIC,  NULL },
    { "GET",  "/api/i18n/ui",              PUBLIC,  NULL },
    { "GET",  "/auth/start",               PUBLIC,  NULL },
    { "GET",  "/auth/callback",            PUBLIC,  NULL },
    { "POST", "/auth/logout",              PUBLIC,  "" },
    { "OPTIONS", "/*",                     PUBLIC,  NULL },
};
#define N_ROUTES ((int)(sizeof(k_routes) / sizeof(k_routes[0])))

// A route added to web.c must be given a kind above: the tests then cover it.
static void check_route_list(void)
{
    FILE *f = fopen("../main/web.c", "r");
    REQUIRE(f != NULL);
    char line[512], uri[64], method[16];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        const char *entry = strstr(line, "{ .uri = \"");
        if (!entry) continue;
        REQUIRE(sscanf(entry, "{ .uri = \"%63[^\"]\", .method = WEB_HTTP_%15[A-Z]",
                       uri, method) == 2);
        bool known = false;
        for (int i = 0; i < N_ROUTES; i++) {
            known |= strcmp(k_routes[i].uri, uri) == 0
                  && strcmp(k_routes[i].method, method) == 0;
        }
        if (!known) fprintf(stderr, "route without a kind: %s %s\n", method, uri);
        REQUIRE(known);
        found++;
    }
    fclose(f);
    REQUIRE(found == N_ROUTES);
}

static char s_resp[65536];

// One request; returns the status code, the response is in s_resp.
static int call(uint16_t port, const char *method, const char *uri,
                const char *headers, const char *form)
{
    char message[1024];
    int length = form
        ? snprintf(message, sizeof(message),
            "%s %s HTTP/1.1\r\nHost: localhost\r\n%sConnection: close\r\n"
            "Content-Type: application/x-www-form-urlencoded\r\n"
            "Content-Length: %zu\r\n\r\n%s", method, uri, headers, strlen(form), form)
        : snprintf(message, sizeof(message),
            "%s %s HTTP/1.1\r\nHost: localhost\r\n%sConnection: close\r\n\r\n",
            method, uri, headers);
    REQUIRE(length > 0 && (size_t)length < sizeof(message));
    int client = socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(client >= 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(port),
    };
    REQUIRE(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(send(client, message, (size_t)length, MSG_NOSIGNAL) == length);
    size_t got = 0;
    while (got + 1 < sizeof(s_resp)) {
        ssize_t n = recv(client, s_resp + got, sizeof(s_resp) - got - 1, 0);
        if (n <= 0) break;
        got += (size_t)n;
    }
    s_resp[got] = '\0';
    close(client);
    int code = 0;
    REQUIRE(sscanf(s_resp, "HTTP/1.%*d %d", &code) == 1);
    return code;
}

static const char *body_of(void)
{
    const char *b = strstr(s_resp, "\r\n\r\n");
    REQUIRE(b != NULL);
    return b + 4;
}

typedef enum { SERVED, LOGIN, LOCAL_ONLY, TO_START } verdict;

static verdict ask(uint16_t port, int i, const char *headers)
{
    int code = call(port, k_routes[i].method, k_routes[i].uri, headers, k_routes[i].body);
    if (strstr(s_resp, "\"reason\":\"login_required\"")) {
        REQUIRE(code == 401);
        return LOGIN;
    }
    REQUIRE(code != 401);
    if (code == 403) return LOCAL_ONLY;
    if (code == 302 && strcasestr(s_resp, "\r\nLocation: /\r\n")) return TO_START;
    return SERVED;
}

static void expect(uint16_t port, int i, const char *headers, verdict want, const char *what)
{
    verdict got = ask(port, i, headers);
    if (got != want) {
        fprintf(stderr, "%s: %s %s: got %d, want %d\n%.300s\n", what,
                k_routes[i].method, k_routes[i].uri, got, want, s_resp);
    }
    REQUIRE(got == want);
}

static void set_level(const char *enabled, const char *level, const char *readonly)
{
    config_update_t u = { .auth_enabled = enabled, .auth_level = level,
                          .auth_readonly = readonly, .auth_user = OWNER,
                          .auth_persist = SESSION };
    REQUIRE(config_update(&u) == PB_KV_OK);
}

#define PAD "192.168.1.5, 192.168.1.5, 192.168.1.5, 192.168.1.5"

// Clients. Loopback stands in for the home network; the others come through a
// local reverse proxy, which tells the real client.
static const char *const k_local[] = {
    "", "X-Forwarded-For: 192.168.1.5\r\n", "Forwarded: for=192.168.1.5\r\n",
    "X-Ingress-Path: /api/hassio_ingress/abc\r\nX-Forwarded-For: 172.30.32.1\r\n",
};
static const char *const k_remote[] = {
    "X-Forwarded-For: 203.0.113.7\r\n", "Forwarded: for=203.0.113.7\r\n",
    "X-Forwarded-For: 192.168.1.5, 203.0.113.7\r\n",   // spoofed first entry
    "X-Forwarded-For: garbage\r\n", "X-Forwarded-For: 100.64.0.1\r\n",
    // Padded by the client beyond what the dongle reads.
    "X-Forwarded-For: " PAD PAD PAD PAD PAD PAD ", 203.0.113.7\r\n",
    "Forwarded: for=" PAD PAD PAD PAD PAD PAD ", for=203.0.113.7\r\n",
};
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

// Every route for every kind of client at one level. `view` / `action`: what
// a start page route answers a local client without a session.
static void check_level(uint16_t port, const char *what, bool protected,
                        verdict view, verdict action)
{
    for (int i = 0; i < N_ROUTES; i++) {
        int kind = k_routes[i].kind;
        if (kind == STICK) continue;
        // From outside: refused on every route, also with the session.
        for (int c = 0; c < COUNT(k_remote); c++) {
            expect(port, i, k_remote[c], LOCAL_ONLY, what);
            char with_session[512];
            snprintf(with_session, sizeof(with_session), "%s" COOKIE, k_remote[c]);
            expect(port, i, with_session, LOCAL_ONLY, what);
        }
        if (kind == PUBLIC) {
            // No login needed; signing out would end the session.
            if (strcmp(k_routes[i].uri, "/auth/logout") == 0) continue;
            for (int c = 0; c < COUNT(k_local); c++) {
                verdict got = ask(port, i, k_local[c]);
                REQUIRE(got != LOCAL_ONLY && got != LOGIN);
            }
            continue;
        }
        verdict refused = kind == HTML ? TO_START : LOGIN;
        // Served setting routes would act (reset, disable, OTA): two harmless
        // ones stand for them.
        bool harmless = kind == VIEW || kind == ACTION
            || strcmp(k_routes[i].uri, "/api/errors") == 0
            || strcmp(k_routes[i].uri, "/api/phonebooks") == 0;
        for (int c = 0; c < COUNT(k_local); c++) {
            if (protected || harmless) {
                expect(port, i, k_local[c], kind == VIEW ? view
                       : kind == ACTION ? action
                       : protected ? refused : SERVED, what);
            }
            char with_session[256];
            snprintf(with_session, sizeof(with_session), "%s" COOKIE, k_local[c]);
            if (harmless) expect(port, i, with_session, SERVED, what);
        }
        // A wrong session is none.
        if (protected) {
            expect(port, i, "Cookie: pb_session=ffffffffffffffffffffffffffffffff\r\n",
                   kind == VIEW ? view : kind == ACTION ? action : refused, what);
        }
    }
}

// The fields a visitor without a login gets. A new one is a decision: it must
// be something the start page shows, and no configuration.
static const char *const k_guest_fields[] = {
    "firmware_version", "uptime_s", "ip_address", "ui_lang",
    "i18n.have_ui_pack", "i18n.running", "i18n.ever_ran", "i18n.sync_lang",
    "sip.registered", "sip.registered_for_s",
    "phoneblock.token_ok", "phoneblock.last_api_ms", "phoneblock.last_api_failed",
    "phoneblock.last_api_error.kind", "phoneblock.last_api_error.detail",
    "phoneblock.last_api_error.http_status", "phoneblock.last_api_error.ago_s",
    "phonebook.available",
    "counters.total", "counters.spam_blocked", "counters.legitimate", "counters.errors",
    "recording.available",
    "auth.enabled", "auth.level", "auth.readonly", "auth.logged_in",
};

static int check_fields(const cJSON *object, const char *prefix)
{
    int n = 0;
    const cJSON *item;
    cJSON_ArrayForEach(item, object) {
        char path[128];
        snprintf(path, sizeof(path), "%s%s%s", prefix, prefix[0] ? "." : "", item->string);
        if (cJSON_IsObject(item)) { n += check_fields(item, path); continue; }
        bool allowed = false;
        for (int i = 0; i < COUNT(k_guest_fields); i++) {
            allowed |= strcmp(path, k_guest_fields[i]) == 0;
        }
        if (!allowed) fprintf(stderr, "not allowed without a login: %s\n", path);
        REQUIRE(allowed);
        n++;
    }
    return n;
}

static cJSON *get_status(uint16_t port, const char *headers)
{
    REQUIRE(call(port, "GET", "/api/status", headers, NULL) == 200);
    cJSON *root = cJSON_Parse(body_of());
    REQUIRE(root != NULL);
    return root;
}

// The level /api/status reports, with the session.
static bool level_is(uint16_t port, const char *level, bool readonly)
{
    cJSON *root = get_status(port, COOKIE);
    const cJSON *auth = cJSON_GetObjectItem(root, "auth");
    bool ok = strcmp(cJSON_GetObjectItem(auth, "level")->valuestring, level) == 0
        && cJSON_IsTrue(cJSON_GetObjectItem(auth, "readonly")) == readonly
        && cJSON_IsTrue(cJSON_GetObjectItem(auth, "enabled")) == (strcmp(level, "off") != 0);
    cJSON_Delete(root);
    return ok;
}

// The stored value of a key, "" if there is none.
static const char *stored(const char *key)
{
    static char value[128];
    size_t len = sizeof(value);
    pb_kv_t *kv;
    REQUIRE(pb_kv_open("phoneblock", false, &kv) == PB_KV_OK);
    if (pb_kv_get_string(kv, key, value, &len) != PB_KV_OK) value[0] = '\0';
    pb_kv_close(kv);
    return value;
}

// Stores raw values as found after a reboot (NULL: key missing), and reloads.
static void boot_with(const char *level, const char *readonly)
{
    pb_kv_t *kv;
    REQUIRE(pb_kv_open("phoneblock", true, &kv) == PB_KV_OK);
    REQUIRE(pb_kv_set_string(kv, "auth_enabled", "1") == PB_KV_OK);
    if (level) REQUIRE(pb_kv_set_string(kv, "auth_level", level) == PB_KV_OK);
    else pb_kv_erase_key(kv, "auth_level");
    if (readonly) REQUIRE(pb_kv_set_string(kv, "auth_readonly", readonly) == PB_KV_OK);
    else pb_kv_erase_key(kv, "auth_readonly");
    REQUIRE(pb_kv_commit(kv) == PB_KV_OK);
    pb_kv_close(kv);
    config_load();
    REQUIRE(config_auth_enabled());
}

// --- fake phoneblock.net: POST /auth/verify-code names s_fake_user; every
// other request (a rating) is refused.
static int s_fake_fd;
static const char *volatile s_fake_user = OWNER;

static void *fake_server(void *unused)
{
    (void)unused;
    for (;;) {
        int client = accept(s_fake_fd, NULL, NULL);
        if (client < 0) return NULL;
        char message[4096];
        size_t got = 0;
        for (;;) {
            ssize_t n = recv(client, message + got, sizeof(message) - 1 - got, 0);
            if (n <= 0) break;
            got += (size_t)n;
            message[got] = '\0';
            const char *end = strstr(message, "\r\n\r\n");
            const char *length = strcasestr(message, "Content-Length: ");
            if (end && got >= (size_t)(end + 4 - message)
                              + (length ? (size_t)atoi(length + 16) : 0)) break;
        }
        bool verify = strncmp(message, "POST /auth/verify-code ", 23) == 0;
        char json[128], answer[512];
        snprintf(json, sizeof(json), "{\"ok\":true,\"user\":\"%s\"}", s_fake_user);
        int n = snprintf(answer, sizeof(answer),
            "HTTP/1.1 %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n"
            "Connection: close\r\n\r\n%s", verify ? "200 OK" : "404 Not Found",
            strlen(json), json);
        send(client, answer, (size_t)n, MSG_NOSIGNAL);
        close(client);
    }
}

static void start_fake_server(void)
{
    s_fake_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
    };
    REQUIRE(bind(s_fake_fd, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(listen(s_fake_fd, 4) == 0);
    socklen_t length = sizeof(address);
    REQUIRE(getsockname(s_fake_fd, (struct sockaddr *)&address, &length) == 0);
    char url[64];
    snprintf(url, sizeof(url), "http://127.0.0.1:%u", (unsigned)ntohs(address.sin_port));
    config_update_t u = { .phoneblock_base_url = url };
    REQUIRE(config_update(&u) == PB_KV_OK);
    pthread_t thread;
    REQUIRE(pthread_create(&thread, NULL, fake_server, NULL) == 0);
}

// GET /auth/start<query>; the nonce goes into `state`.
static void sign_in_start(uint16_t port, const char *query, char state[64])
{
    char uri[128];
    snprintf(uri, sizeof(uri), "/auth/start%s", query);
    REQUIRE(call(port, "GET", uri, "", NULL) == 302);
    const char *p = strstr(s_resp, "&state=");
    REQUIRE(p != NULL && sscanf(p, "&state=%63[0-9a-f]", state) == 1);
}

// GET /auth/callback as `user`; true if it opened a session.
static bool sign_in_finish(uint16_t port, const char *state, const char *user)
{
    s_fake_user = user;
    char uri[160];
    snprintf(uri, sizeof(uri), "/auth/callback?code=abc&state=%s", state);
    REQUIRE(call(port, "GET", uri, "", NULL) == 302);
    return strcasestr(s_resp, "\r\nSet-Cookie: pb_session=") != NULL;
}

static void check_levels(uint16_t port)
{
    char state[64];
    check_route_list();
    start_fake_server();

    // A dongle whose setup is complete, every setting recognizable.
    config_update_t setup = {
        .sip_host = "SECRET.example", .sip_user = "SECRET-sip", .sip_pass = "SECRET-sippw",
        .sip_auth_user = "SECRET-auth", .sip_outbound = "SECRET-out", .sip_realm = "SECRET-realm",
        .sip_stun = "SECRET-stun", .sip_internal_number = "SECRET-int",
        .fritzbox_app_user = "SECRET-app", .fritzbox_app_pass = "SECRET-apppw",
        .fritzbox_phonebook_name = "SECRET-book",
        .phoneblock_token = "SECRET-token", .smtp_host = "SECRET.mail.example",
        .smtp_user = "SECRET@example.org", .smtp_pass = "SECRET-mailpw",
        .smtp_from = "SECRET-from@example.org", .smtp_to = "SECRET-to@example.org",
        .carddav_url = "https://SECRET.example/dav/", .carddav_user = "SECRET-dav",
        .carddav_pass = "SECRET-davpw", .webhook_urls = "http://SECRET.example/hook",
        .spam_names = "SECRET-name",
    };
    REQUIRE(config_update(&setup) == PB_KV_OK);

    // Who gets what, for all routes.
    set_level("0", "", "");
    check_level(port, "off", false, SERVED, SERVED);
    set_level("1", "", "");
    check_level(port, "everything", true, LOGIN, LOGIN);
    set_level("1", "settings", "0");
    check_level(port, "settings only", true, SERVED, SERVED);
    set_level("1", "settings", "1");
    check_level(port, "settings only, read-only", true, SERVED, LOGIN);

    // Read-only: list and recordings stay available, nothing is deleted.
    stats_record_call("0301234560", "", NULL, VERDICT_SPAM);
    uint32_t seq = stats_last_call_seq();
    call_rec_t *rec = call_rec_begin(seq);
    REQUIRE(rec != NULL);
    uint8_t frame[CALL_REC_FRAME];
    memset(frame, 0xD5, sizeof(frame));
    for (int n = 0; n < 60; n++) {
        call_rec_tick(rec, frame);
        if (n % 10 == 9) usleep(20000);
    }
    call_rec_end(rec);
    for (int i = 0; i < 100 && call_rec_seconds(seq) == 0; i++) usleep(50000);
    REQUIRE(call_rec_seconds(seq) > 0);
    char uri[64], del[64];
    snprintf(uri, sizeof(uri), "/api/recording?seq=%u", (unsigned)seq);
    snprintf(del, sizeof(del), "/api/recording/delete?seq=%u", (unsigned)seq);
    REQUIRE(call(port, "GET", "/api/calls", "", NULL) == 200);
    REQUIRE(strstr(body_of(), "0301234560") != NULL);
    REQUIRE(call(port, "GET", uri, "", NULL) == 200);
    REQUIRE(call(port, "POST", del, "", "") == 401);
    REQUIRE(call(port, "POST", "/api/calls/clear", "", "") == 401);
    REQUIRE(call_rec_seconds(seq) > 0);
    REQUIRE(call(port, "GET", uri, k_remote[0], NULL) == 403);
    // Actions allowed: the recording goes, then the list.
    set_level(NULL, "settings", "0");
    REQUIRE(call(port, "POST", del, "", "") == 200);
    REQUIRE(call_rec_seconds(seq) == 0);
    REQUIRE(call(port, "POST", "/api/calls/clear", "", "") == 200);
    REQUIRE(call(port, "GET", "/api/calls", "", NULL) == 200);
    REQUIRE(strstr(body_of(), "\"total\":0") != NULL);

    // The reduced status: exactly the allowed fields, with a failed API call
    // on record so that the optional ones are there.
    REQUIRE(call(port, "GET", "/api/status", COOKIE, NULL) == 200);
    REQUIRE(strstr(s_resp, "SECRET") != NULL && strstr(s_resp, "reset_nonce") != NULL);
    api_failure_t failure = { .kind = API_FAIL_HTTP, .http_status = 500, .detail = "HTTP 500",
                              .call = "test" };
    stats_record_api_result(NULL, &failure);
    cJSON *root = get_status(port, "");
    REQUIRE(check_fields(root, "") == COUNT(k_guest_fields));
    REQUIRE(strstr(s_resp, "SECRET") == NULL);
    REQUIRE(strstr(s_resp, OWNER) == NULL);
    REQUIRE(strstr(s_resp, config_device_id()) == NULL);
    const cJSON *auth = cJSON_GetObjectItem(root, "auth");
    REQUIRE(cJSON_IsFalse(cJSON_GetObjectItem(auth, "logged_in")));
    REQUIRE(strcmp(cJSON_GetObjectItem(auth, "level")->valuestring, "settings") == 0);
    cJSON_Delete(root);

    // Setup incomplete: the login instead of a start page.
    config_update_t no_token = { .phoneblock_token = "" };
    REQUIRE(config_update(&no_token) == PB_KV_OK);
    REQUIRE(call(port, "GET", "/api/status", "", NULL) == 401);
    REQUIRE(strstr(s_resp, "login_required") != NULL);
    REQUIRE(call(port, "GET", "/api/status", COOKIE, NULL) == 200);
    config_update_t token = { .phoneblock_token = "SECRET-token" };
    REQUIRE(config_update(&token) == PB_KV_OK);

    // Phone book: without a session the dongle asks for none and takes none.
    REQUIRE(call(port, "POST", "/api/phonebook/add", "", "number=0301234560&name=Jane") == 409);
    REQUIRE(strstr(s_resp, "no_phonebook") != NULL);
    config_update_t book = { .fritzbox_phonebook = "2", .fritzbox_phonebook_name = "Family" };
    REQUIRE(config_update(&book) == PB_KV_OK);
    static const char *const picks[] = {
        "number=0301234560&name=Jane&phonebook_id=1&phonebook_name=Other",
        "phonebook_id=1&number=0301234560&name=Jane",
        "number=0301234560&name=Jane&phonebook_id=",
    };
    for (int i = 0; i < COUNT(picks); i++) {
        REQUIRE(call(port, "POST", "/api/phonebook/add", "", picks[i]) == 401);
        REQUIRE(strstr(s_resp, "login_required") != NULL);
        REQUIRE(strcmp(config_fritzbox_phonebook(), "2") == 0);
        REQUIRE(strcmp(config_fritzbox_phonebook_name(), "Family") == 0);
        REQUIRE(strcmp(stored("fb_pb_id"), "2") == 0);
    }
    REQUIRE(call(port, "GET", "/api/phonebook/search?q=a&phonebook_id=1", "", NULL) == 401);
    REQUIRE(strstr(s_resp, "login_required") != NULL);
    // The chosen book passes, and with the session the pick does, too (and
    // fails at the unreachable box).
    REQUIRE(call(port, "GET", "/api/phonebook/search?q=a", "", NULL) == 502);
    REQUIRE(call(port, "GET", "/api/phonebook/search?q=a&phonebook_id=1", COOKIE, NULL) == 502);
    REQUIRE(call(port, "POST", "/api/phonebook/add", COOKIE, picks[0]) == 502);

    // Switching between the levels: with the session only, checked values.
    REQUIRE(call(port, "POST", "/api/config", COOKIE, "auth_level=all") == 200);
    REQUIRE(level_is(port, "all", false));
    REQUIRE(call(port, "POST", "/api/config", "", "auth_level=settings") == 401);
    REQUIRE(level_is(port, "all", false));
    REQUIRE(call(port, "POST", "/api/config", COOKIE, "auth_level=settings") == 200);
    REQUIRE(level_is(port, "settings", false));
    REQUIRE(call(port, "POST", "/api/config", COOKIE, "auth_readonly=1") == 200);
    REQUIRE(level_is(port, "settings", true));
    REQUIRE(call(port, "POST", "/api/config", "", "auth_readonly=0") == 401);
    REQUIRE(level_is(port, "settings", true));
    static const char *const bad[] = { "auth_level=", "auth_level=off", "auth_level=settingsx" };
    for (int i = 0; i < COUNT(bad); i++) {
        REQUIRE(call(port, "POST", "/api/config", COOKIE, bad[i]) == 400);
        REQUIRE(level_is(port, "settings", true));
    }
    // An older firmware reads this key only, and protects everything.
    REQUIRE(strcmp(stored("auth_enabled"), "1") == 0);

    // After a reboot: no level yet (an update with protection on), unknown
    // and unreadable levels protect everything; a broken flag is read-only.
    static const char *const levels[] = { NULL, "", "bogus", "SETTINGS", "settings ",
                                          "settings-and-a-value-too-long-to-be-read" };
    for (int i = 0; i < COUNT(levels); i++) {
        boot_with(levels[i], "0");
        REQUIRE(level_is(port, "all", false));
        REQUIRE(call(port, "GET", "/api/status", "", NULL) == 401);
        REQUIRE(call(port, "GET", "/api/calls", "", NULL) == 401);
    }
    boot_with("settings", "0");
    REQUIRE(level_is(port, "settings", false));
    static const char *const flags[] = { "1", NULL, "", "x", "too-long" };
    for (int i = 0; i < COUNT(flags); i++) {
        boot_with("settings", flags[i]);
        REQUIRE(level_is(port, "settings", true));
        REQUIRE(call(port, "POST", "/api/calls/clear", "", "") == 401);
    }

    // Switching off forgets the level, so the next activation starts afresh.
    REQUIRE(call(port, "POST", "/auth/disable", "", "") == 401);
    REQUIRE(call(port, "POST", "/auth/disable", COOKIE, "") == 200);
    REQUIRE(level_is(port, "off", false));
    REQUIRE(stored("auth_level")[0] == '\0');
    REQUIRE(stored("auth_readonly")[0] == '\0');

    // Switching on goes through the sign-in and stores the level asked for.
    sign_in_start(port, "?activate=1&level=settings", state);
    REQUIRE(!config_auth_enabled());
    REQUIRE(sign_in_finish(port, state, OWNER));
    REQUIRE(config_auth_settings_only() && !config_auth_start_readonly());
    REQUIRE(strcmp(config_auth_user(), OWNER) == 0);
    // Once on, no other account takes over and nobody changes the level by
    // activating again.
    sign_in_start(port, "?activate=1", state);
    REQUIRE(!sign_in_finish(port, state, "mallory@example.org"));
    REQUIRE(strstr(s_resp, "login_error=mismatch") != NULL);
    REQUIRE(strcmp(config_auth_user(), OWNER) == 0);
    REQUIRE(config_auth_settings_only());
    sign_in_start(port, "?activate=1", state);
    REQUIRE(sign_in_finish(port, state, OWNER));
    REQUIRE(config_auth_settings_only());
    // Started while it was off, finished after the owner switched it on.
    set_level("0", "", "");
    sign_in_start(port, "?activate=1&level=settings", state);
    set_level("1", "", "0");
    REQUIRE(!sign_in_finish(port, state, "mallory@example.org"));
    REQUIRE(config_auth_enabled() && !config_auth_settings_only());
    // The default is "Everything", whatever was stored before.
    set_level("0", "settings", "0");
    sign_in_start(port, "?activate=1", state);
    REQUIRE(sign_in_finish(port, state, OWNER));
    REQUIRE(config_auth_enabled() && !config_auth_settings_only());
}

int main(void)
{
    char config_path[256];
    use_temp_config(config_path, sizeof(config_path));
    stats_setup();
    config_load();
    log_capture_start();

    web_configure_listener(0, "127.0.0.1");
    web_start();
    uint16_t port = web_listening_port();
    REQUIRE(port != 0);

    char response[8192];
    static const char internet[] = "X-Forwarded-For: 203.0.113.7\r\n";

    config_update_t off = { .auth_enabled = "0" };
    REQUIRE(config_update(&off) == 0);

    // A local client is served.
    request(port, "", response, sizeof(response));
    REQUIRE(strstr(response, "200 OK") != NULL);
    // Behind Home Assistant ingress the rightmost entry is HA core: local.
    request(port, "X-Ingress-Path: /api/hassio_ingress/abc\r\n"
                  "X-Forwarded-For: 203.0.113.7, 172.30.32.1\r\n",
            response, sizeof(response));
    REQUIRE(strstr(response, "200 OK") != NULL);
    REQUIRE(reports() == 0);

    // Refused, but not provably from the internet: no report, whether access
    // protection is on or off.
    static const char *const unknown[] = {
        "X-Forwarded-For: garbage\r\n", "Forwarded: for=_hidden\r\n",
        "X-Forwarded-For: 100.64.0.1\r\n",
    };
    config_update_t on = { .auth_enabled = "1" };
    for (int i = 0; i < 2 * COUNT(unknown); i++) {
        if (i == COUNT(unknown)) REQUIRE(config_update(&on) == 0);
        request(port, unknown[i % COUNT(unknown)], response, sizeof(response));
        REQUIRE(strstr(response, "403 Forbidden") != NULL);
        REQUIRE(reports() == 0);
    }

    // A client from the internet is refused and reported, also with access
    // protection on (#896); once a day only, over all levels.
    request(port, internet, response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    REQUIRE(reports() == 1);
    request(port, internet, response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    REQUIRE(config_update(&off) == 0);
    request(port, internet, response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    request(port, "Forwarded: for=203.0.113.8\r\n", response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    REQUIRE(reports() == 1);

    char calls_dir[256], calls_path[300], rec_dir[300];
    use_temp_calls(calls_dir, sizeof(calls_dir), calls_path, sizeof(calls_path));
    snprintf(rec_dir, sizeof(rec_dir), "%s/rec", calls_dir);
    REQUIRE(call_rec_init(rec_dir));
    config_update_t rec_on = { .rec_enabled = "1" };
    REQUIRE(config_update(&rec_on) == 0);
    check_levels(port);

    unlink(calls_path);
    rmdir(rec_dir);
    rmdir(calls_dir);
    unlink(config_path);
    printf("test_web_exposure_linux: all checks passed\n");
    return 0;
}
