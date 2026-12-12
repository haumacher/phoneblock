#define _POSIX_C_SOURCE 200809L

// Host tests for the subscribed address book (#765) through the real
// blocklist_sync.c / carddav_sync.c / storage.c (hostfs) / config.c, with a
// fake HTTP stream in place of the network:
//
//  * the request: REPORT, Depth: 1, the addressbook-query body, Basic auth
//    only with a user;
//  * the lookup order: personal list (whitelist wins) → address book →
//    community list, the source of every hit, ranges with '*', and the
//    address book alone while the local cache is off;
//  * every failure — wrong password, wrong URL, no connection, an answer cut
//    off mid-stream or ending early, an HTML page — keeps the previous list,
//    leaves no temp file and logs exactly one WARN;
//  * an empty address book, one over the limit, national numbers in another
//    country, a cleared URL.
//  * the discovery from the URL typed to the address book (PhoneBlock,
//    Nextcloud with the choice of two, Radicale), its failures (none found,
//    401, redirects elsewhere or in a loop), the rediscovery after a fetch
//    failing with 501 — once — and a settings change during a run.
//
// All numbers are fictitious.

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "blocklist_sync.h"
#include "carddav_sync.h"
#include "config.h"
#include "linux_test_util.h"
#include "platform.h"
#include "strbuf.h"

static int g_tests, g_failures;

#define CHECK(cond, ...) do {                                  \
    g_tests++;                                                 \
    if (!(cond)) {                                             \
        g_failures++;                                          \
        fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);   \
        fprintf(stderr, __VA_ARGS__);                          \
        fprintf(stderr, "\n");                                 \
    }                                                          \
} while (0)

// --- Stubs of what the sync touches besides the tested modules ---------------

bool scheduler_request_blocklist_sync(void) { return true; }
void heap_guard_note(const char *what) { (void)what; }
const char *http_util_user_agent(void) { return "PhoneBlock-Dongle/test"; }
int64_t time_sync_now_epoch(void) { return 1765486800; }

int pb_base64_encode(unsigned char *dst, size_t dst_len, size_t *output_len,
                     const unsigned char *src, size_t src_len)
{
    static const char t[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t need = (src_len + 2) / 3 * 4;
    if (dst_len < need + 1) return PB_ERR_INVALID_SIZE;
    size_t o = 0;
    for (size_t i = 0; i < src_len; i += 3) {
        unsigned v = (unsigned)src[i] << 16;
        if (i + 1 < src_len) v |= (unsigned)src[i + 1] << 8;
        if (i + 2 < src_len) v |= src[i + 2];
        dst[o++] = (unsigned char)t[(v >> 18) & 63];
        dst[o++] = (unsigned char)t[(v >> 12) & 63];
        dst[o++] = i + 1 < src_len ? (unsigned char)t[(v >> 6) & 63] : '=';
        dst[o++] = i + 2 < src_len ? (unsigned char)t[v & 63] : '=';
    }
    dst[o] = '\0';
    *output_len = o;
    return PB_OK;
}

// --- Fake HTTP stream --------------------------------------------------------

// A route answers requests of one method (and Depth, if given) to one URL;
// every other request gets the default answer (answer()).
typedef struct {
    const char *method;
    const char *url;
    const char *depth;      // NULL: any
    int         status;
    const char *body;
    const char *location;   // of a redirect
} route_t;

static route_t g_routes[24];
static int g_nroutes;

static void route(const char *method, const char *url, const char *depth, int status,
                  const char *body, const char *location)
{
    REQUIRE(g_nroutes < (int)(sizeof(g_routes) / sizeof(g_routes[0])));
    g_routes[g_nroutes++] = (route_t){ method, url, depth, status, body ? body : "", location };
}

static void routes_clear(void) { g_nroutes = 0; }

// Called once when a request to `hook_url` arrives (a settings change while
// the run is under way).
static const char *g_hook_url;
static void (*g_hook)(void);

static struct {
    int         open_rc;        // pb_http_stream_open_flags() result
    int         status;         // HTTP status of the answer
    const char *body;           // answer body
    size_t      body_len;
    long        fail_at;        // read fails once this many bytes are out, -1: never
    int64_t     content_length; // announced, 0: chunked
    // Seen in the last request.
    char        method[16];
    char        url[CONFIG_CARDDAV_URL_CAP];
    char        depth[8];
    char        auth[128];
    char        content_type[64];
    char        request[512];
    unsigned    flags;
    int         opens;
    // All requests of the current run: "METHOD depth URL\n".
    char        log[4096];
    strbuf_t    log_sb;
} fake;

struct pb_http_stream {
    size_t      pos;
    const char *body;
    size_t      len;
    long        fail_at;
    const char *location;
};
static struct pb_http_stream s_stream;

int pb_http_stream_open_flags(const char *method, const char *url,
                              const pb_http_header_t *headers, size_t header_count,
                              const void *body, size_t body_len,
                              uint32_t timeout_ms, unsigned flags,
                              pb_http_stream_t **stream,
                              int *http_status, int64_t *content_length)
{
    (void)timeout_ms;
    fake.opens++;
    fake.flags = flags;
    snprintf(fake.method, sizeof(fake.method), "%s", method);
    snprintf(fake.url, sizeof(fake.url), "%s", url);
    fake.depth[0] = fake.auth[0] = fake.content_type[0] = '\0';
    for (size_t i = 0; i < header_count; i++) {
        if (!headers[i].value) continue;
        if (strcmp(headers[i].name, "Depth") == 0)
            snprintf(fake.depth, sizeof(fake.depth), "%s", headers[i].value);
        else if (strcmp(headers[i].name, "Authorization") == 0)
            snprintf(fake.auth, sizeof(fake.auth), "%s", headers[i].value);
        else if (strcmp(headers[i].name, "Content-Type") == 0)
            snprintf(fake.content_type, sizeof(fake.content_type), "%s", headers[i].value);
    }
    snprintf(fake.request, sizeof(fake.request), "%.*s", (int)body_len, (const char *)body);
    sb_appendf(&fake.log_sb, "%s %s %s\n", method, fake.depth, url);
    if (g_hook && g_hook_url && strcmp(url, g_hook_url) == 0) {
        void (*hook)(void) = g_hook;
        g_hook = NULL;
        hook();
    }
    *stream = NULL;
    *http_status = 0;
    *content_length = 0;
    if (fake.open_rc != PB_HTTP_OK) return fake.open_rc;
    memset(&s_stream, 0, sizeof(s_stream));
    s_stream.body = fake.body;
    s_stream.len = fake.body_len;
    s_stream.fail_at = fake.fail_at;
    *http_status = fake.status;
    *content_length = fake.content_length;
    for (int i = 0; i < g_nroutes; i++) {
        const route_t *r = &g_routes[i];
        if (strcmp(r->method, method) == 0 && strcmp(r->url, url) == 0
                && (!r->depth || strcmp(r->depth, fake.depth) == 0)) {
            s_stream.body = r->body;
            s_stream.len = strlen(r->body);
            s_stream.fail_at = -1;
            s_stream.location = r->location;
            *http_status = r->status;
            *content_length = 0;
            break;
        }
    }
    *stream = &s_stream;
    return PB_HTTP_OK;
}

int pb_http_stream_open_ex(const char *method, const char *url,
                           const pb_http_header_t *headers, size_t header_count,
                           const void *body, size_t body_len,
                           uint32_t timeout_ms, pb_http_stream_t **stream,
                           int *http_status, int64_t *content_length)
{
    return pb_http_stream_open_flags(method, url, headers, header_count, body, body_len,
                                     timeout_ms, 0, stream, http_status, content_length);
}

// As curl's CURLINFO_REDIRECT_URL: resolved against the request URL.
bool pb_http_stream_location(pb_http_stream_t *stream, char *out, size_t cap)
{
    if (!stream->location) return false;
    if (stream->location[0] == '/') {
        const char *p = strstr(fake.url, "://");
        p = p ? strchr(p + 3, '/') : NULL;
        int origin = p ? (int)(p - fake.url) : (int)strlen(fake.url);
        snprintf(out, cap, "%.*s%s", origin, fake.url, stream->location);
    } else {
        snprintf(out, cap, "%s", stream->location);
    }
    return true;
}

int pb_http_stream_read(pb_http_stream_t *stream, void *buffer, size_t capacity)
{
    if (stream->fail_at >= 0 && stream->pos >= (size_t)stream->fail_at) return -1;
    size_t left = stream->len - stream->pos;
    // Odd chunk sizes, so element boundaries fall anywhere.
    size_t n = left < capacity ? left : capacity;
    if (n > 333) n = 333;
    if (stream->fail_at >= 0 && stream->pos + n > (size_t)stream->fail_at)
        n = (size_t)stream->fail_at - stream->pos;
    memcpy(buffer, stream->body + stream->pos, n);
    stream->pos += n;
    return (int)n;
}

void pb_http_stream_close(pb_http_stream_t *stream) { (void)stream; }

// The PhoneBlock lists' download (never reached: no token configured).
int pb_http_stream_open(const char *url, const pb_http_header_t *headers,
                        size_t header_count, uint32_t timeout_ms,
                        pb_http_stream_t **stream, int *http_status,
                        int64_t *content_length)
{
    return pb_http_stream_open_ex("GET", url, headers, header_count, NULL, 0,
                                  timeout_ms, stream, http_status, content_length);
}

const char *pb_http_err_name(int result)
{
    return result == PB_HTTP_OK ? "OK" : "Couldn't connect to server";
}

static void answer(int status, const char *body)
{
    fake.open_rc = PB_HTTP_OK;
    fake.status = status;
    fake.body = body;
    fake.body_len = strlen(body);
    fake.fail_at = -1;
    fake.content_length = 0;
}

// --- WARN counter --------------------------------------------------------------

static int g_warns;
static char g_last_warn[256];

static void sink(char level, const char *tag, const char *fmt, va_list args)
{
    (void)tag;
    if (level != 'W' && level != 'E') return;
    g_warns++;
    vsnprintf(g_last_warn, sizeof(g_last_warn), fmt, args);
}

// --- Fixtures --------------------------------------------------------------------

static const char BOOK[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<multistatus xmlns=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:carddav\">"
    "<response><href>/contacts/addresses/alice/+49301</href><propstat><prop>"
    "<c:address-data>BEGIN:VCARD\nVERSION:3.0\nUID:+49301\n"
    "TEL;TYPE=WORK:+493011000\nTEL;TYPE=WORK:+493011001\n"
    "TEL;TYPE=WORK:030 1234567\nTEL;TYPE=WORK:+4930888*\nTEL:12345\nEND:VCARD"
    "</c:address-data></prop><status>HTTP/1.1 200 OK</status></propstat></response>"
    "</multistatus>";

static const char EMPTY_BOOK[] =
    "<multistatus xmlns=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:carddav\"></multistatus>";

static const char OTHER_BOOK[] =
    "<d:multistatus xmlns:d=\"DAV:\" xmlns:card=\"urn:ietf:params:xml:ns:carddav\">"
    "<d:response><d:propstat><d:prop><card:address-data>BEGIN:VCARD&#13;\n"
    "TEL:+4930555000&#13;\nEND:VCARD&#13;\n</card:address-data>"
    "</d:prop></d:propstat></d:response></d:multistatus>";

// --- PhoneBlock binary blocklist files (blocklist_lookup.h) ---------------------

static uint64_t key_of(const char *digits)
{
    return blocklist_key(digits);
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

// A list with exact entries only: "+" black, "-" white, e.g. "+493011000".
static void write_pbbl(const char *path, const char *const *entries)
{
    uint64_t recs[16];
    int n = 0;
    for (; entries[n]; n++) {
        recs[n] = (key_of(entries[n] + 1) << 8) | (entries[n][0] == '+' ? 1u : 0u);
    }
    qsort(recs, (size_t)n, sizeof(recs[0]), cmp_u64);
    FILE *f = fopen(path, "wb");
    REQUIRE(f);
    uint8_t hdr[16] = { 'P', 'B', 'B', 'L', 1, 0, 0, 0 };
    hdr[8] = (uint8_t)n;
    fwrite(hdr, 1, sizeof(hdr), f);
    for (int i = 0; i < n; i++) {
        uint8_t b[8];
        for (int j = 0; j < 8; j++) b[j] = (uint8_t)(recs[i] >> (8 * j));
        fwrite(b, 1, sizeof(b), f);
    }
    fclose(f);
}

// --- Helpers ----------------------------------------------------------------------

static char g_dir[256];

// As web.c's settings save: URL or user changed → discover anew.
static void set_book(const char *url, const char *user, const char *pass)
{
    bool target = (url && strcmp(url, config_carddav_url()) != 0)
               || (user && strcmp(user, config_carddav_user()) != 0);
    config_update_t u;
    memset(&u, 0, sizeof(u));
    u.carddav_url = url;
    u.carddav_user = user;
    u.carddav_pass = pass;
    REQUIRE(config_update(&u) == PB_KV_OK);
    carddav_sync_settings_changed(target);
}

// A PROPFIND answer for one resource: `type` inside <resourcetype>, `more`
// further properties. Kept in a pool, the routes point into it.
static const char *propfind_answer(const char *href, const char *type, const char *more)
{
    static char pool[16][1024];
    static int next;
    char *buf = pool[next++ % 16];
    strbuf_t sb = sb_init(buf, sizeof(pool[0]));
    sb_appendf(&sb, "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\" "
               "xmlns:card=\"urn:ietf:params:xml:ns:carddav\"><d:response>"
               "<d:href>%s</d:href><d:propstat><d:prop><d:resourcetype>%s</d:resourcetype>%s"
               "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>"
               "</d:multistatus>", href, type, more);
    REQUIRE(!sb.truncated);
    return buf;
}

// `url` is an address book named `name`.
static void book_at(const char *url, const char *name)
{
    char more[128];
    snprintf(more, sizeof(more), "<d:displayname>%s</d:displayname>", name);
    route("PROPFIND", url, "0", 207,
          propfind_answer(url, "<d:collection/><card:addressbook/>", more), NULL);
}

static int count_requests(const char *what)
{
    int n = 0;
    for (const char *p = fake.log; (p = strstr(p, what)); p++) n++;
    return n;
}

static void set_cache(bool on, const char *dial_prefix)
{
    config_update_t u;
    memset(&u, 0, sizeof(u));
    u.blocklist_enabled = on ? "1" : "0";
    u.dial_prefix = dial_prefix;
    REQUIRE(config_update(&u) == PB_KV_OK);
}

static blocklist_verdict_t check(const char *digits, bool pb_lists,
                                 blocklist_source_t *src, bool *wildcard)
{
    return blocklist_sync_check_ex(digits, pb_lists, true, wildcard, src);
}

static bool exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

static carddav_sync_status_t status(void)
{
    carddav_sync_status_t st;
    carddav_sync_snapshot(&st);
    return st;
}

static void run(void)
{
    g_warns = 0;
    fake.log_sb = sb_init(fake.log, sizeof(fake.log));
    blocklist_sync_run();
}

// --- Tests ------------------------------------------------------------------------

static void test_request_and_order(void)
{
    set_cache(true, "+49");
    set_book("https://dav.example.org/addressbooks/alice/spam/", "alice", "s3cret");
    book_at("https://dav.example.org/addressbooks/alice/spam/", "Spam");
    answer(207, BOOK);
    run();
    CHECK(strcmp(fake.log, "PROPFIND 0 https://dav.example.org/addressbooks/alice/spam/\n"
                 "REPORT 1 https://dav.example.org/addressbooks/alice/spam/\n") == 0,
          "URL is the address book: one PROPFIND, then the REPORT:\n%s", fake.log);
    CHECK(strcmp(config_carddav_book(), "https://dav.example.org/addressbooks/alice/spam/") == 0
          && strcmp(config_carddav_book_name(), "Spam") == 0,
          "address book stored: '%s' '%s'", config_carddav_book(), config_carddav_book_name());
    // The next daily run fetches without discovery.
    run();
    CHECK(count_requests("PROPFIND") == 0 && count_requests("REPORT") == 1,
          "daily run: REPORT only:\n%s", fake.log);

    CHECK(strcmp(fake.method, "REPORT") == 0 && strcmp(fake.depth, "1") == 0,
          "REPORT with Depth 1 (got %s, depth '%s')", fake.method, fake.depth);
    CHECK(strcmp(fake.url, "https://dav.example.org/addressbooks/alice/spam/") == 0,
          "request goes to the configured URL");
    CHECK(strcmp(fake.auth, "Basic YWxpY2U6czNjcmV0") == 0, "Basic auth (got '%s')", fake.auth);
    CHECK(strstr(fake.content_type, "application/xml") != NULL, "XML content type");
    CHECK(strstr(fake.request, "addressbook-query") && strstr(fake.request, "name=\"TEL\""),
          "addressbook-query asking for TEL");

    carddav_sync_status_t st = status();
    CHECK(st.last_ok && st.have_list && st.count == 4 && st.info.count == 4
          && st.info.skipped == 1 && st.fetched == 1765486800 && st.last_http == 207
          && g_warns == 0,
          "fetched: ok %d count %u skipped %u http %d warns %d", st.last_ok,
          (unsigned)st.count, (unsigned)st.info.skipped, st.last_http, g_warns);
    CHECK(!exists(CARDDAV_LIST_PATH ".tmp") && !exists(CARDDAV_LIST_PATH ".runs"),
          "no temp or run file left");
    // A regular binary blocklist: 3 exact entries, 1 range of length 7.
    blocklist_t *bl = blocklist_open(CARDDAV_LIST_PATH);
    CHECK(bl && blocklist_size(bl) == 4, "list file is a PBBL file with 4 entries");
    blocklist_close(bl);

    // The PhoneBlock lists next to it: a personal whitelist entry for an
    // address book number, a personal blacklist entry, community entries.
    static const char *const personal[] = { "-493011001", "+49309990001", NULL };
    static const char *const community[] = { "+493011000", "+49309990002", "-493012", NULL };
    write_pbbl(BLOCKLIST_PERSONAL_PATH, personal);
    write_pbbl(BLOCKLIST_COMMUNITY_PATH, community);

    blocklist_source_t src;
    bool wc;
    CHECK(check("493011000", true, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_CARDDAV && !wc,
          "in address book and community list: the address book answers (src %d)", src);
    CHECK(check("493011001", true, &src, &wc) == BLOCKLIST_LEGIT && src == BL_SRC_PERSONAL,
          "personal whitelist beats the address book (src %d)", src);
    CHECK(check("49309990001", true, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_PERSONAL,
          "personal blacklist");
    CHECK(check("49309990002", true, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_COMMUNITY,
          "community list after the address book");
    CHECK(check("49301234567", true, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_CARDDAV && !wc,
          "national number of the address book");
    CHECK(check("493088877", true, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_CARDDAV && wc,
          "range of the address book");
    CHECK(check("493077777", true, &src, &wc) == BLOCKLIST_UNKNOWN && src == BL_SRC_NONE && !wc,
          "in no list");

    // Local cache off: only the address book.
    CHECK(check("493011001", false, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_CARDDAV,
          "cache off: the address book still blocks");
    CHECK(check("49309990002", false, &src, &wc) == BLOCKLIST_UNKNOWN,
          "cache off: no community hit");
    // The PhoneBlock-only check never consults the address book.
    CHECK(blocklist_sync_check("49301234567", true) == BLOCKLIST_UNKNOWN,
          "blocklist_sync_check(): PhoneBlock lists only");

    // No user: no Authorization header.
    set_book(NULL, "", NULL);
    run();
    CHECK(fake.auth[0] == '\0', "no user, no Authorization (got '%s')", fake.auth);
    set_book(NULL, "alice", NULL);
}

// Every failure keeps the list of the last success.
static void expect_kept(const char *what, int http)
{
    carddav_sync_status_t st = status();
    blocklist_source_t src;
    bool wc;
    CHECK(!st.last_ok && st.have_list && st.count == 4 && st.last_http == http
          && st.last_error[0] && g_warns == 1 && !exists(CARDDAV_LIST_PATH ".tmp")
          && !exists(CARDDAV_LIST_PATH ".runs")
          && check("493011000", true, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_CARDDAV,
          "%s: ok %d have %d count %u http %d error '%s' warns %d", what, st.last_ok,
          st.have_list, (unsigned)st.count, st.last_http, st.last_error, g_warns);
    CHECK(strstr(g_last_warn, "s3cret") == NULL && strstr(g_last_warn, "dav.example.org") == NULL,
          "%s: no password or URL in the WARN: %s", what, g_last_warn);
}

static void test_failures_keep_list(void)
{
    answer(401, "<html>Unauthorized</html>");
    run();
    expect_kept("wrong password", 401);

    answer(404, "Not Found");
    run();
    expect_kept("wrong URL", 404);

    answer(207, BOOK);
    fake.open_rc = 7;   // a transport error
    run();
    expect_kept("no connection", 0);

    answer(207, BOOK);
    fake.fail_at = (long)strlen(BOOK) / 2;
    run();
    expect_kept("read error mid-stream", 207);

    // The connection ended cleanly, but before the end of the answer.
    static char cut[sizeof(BOOK)];
    memcpy(cut, BOOK, sizeof(BOOK));
    cut[strlen(BOOK) - 20] = '\0';
    answer(207, cut);
    run();
    expect_kept("answer ends early", 207);

    // Content-Length announced but fewer bytes arrive.
    answer(207, BOOK);
    fake.content_length = (int64_t)strlen(BOOK) + 100;
    run();
    expect_kept("short body", 207);

    answer(200, "<!DOCTYPE html><html><body>Login</body></html>");
    run();
    expect_kept("HTML page instead of CardDAV", 200);

    // The status line reads it for the user.
    carddav_sync_status_t st = status();
    CHECK(strstr(st.last_error, "multistatus") != NULL, "error names it: %s", st.last_error);
}

static void test_limit_and_empty(void)
{
    // More numbers than the limit.
    size_t cap = 64 + (size_t)(CARDDAV_LIST_MAX + 100) * 40;
    char *big = malloc(cap);
    strbuf_t sb = sb_init(big, cap);
    sb_appendf(&sb, "<multistatus xmlns=\"DAV:\"><response><propstat><prop>"
               "<address-data xmlns=\"urn:ietf:params:xml:ns:carddav\">BEGIN:VCARD\n");
    for (int i = 0; i < CARDDAV_LIST_MAX + 100; i++)
        sb_appendf(&sb, "TEL:+4930%07d\n", i);
    sb_appendf(&sb, "END:VCARD\n</address-data></prop></propstat></response></multistatus>");
    REQUIRE(!sb.truncated);
    answer(207, big);
    run();
    carddav_sync_status_t st = status();
    CHECK(st.last_ok && st.count == CARDDAV_LIST_MAX && st.info.count == CARDDAV_LIST_MAX
          && st.info.seen == CARDDAV_LIST_MAX + 100 && st.info.dropped == 100
          && g_warns == 1 && !exists(CARDDAV_LIST_PATH ".runs"),
          "over the limit: count %u seen %u dropped %u warns %d", (unsigned)st.count,
          (unsigned)st.info.seen, (unsigned)st.info.dropped, g_warns);
    blocklist_source_t lsrc;
    bool lwc;
    CHECK(check("49300000000", false, &lsrc, &lwc) == BLOCKLIST_SPAM
          && check("49300007999", false, &lsrc, &lwc) == BLOCKLIST_SPAM
          && check("49300008000", false, &lsrc, &lwc) == BLOCKLIST_UNKNOWN,
          "first and last kept entries hit, the first dropped one misses");

    // Cut off mid-stream after several runs were written: no run file, the
    // previous (8000-entry) list intact.
    answer(207, big);
    fake.fail_at = (long)(fake.body_len * 3 / 4);
    run();
    st = status();
    CHECK(!st.last_ok && st.count == CARDDAV_LIST_MAX && g_warns == 1
          && !exists(CARDDAV_LIST_PATH ".runs") && !exists(CARDDAV_LIST_PATH ".tmp")
          && check("49300007999", false, &lsrc, &lwc) == BLOCKLIST_SPAM,
          "abort after runs: no run file, old list kept (count %u)", (unsigned)st.count);
    free(big);
    fake.body = NULL;

    answer(207, EMPTY_BOOK);
    run();
    st = status();
    blocklist_source_t src;
    bool wc;
    CHECK(st.last_ok && st.have_list && st.count == 0 && g_warns == 0
          && check("493011000", false, &src, &wc) == BLOCKLIST_UNKNOWN,
          "empty address book: valid, 0 entries, no hit");
}

static void test_other_country(void)
{
    // Austria: national numbers get +43.
    set_cache(true, "+43");
    static const char at[] =
        "<multistatus xmlns=\"DAV:\"><response><propstat><prop>"
        "<address-data xmlns=\"urn:ietf:params:xml:ns:carddav\">BEGIN:VCARD\n"
        "TEL:01 2345678\nTEL:0049 30 1234567\nEND:VCARD\n</address-data>"
        "</prop></propstat></response></multistatus>";
    answer(207, at);
    run();
    blocklist_source_t src;
    bool wc;
    CHECK(check("4312345678", false, &src, &wc) == BLOCKLIST_SPAM, "Austrian national number");
    CHECK(check("49301234567", false, &src, &wc) == BLOCKLIST_SPAM, "international form");
    set_cache(true, "+49");
}

static void test_changes(void)
{
    // A changed address book replaces the list completely.
    answer(207, OTHER_BOOK);
    run();
    blocklist_source_t src;
    bool wc;
    CHECK(check("4930555000", false, &src, &wc) == BLOCKLIST_SPAM
          && check("493011000", false, &src, &wc) == BLOCKLIST_UNKNOWN,
          "new address book replaces the old list");

    // Cleared URL: off, the list goes with the next run, at the latest.
    set_book("", NULL, NULL);
    CHECK(check("4930555000", false, &src, &wc) == BLOCKLIST_UNKNOWN,
          "cleared URL: no lookup");
    int opens = fake.opens;
    run();
    CHECK(!exists(CARDDAV_LIST_PATH) && fake.opens == opens && !status().have_list,
          "cleared URL: list removed, nothing requested");

    // Factory reset path.
    set_book("http://192.168.178.10:5232/alice/spam/", "alice", "s3cret");
    book_at("http://192.168.178.10:5232/alice/spam/", "spam");
    answer(207, OTHER_BOOK);
    run();
    CHECK(exists(CARDDAV_LIST_PATH), "plain http URL fetched");
    carddav_sync_clear();
    CHECK(!exists(CARDDAV_LIST_PATH) && !status().have_list && !status().ever_ran,
          "clear removes the list and the status");
}

// --- Discovery -------------------------------------------------------------------

static const char *g_book_names[CARDDAV_BOOKS_MAX];
static char g_book_list[1024];

static void list_book(const carddav_book_t *b, void *ctx)
{
    strbuf_t *sb = ctx;
    sb_appendf(sb, "%s=%s\n", b->name, b->url);
}

static const char *books(void)
{
    strbuf_t sb = sb_init(g_book_list, sizeof(g_book_list));
    carddav_sync_each_book(list_book, &sb);
    return g_book_list;
}

// PhoneBlock (CardDavServlet): the root names the principal, the principal
// the home set, which is the address book itself; absolute hrefs carry the
// public name while the dongle talks to another host (a local test server).
static void test_discover_phoneblock(void)
{
    routes_clear();
    (void)g_book_names;
    static const char ROOT[] = "http://localhost:8080/pb-test/contacts/";
    route("PROPFIND", ROOT, "0", 207, propfind_answer(
        "https://phoneblock.net/pb-test/contacts/", "",
        "<d:current-user-principal><d:href>https://phoneblock.net/pb-test/contacts/"
        "principals/alice</d:href></d:current-user-principal>"), NULL);
    route("PROPFIND", "http://localhost:8080/pb-test/contacts/principals/alice", "0", 207,
          propfind_answer("https://phoneblock.net/pb-test/contacts/principals/alice", "",
              "<card:addressbook-home-set><d:href>https://phoneblock.net/pb-test/contacts/"
              "addresses/alice/</d:href></card:addressbook-home-set>"), NULL);
    book_at("http://localhost:8080/pb-test/contacts/addresses/alice/", "BLOCKLIST");
    // The REPORT on the root, if it came, would fail as on the server.
    route("REPORT", ROOT, NULL, 501, "addressbook-query is only supported on an address book", NULL);
    set_book(ROOT, "alice", "s3cret");
    answer(207, BOOK);
    run();
    CHECK(strcmp(fake.log,
                 "PROPFIND 0 http://localhost:8080/pb-test/contacts/\n"
                 "PROPFIND 0 http://localhost:8080/pb-test/contacts/principals/alice\n"
                 "PROPFIND 0 http://localhost:8080/pb-test/contacts/addresses/alice/\n"
                 "REPORT 1 http://localhost:8080/pb-test/contacts/addresses/alice/\n") == 0,
          "PhoneBlock: root → principal → home (the book) → REPORT:\n%s", fake.log);
    CHECK(fake.flags == 0 && strcmp(fake.auth, "Basic YWxpY2U6czNjcmV0") == 0,
          "REPORT with Basic auth");
    carddav_sync_status_t st = status();
    CHECK(st.last_ok && st.count == 4 && g_warns == 0
          && strcmp(config_carddav_url(), ROOT) == 0
          && strcmp(config_carddav_book(), "http://localhost:8080/pb-test/contacts/addresses/alice/") == 0
          && strcmp(config_carddav_book_name(), "BLOCKLIST") == 0 && st.book_count == 0,
          "PhoneBlock: fetched, URL as typed, book stored (ok %d count %u warns %d book '%s')",
          st.last_ok, (unsigned)st.count, g_warns, config_carddav_book());
}

// Nextcloud: the bare host gives nothing, its well-known URL redirects to
// the DAV root, relative hrefs from there; the home holds two address books
// and a collection that is none → the choice, nothing fetched until chosen.
static const char NC_HOME_ANSWER[] =
    "<?xml version=\"1.0\"?>\n<d:multistatus xmlns:d=\"DAV:\" "
    "xmlns:card=\"urn:ietf:params:xml:ns:carddav\">\n"
    " <d:response><d:href>/remote.php/dav/addressbooks/users/alice/</d:href>"
    "<d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype></d:prop>"
    "<d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>\n"
    " <d:response><d:href>/remote.php/dav/addressbooks/users/alice/contacts/</d:href>"
    "<d:propstat><d:prop><d:resourcetype><d:collection/><card:addressbook/></d:resourcetype>"
    "<d:displayname>Kontakte</d:displayname></d:prop>"
    "<d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>\n"
    " <d:response><d:href>/remote.php/dav/addressbooks/users/alice/spam/</d:href>"
    "<d:propstat><d:prop><d:resourcetype><d:collection/><card:addressbook/></d:resourcetype>"
    "<d:displayname>Spam</d:displayname></d:prop>"
    "<d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>\n"
    " <d:response><d:href>/remote.php/dav/addressbooks/users/alice/z-server-generated--system/</d:href>"
    "<d:propstat><d:prop><d:resourcetype><d:collection/></d:resourcetype></d:prop>"
    "<d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>\n"
    "</d:multistatus>\n";

static void nextcloud_routes(void)
{
    routes_clear();
    route("PROPFIND", "https://cloud.example.org/", NULL, 405, "<html>Method not allowed</html>", NULL);
    route("PROPFIND", "https://cloud.example.org/.well-known/carddav", NULL, 301, "",
          "/remote.php/dav/");
    route("PROPFIND", "https://cloud.example.org/remote.php/dav/", "0", 207, propfind_answer(
        "/remote.php/dav/", "<d:collection/>",
        "<d:current-user-principal><d:href>/remote.php/dav/principals/users/alice/</d:href>"
        "</d:current-user-principal>"), NULL);
    route("PROPFIND", "https://cloud.example.org/remote.php/dav/principals/users/alice/", "0", 207,
          propfind_answer("/remote.php/dav/principals/users/alice/", "<d:principal/>",
              "<card:addressbook-home-set><d:href>/remote.php/dav/addressbooks/users/alice/"
              "</d:href></card:addressbook-home-set>"), NULL);
    route("PROPFIND", "https://cloud.example.org/remote.php/dav/addressbooks/users/alice/", "0", 207,
          propfind_answer("/remote.php/dav/addressbooks/users/alice/", "<d:collection/>", ""), NULL);
    route("PROPFIND", "https://cloud.example.org/remote.php/dav/addressbooks/users/alice/", "1", 207,
          NC_HOME_ANSWER, NULL);
    route("REPORT", "https://cloud.example.org/remote.php/dav/addressbooks/users/alice/spam/", NULL,
          207, OTHER_BOOK, NULL);
}

static void test_discover_nextcloud_choice(void)
{
    nextcloud_routes();
    set_book("https://cloud.example.org/", "alice", "s3cret");
    answer(404, "Not Found");
    run();
    CHECK(strcmp(fake.log,
                 "PROPFIND 0 https://cloud.example.org/\n"
                 "PROPFIND 0 https://cloud.example.org/.well-known/carddav\n"
                 "PROPFIND 0 https://cloud.example.org/remote.php/dav/\n"
                 "PROPFIND 0 https://cloud.example.org/remote.php/dav/principals/users/alice/\n"
                 "PROPFIND 0 https://cloud.example.org/remote.php/dav/addressbooks/users/alice/\n"
                 "PROPFIND 1 https://cloud.example.org/remote.php/dav/addressbooks/users/alice/\n") == 0,
          "Nextcloud: host → well-known → redirect → principal → home → children:\n%s", fake.log);
    CHECK(fake.flags == PB_HTTP_NO_REDIRECT && strcmp(fake.auth, "Basic YWxpY2U6czNjcmV0") == 0
          && strstr(fake.request, "addressbook-home-set") && strstr(fake.request, "current-user-principal"),
          "PROPFIND: redirects by hand, Basic auth, asks for the discovery properties");
    carddav_sync_status_t st = status();
    CHECK(!st.last_ok && st.reason == CARDDAV_REASON_CHOOSE && st.book_count == 2 && g_warns == 0
          && config_carddav_book()[0] == '\0' && count_requests("REPORT") == 0,
          "two address books: the choice, no fetch, no WARN (reason %u, books %u, warns %d)",
          st.reason, st.book_count, g_warns);
    CHECK(strcmp(books(),
                 "Kontakte=https://cloud.example.org/remote.php/dav/addressbooks/users/alice/contacts/\n"
                 "Spam=https://cloud.example.org/remote.php/dav/addressbooks/users/alice/spam/\n") == 0,
          "choice lists both address books, not the system collection:\n%s", g_book_list);

    // Nothing until chosen: the next run asks again, still no REPORT.
    run();
    CHECK(count_requests("REPORT") == 0 && status().reason == CARDDAV_REASON_CHOOSE,
          "still nothing fetched before the choice");

    CHECK(!carddav_sync_choose("https://cloud.example.org/remote.php/dav/addressbooks/users/bob/x/"),
          "an address book not found is refused");
    CHECK(carddav_sync_choose("https://cloud.example.org/remote.php/dav/addressbooks/users/alice/spam/")
          && strcmp(config_carddav_book_name(), "Spam") == 0, "chosen and stored");
    run();
    st = status();
    CHECK(strcmp(fake.log, "REPORT 1 https://cloud.example.org/remote.php/dav/addressbooks/users/alice/spam/\n") == 0
          && st.last_ok && st.count == 1 && st.book_count == 2 && st.reason == CARDDAV_REASON_NONE,
          "after the choice: REPORT only, the list kept for another choice:\n%s", fake.log);
    blocklist_source_t src;
    bool wc;
    CHECK(check("4930555000", false, &src, &wc) == BLOCKLIST_SPAM && src == BL_SRC_CARDDAV,
          "the chosen address book blocks");

    // A changed user forgets book and choice.
    set_book(NULL, "bob", NULL);
    CHECK(config_carddav_book()[0] == '\0' && status().book_count == 0 && books()[0] == '\0',
          "new user: book and choice gone");
}

// Radicale: the root names the principal, which is its own home; one
// address book with a UUID name, relative hrefs.
static void test_discover_radicale(void)
{
    routes_clear();
    static const char ROOT[] = "http://192.168.178.10:5232/";
    route("PROPFIND", ROOT, "0", 207, propfind_answer("/", "<d:collection/>",
          "<d:current-user-principal><d:href>/alice/</d:href></d:current-user-principal>"), NULL);
    static const char PRINCIPAL[] =
        "<?xml version='1.0' encoding='utf-8'?>\n<multistatus xmlns=\"DAV:\" "
        "xmlns:CR=\"urn:ietf:params:xml:ns:carddav\"><response><href>/alice/</href><propstat><prop>"
        "<resourcetype><principal /><collection /></resourcetype>"
        "<current-user-principal><href>/alice/</href></current-user-principal>"
        "<CR:addressbook-home-set><href>/alice/</href></CR:addressbook-home-set>"
        "</prop><status>HTTP/1.1 200 OK</status></propstat></response></multistatus>";
    static const char HOME[] =
        "<?xml version='1.0' encoding='utf-8'?>\n<multistatus xmlns=\"DAV:\" "
        "xmlns:CR=\"urn:ietf:params:xml:ns:carddav\"><response><href>/alice/</href><propstat><prop>"
        "<resourcetype><principal /><collection /></resourcetype></prop>"
        "<status>HTTP/1.1 200 OK</status></propstat></response>"
        "<response><href>00000000-0000-4000-8000-000000000000/</href><propstat><prop>"
        "<resourcetype><CR:addressbook /><collection /></resourcetype>"
        "<displayname>Gesperrt</displayname></prop><status>HTTP/1.1 200 OK</status></propstat>"
        "</response></multistatus>";
    route("PROPFIND", "http://192.168.178.10:5232/alice/", "0", 207, PRINCIPAL, NULL);
    route("PROPFIND", "http://192.168.178.10:5232/alice/", "1", 207, HOME, NULL);
    route("REPORT", "http://192.168.178.10:5232/alice/00000000-0000-4000-8000-000000000000/", NULL,
          207, OTHER_BOOK, NULL);
    set_book(ROOT, "alice", "s3cret");
    answer(404, "Not Found");
    run();
    carddav_sync_status_t st = status();
    CHECK(st.last_ok && st.count == 1 && g_warns == 0
          && strcmp(config_carddav_book(),
                    "http://192.168.178.10:5232/alice/00000000-0000-4000-8000-000000000000/") == 0
          && strcmp(config_carddav_book_name(), "Gesperrt") == 0 && st.book_count == 0,
          "Radicale: the one address book fetched (ok %d, book '%s'):\n%s", st.last_ok,
          config_carddav_book(), fake.log);
    CHECK(count_requests("PROPFIND") == 4, "Radicale: 4 PROPFIND:\n%s", fake.log);
}

// Failures speak: no address book, wrong password, a redirect elsewhere.
static void test_discover_failures(void)
{
    // Keep a list from before, so every failure shows "previous list kept".
    test_discover_radicale();

    // A home without an address book.
    routes_clear();
    static const char URL[] = "https://dav.example.org/";
    route("PROPFIND", URL, "0", 207, propfind_answer("/", "<d:collection/>",
          "<card:addressbook-home-set><d:href>/home/alice/</d:href></card:addressbook-home-set>"), NULL);
    route("PROPFIND", "https://dav.example.org/home/alice/", NULL, 207,
          propfind_answer("/home/alice/", "<d:collection/>", ""), NULL);
    set_book(URL, "alice", "s3cret");
    answer(404, "Not Found");
    run();
    carddav_sync_status_t st = status();
    CHECK(!st.last_ok && st.reason == CARDDAV_REASON_NO_BOOK && st.have_list && st.count == 1
          && g_warns == 1 && count_requests("REPORT") == 0
          && strstr(g_last_warn, "no address book") && !strstr(g_last_warn, "dav.example.org"),
          "no address book: readable reason, one WARN, list kept (reason %u warns %d '%s')",
          st.reason, g_warns, g_last_warn);

    // A URL that answers nothing usable: the well-known URLs are tried, the
    // status of the URL itself is reported.
    routes_clear();
    set_book("https://dav.example.org/pb/contacts/", NULL, NULL);
    answer(501, "Not Implemented");
    run();
    st = status();
    CHECK(strcmp(fake.log,
                 "PROPFIND 0 https://dav.example.org/pb/contacts/\n"
                 "PROPFIND 0 https://dav.example.org/pb/contacts/.well-known/carddav\n"
                 "PROPFIND 0 https://dav.example.org/.well-known/carddav\n") == 0
          && st.reason == CARDDAV_REASON_NO_BOOK && st.last_http == 501 && g_warns == 1,
          "nothing found: well-known tried, HTTP 501 reported (http %d):\n%s", st.last_http, fake.log);

    // Wrong password: the first PROPFIND says so, nothing else is tried.
    set_book("https://dav.example.org/", NULL, "wrong");
    answer(401, "<html>Unauthorized</html>");
    run();
    st = status();
    CHECK(strcmp(fake.log, "PROPFIND 0 https://dav.example.org/\n") == 0 && st.last_http == 401
          && st.reason == CARDDAV_REASON_NONE && g_warns == 1 && !strstr(g_last_warn, "wrong"),
          "401: one request, reported as such (http %d):\n%s", st.last_http, fake.log);

    // A redirect to another host or down to http is not followed.
    routes_clear();
    route("PROPFIND", "https://dav.example.org/", NULL, 302, "", "https://login.example.net/sso");
    set_book(NULL, "alice", NULL);
    run();
    st = status();
    CHECK(count_requests("login.example.net") == 0 && !st.last_ok && st.last_http == 302
          && strstr(st.last_error, "redirect") && g_warns == 1,
          "redirect elsewhere refused: '%s'\n%s", st.last_error, fake.log);
    routes_clear();
    route("PROPFIND", "https://dav.example.org/", NULL, 301, "", "http://dav.example.org/");
    set_book(NULL, "bob", NULL);
    run();
    CHECK(count_requests("http://") == 0 && strstr(status().last_error, "redirect"),
          "https → http refused:\n%s", fake.log);

    // Redirect loop: at most 3 hops.
    routes_clear();
    route("PROPFIND", "https://dav.example.org/", NULL, 307, "", "/a/");
    route("PROPFIND", "https://dav.example.org/a/", NULL, 307, "", "/");
    set_book(NULL, "alice", NULL);
    run();
    CHECK(count_requests("PROPFIND") == 4 && strstr(status().last_error, "redirect"),
          "redirect loop ends:\n%s", fake.log);
}

// A stored address book that stops working is looked up again — once.
static void test_rediscovery(void)
{
    routes_clear();
    static const char URL[] = "https://dav.example.org/dav/";
    static const char OLD[] = "https://dav.example.org/dav/books/alice/old/";
    static const char NEW[] = "https://dav.example.org/dav/books/alice/new/";
    book_at(OLD, "old");
    set_book(OLD, "alice", "s3cret");
    answer(207, BOOK);
    run();
    REQUIRE(strcmp(config_carddav_book(), OLD) == 0);
    // The user typed the server's DAV root back then; the book moved.
    REQUIRE(config_update(&(config_update_t){ .carddav_url = URL }) == PB_KV_OK);
    routes_clear();
    route("REPORT", OLD, NULL, 501, "Not Implemented", NULL);
    route("PROPFIND", URL, "0", 207, propfind_answer("/dav/", "<d:collection/>",
          "<card:addressbook-home-set><d:href>/dav/books/alice/</d:href></card:addressbook-home-set>"),
          NULL);
    route("PROPFIND", "https://dav.example.org/dav/books/alice/", "0", 207,
          propfind_answer("/dav/books/alice/", "<d:collection/>", ""), NULL);
    route("PROPFIND", "https://dav.example.org/dav/books/alice/", "1", 207, propfind_answer(
          "/dav/books/alice/new/", "<d:collection/><card:addressbook/>", ""), NULL);
    route("REPORT", NEW, NULL, 207, OTHER_BOOK, NULL);
    run();
    carddav_sync_status_t st = status();
    CHECK(strcmp(fake.log,
                 "REPORT 1 https://dav.example.org/dav/books/alice/old/\n"
                 "PROPFIND 0 https://dav.example.org/dav/\n"
                 "PROPFIND 0 https://dav.example.org/dav/books/alice/\n"
                 "PROPFIND 1 https://dav.example.org/dav/books/alice/\n"
                 "REPORT 1 https://dav.example.org/dav/books/alice/new/\n") == 0
          && st.last_ok && strcmp(config_carddav_book(), NEW) == 0 && g_warns == 0,
          "501 → discovery → the new book fetched:\n%s", fake.log);

    // The discovery leads to the same failing book: no loop, the fetch's error.
    routes_clear();
    route("REPORT", NEW, NULL, 501, "Not Implemented", NULL);
    book_at(URL, "dav");
    REQUIRE(config_update(&(config_update_t){ .carddav_url = NEW }) == PB_KV_OK);
    book_at(NEW, "new");
    run();
    st = status();
    CHECK(count_requests("REPORT") == 1 && count_requests("PROPFIND") == 1 && !st.last_ok
          && st.last_http == 501 && g_warns == 1 && st.reason == CARDDAV_REASON_NONE,
          "same book again: one discovery, one WARN, HTTP 501:\n%s", fake.log);
    // Not every failure: a 500 does not trigger a discovery.
    routes_clear();
    route("REPORT", NEW, NULL, 500, "Internal Server Error", NULL);
    run();
    CHECK(count_requests("PROPFIND") == 0 && status().last_http == 500,
          "500: no discovery:\n%s", fake.log);
}

// The settings change while a discovery runs: its result is not stored for
// the new URL, the run repeats with the new settings.
static void change_url_midway(void)
{
    config_update_t u;
    memset(&u, 0, sizeof(u));
    u.carddav_url = "https://dav.example.org/second/";
    REQUIRE(config_update(&u) == PB_KV_OK);
    carddav_sync_settings_changed(true);
}

static void test_change_during_run(void)
{
    routes_clear();
    book_at("https://dav.example.org/first/", "first");
    book_at("https://dav.example.org/second/", "second");
    route("REPORT", "https://dav.example.org/second/", NULL, 207, OTHER_BOOK, NULL);
    route("REPORT", "https://dav.example.org/first/", NULL, 207, BOOK, NULL);
    set_book("https://dav.example.org/first/", "alice", NULL);
    g_hook_url = "https://dav.example.org/first/";
    g_hook = change_url_midway;
    run();
    CHECK(strcmp(config_carddav_book(), "https://dav.example.org/second/") == 0
          && count_requests("PROPFIND 0 https://dav.example.org/second/") == 1
          && strstr(fake.log, "REPORT 1 https://dav.example.org/second/") && status().last_ok,
          "changed midway: second URL discovered and fetched (book '%s'):\n%s",
          config_carddav_book(), fake.log);
    g_hook_url = NULL;
}

static void test_url_valid(void)
{
    CHECK(carddav_url_valid("", 256), "empty = off");
    CHECK(carddav_url_valid("https://dav.example.org/a/", 256), "https");
    CHECK(carddav_url_valid("HTTP://192.168.178.10:5232/alice/spam/", 256), "http, any case");
    CHECK(!carddav_url_valid("ftp://dav.example.org/", 256), "other scheme");
    CHECK(!carddav_url_valid("dav.example.org/a/", 256), "no scheme");
    CHECK(!carddav_url_valid("https://", 256), "no host");
    CHECK(!carddav_url_valid("https:///a", 256), "empty host");
    CHECK(!carddav_url_valid("https://dav.example.org/a b/", 256), "blank");
    CHECK(!carddav_url_valid("https://dav.example.org/a/\n", 256), "control character");
    CHECK(!carddav_url_valid("https://dav.example.org/abcdef", 20), "too long");
}

int main(void)
{
    // The data directory is fixed at build time (Makefile), fresh per run.
    snprintf(g_dir, sizeof(g_dir), "%s", PHONEBLOCK_DATA_DIR);
    unlink(BLOCKLIST_PERSONAL_PATH);
    unlink(BLOCKLIST_COMMUNITY_PATH);
    unlink(CARDDAV_LIST_PATH);
    unlink(CARDDAV_LIST_PATH ".tmp");
    mkdir(g_dir, 0700);
    char config_path[300];
    use_temp_config(config_path, sizeof(config_path));
    pb_log_set_level(PB_LOG_ERROR);
    pb_log_set_sink(sink);
    config_load();
    blocklist_sync_init();

    test_url_valid();
    test_request_and_order();
    test_failures_keep_list();
    test_limit_and_empty();
    test_other_country();
    test_changes();
    test_discover_phoneblock();
    test_discover_nextcloud_choice();
    test_discover_failures();
    test_rediscovery();
    test_change_during_run();

    unlink(BLOCKLIST_PERSONAL_PATH);
    unlink(BLOCKLIST_COMMUNITY_PATH);
    unlink(CARDDAV_LIST_PATH);
    rmdir(g_dir);
    unlink(config_path);
    printf("test_carddav_sync: %d tests, %d failures\n", g_tests, g_failures);
    return g_failures ? 1 : 0;
}
