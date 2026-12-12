// Implementation of carddav_sync.h: the REPORT, streamed through the TEL
// extractor into a temp list file, renamed into place on success.

#include "carddav_sync.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "carddav_tel.h"
#include "config.h"
#include "http_util.h"
#include "platform.h"
#include "storage.h"
#include "time_sync.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static const char *TAG = "carddav";

#define CARDDAV_TMP_PATH CARDDAV_LIST_PATH ".tmp"
// The sorted runs of a fetch (carddav_list.h), removed on every path.
#define CARDDAV_RUN_PATH CARDDAV_LIST_PATH ".runs"

// Body bytes read per pb_http_stream_read(), on the scheduler task's stack.
#define READ_CHUNK 512

// An answer larger than this is refused: a server streaming without end
// must not hold the scheduler task forever. Address books with a photo per
// contact stay far below it.
#define MAX_ANSWER_BYTES (64LL * 1024 * 1024)

// RFC 6352 8.6: all address objects (an empty filter matches every card),
// only their TEL property. Servers may still send whole cards.
static const char QUERY[] =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
    "<C:addressbook-query xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:carddav\">"
    "<D:prop><C:address-data><C:prop name=\"TEL\"/></C:address-data></D:prop>"
    "<C:filter/>"
    "</C:addressbook-query>";

static pb_mutex_t *s_lock;
static carddav_sync_status_t s_status;
static carddav_book_t *s_books;    // the choice (book_count entries), under s_lock
static unsigned s_gen;             // settings changes, under s_lock

// --- Status --------------------------------------------------------------

// Under s_lock. The entry count comes from the list's PBBL header; the rest
// of the status lives in RAM only.
static void refresh_info_locked(void)
{
    blocklist_t *bl = blocklist_open(CARDDAV_LIST_PATH);
    s_status.have_list = bl != NULL;
    s_status.count = bl ? (uint32_t)blocklist_size(bl) : 0;
    blocklist_close(bl);
}

void carddav_sync_init(void)
{
    if (s_lock) return;
    memset(&s_status, 0, sizeof(s_status));
    s_lock = pb_mutex_create();
    pb_mutex_lock(s_lock);
    refresh_info_locked();
    pb_mutex_unlock(s_lock);
}

bool carddav_sync_configured(void)
{
    return config_carddav_url()[0] != '\0';
}

void carddav_sync_snapshot(carddav_sync_status_t *out)
{
    if (!out) return;
    if (!s_lock) {
        memset(out, 0, sizeof(*out));
        return;
    }
    pb_mutex_lock(s_lock);
    *out = s_status;
    pb_mutex_unlock(s_lock);
}

void carddav_sync_clear(void)
{
    unlink(CARDDAV_RUN_PATH);
    unlink(CARDDAV_TMP_PATH);
    unlink(CARDDAV_LIST_PATH);
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    bool running = s_status.running;
    free(s_books);
    s_books = NULL;
    memset(&s_status, 0, sizeof(s_status));
    s_status.running = running;
    pb_mutex_unlock(s_lock);
}

blocklist_verdict_t carddav_sync_check(const char *digits, bool *wildcard)
{
    if (wildcard) *wildcard = false;
    if (!carddav_sync_configured()) return BLOCKLIST_UNKNOWN;
    blocklist_t *bl = blocklist_open(CARDDAV_LIST_PATH);
    if (!bl) return BLOCKLIST_UNKNOWN;
    // The prefix section always counts: the ranges are the user's own.
    blocklist_verdict_t v = blocklist_lookup_ex(bl, digits, true, wildcard);
    blocklist_close(bl);
    // The list holds black entries only.
    if (v != BLOCKLIST_SPAM) {
        if (wildcard) *wildcard = false;
        return BLOCKLIST_UNKNOWN;
    }
    return v;
}

// --- Basic auth --------------------------------------------------------------

// "Basic base64(user:password)", or "" without a user.
static void basic_auth(char *out, size_t cap)
{
    out[0] = '\0';
    const char *user = config_carddav_user();
    if (!user[0]) return;
    char plain[136];
    int n = snprintf(plain, sizeof(plain), "%s:%s", user, config_carddav_pass());
    if (n < 0 || (size_t)n >= sizeof(plain)) return;
    static const char prefix[] = "Basic ";
    size_t len = 0;
    if (cap > sizeof(prefix)
            && pb_base64_encode((unsigned char *)out + sizeof(prefix) - 1,
                                cap - (sizeof(prefix) - 1), &len,
                                (const unsigned char *)plain, (size_t)n) == PB_OK) {
        memcpy(out, prefix, sizeof(prefix) - 1);
        out[sizeof(prefix) - 1 + len] = '\0';
    } else {
        out[0] = '\0';
    }
    // The plain credentials do not linger on the stack.
    memset(plain, 0, sizeof(plain));
}

// Opens `method` on `url` with the headers every request carries.
static int open_request(const char *method, const char *url, const char *depth,
                        const char *body, size_t body_len, unsigned flags,
                        pb_http_stream_t **stream, int *http, int64_t *length)
{
    char auth[200];
    basic_auth(auth, sizeof(auth));
    const pb_http_header_t headers[] = {
        { "User-Agent", http_util_user_agent() },
        { "Depth", depth },
        { "Content-Type", "application/xml; charset=utf-8" },
        { "Accept", "application/xml, text/xml" },
        { "Authorization", auth[0] ? auth : NULL },
    };
    int rc = pb_http_stream_open_flags(method, url, headers,
                                       sizeof(headers) / sizeof(headers[0]),
                                       body, body_len, 30000, flags,
                                       stream, http, length);
    memset(auth, 0, sizeof(auth));
    return rc;
}

// --- Fetch ---------------------------------------------------------------

typedef struct {
    carddav_list_writer_t writer;
    const char           *url;           // the address book
    const char           *dial_prefix;
    int                   http_status;
    bool                  no_carddav;    // the answer was no multistatus
} fetch_t;

static void on_tel(const char *value, void *ctx)
{
    fetch_t *f = ctx;
    carddav_list_add(&f->writer, value, f->dial_prefix);
}

// One attempt (storage_attempt_fn): REPORT → temp file. Removes the temp
// file on any failure.
static storage_dl_t fetch_attempt(void *ctx, char *err, size_t err_cap)
{
    fetch_t *f = ctx;
    storage_dl_t result = STORAGE_DL_FAILED;
    f->http_status = 0;
    f->no_carddav = false;

    // Precedence over the community cache (storage.h): the sorted runs and
    // the new list (CARDDAV_FETCH_ROOM at most) next to the old copy.
    storage_make_room(CARDDAV_FETCH_ROOM, NULL);

    if (!carddav_list_begin(&f->writer, CARDDAV_RUN_PATH)) {
        snprintf(err, err_cap, "out of memory");
        return STORAGE_DL_FAILED;
    }

    pb_http_stream_t *stream = NULL;
    int64_t content_length = 0;
    int rc = open_request("REPORT", f->url, "1", QUERY, sizeof(QUERY) - 1, 0,
                          &stream, &f->http_status, &content_length);
    if (rc != PB_HTTP_OK) {
        snprintf(err, err_cap, "connect: %s", pb_http_err_name(rc));
        goto fail;
    }
    if (f->http_status != 207 && f->http_status != 200) {
        snprintf(err, err_cap, "HTTP %d", f->http_status);
        goto fail;
    }

    carddav_tel_t parser;
    carddav_tel_init(&parser, on_tel, f);
    char buf[READ_CHUNK];
    int64_t total = 0;
    for (;;) {
        int n = pb_http_stream_read(stream, buf, sizeof(buf));
        if (n < 0) {
            snprintf(err, err_cap, "read failed after %lld bytes", (long long)total);
            goto fail;
        }
        if (n == 0) break;
        total += n;
        if (total > MAX_ANSWER_BYTES) {
            snprintf(err, err_cap, "answer over %lld MB", MAX_ANSWER_BYTES >> 20);
            goto fail;
        }
        carddav_tel_feed(&parser, buf, (size_t)n);
        if (f->writer.err) break;
    }
    pb_http_stream_close(stream);
    stream = NULL;
    carddav_tel_finish(&parser);

    if (f->writer.err) {
        snprintf(err, err_cap, "write: %s", strerror(f->writer.err));
        if (f->writer.err == ENOSPC) result = STORAGE_DL_FULL;
        goto fail;
    }
    if (!parser.saw_multistatus) {
        f->no_carddav = true;
        snprintf(err, err_cap, "no CardDAV answer (no multistatus)");
        goto fail;
    }
    if (!parser.saw_end || (content_length > 0 && total != content_length)) {
        snprintf(err, err_cap, "answer cut short after %lld bytes", (long long)total);
        goto fail;
    }
    // Sorts (merging the runs) into the PBBL temp file; removes the runs.
    if (!carddav_list_finish(&f->writer, CARDDAV_TMP_PATH, parser.too_long)) {
        snprintf(err, err_cap, "write: %s", strerror(f->writer.err));
        return f->writer.err == ENOSPC ? STORAGE_DL_FULL : STORAGE_DL_FAILED;
    }
    return STORAGE_DL_OK;

fail:
    pb_http_stream_close(stream);
    carddav_list_abort(&f->writer);
    unlink(CARDDAV_TMP_PATH);
    return result;
}

// Whether a failed fetch suggests that the stored address book is the wrong
// URL (moved, never one, the server root), so a discovery may find the
// right one.
static bool wrong_url(const fetch_t *f)
{
    switch (f->http_status) {
    case 301: case 302: case 303: case 307: case 308:
    case 404: case 405: case 415: case 501:
        return true;
    default:
        return f->no_carddav;
    }
}

// --- Discovery -------------------------------------------------------------

// One body for every PROPFIND of the discovery: what any of its steps asks.
static const char PROPFIND_BODY[] =
    "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
    "<D:propfind xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:carddav\"><D:prop>"
    "<D:resourcetype/><D:displayname/><D:current-user-principal/>"
    "<C:addressbook-home-set/></D:prop></D:propfind>";

// Redirects followed per request.
#define MAX_HOPS 3
// A PROPFIND answer larger than this is refused (a home with a handful of
// address books is a few KB).
#define MAX_PROPFIND_BYTES (1024 * 1024)
// PROPFIND requests of one discovery at most: the URL, two well-known URLs,
// the principal, the home twice.
#define MAX_STEPS 6

enum { PF_OK, PF_OTHER, PF_FAIL };
enum { DISC_OK, DISC_CHOOSE, DISC_FAIL };

// The state of one discovery, ~2 KB: on the heap.
typedef struct {
    carddav_props_t parser;
    carddav_resp_t  first;                    // the first <response>
    bool            have_first;
    bool            depth1;
    char            url[CARDDAV_HREF_CAP];    // the request, after redirects
    char            target[CARDDAV_HREF_CAP]; // the next request
    char            base[CARDDAV_HREF_CAP];   // first answered URL (well-known)
    char            loc[CARDDAV_HREF_CAP];    // a redirect's Location
    carddav_book_t  found;                    // DISC_OK
    carddav_book_t *books;                    // Depth 1: the address books
    uint8_t         count;
    bool            more;
} disc_t;

static void on_resp(const carddav_resp_t *r, void *ctx)
{
    disc_t *d = ctx;
    if (!d->have_first) {
        d->first = *r;
        d->have_first = true;
    }
    if (!d->depth1 || !r->addressbook) return;
    carddav_book_t book;
    if (!carddav_url_resolve(d->url, r->href, book.url, sizeof(book.url))
            || strcmp(book.url, d->url) == 0) {
        return;
    }
    for (uint8_t i = 0; i < d->count; i++) {
        if (strcmp(d->books[i].url, book.url) == 0) return;
    }
    if (!d->books) d->books = calloc(CARDDAV_BOOKS_MAX, sizeof(*d->books));
    if (!d->books || d->count >= CARDDAV_BOOKS_MAX) {
        d->more = true;
        return;
    }
    snprintf(book.name, sizeof(book.name), "%s", r->name);
    d->books[d->count++] = book;
}

// One PROPFIND of `start` (redirects followed by hand), its answer through
// the extractor. PF_OK: a complete multistatus; PF_OTHER: another status or
// an answer that is no multistatus (*http says which); PF_FAIL: no answer
// (`err` says why).
static int propfind(disc_t *d, const char *start, bool depth1,
                    int *http, char *err, size_t err_cap)
{
    snprintf(d->url, sizeof(d->url), "%s", start);
    d->have_first = false;
    d->depth1 = depth1;
    carddav_props_init(&d->parser, on_resp, d);

    pb_http_stream_t *stream = NULL;
    for (int hop = 0;; hop++) {
        int64_t length = 0;
        int rc = open_request("PROPFIND", d->url, depth1 ? "1" : "0",
                              PROPFIND_BODY, sizeof(PROPFIND_BODY) - 1,
                              PB_HTTP_NO_REDIRECT, &stream, http, &length);
        if (rc != PB_HTTP_OK) {
            snprintf(err, err_cap, "connect: %s", pb_http_err_name(rc));
            return PF_FAIL;
        }
        if (*http < 300 || *http >= 400 || *http == 304) break;
        bool ok = hop < MAX_HOPS
            && pb_http_stream_location(stream, d->loc, sizeof(d->loc))
            && carddav_url_redirect(d->url, d->loc, d->target, sizeof(d->target));
        pb_http_stream_close(stream);
        if (!ok) {
            snprintf(err, err_cap, "redirect not followed (HTTP %d)", *http);
            return PF_FAIL;
        }
        memcpy(d->url, d->target, sizeof(d->url));
    }
    if (*http != 207) {
        pb_http_stream_close(stream);
        return PF_OTHER;
    }
    char buf[READ_CHUNK];
    int64_t total = 0;
    for (;;) {
        int n = pb_http_stream_read(stream, buf, sizeof(buf));
        if (n < 0 || (total += n) > MAX_PROPFIND_BYTES) {
            pb_http_stream_close(stream);
            snprintf(err, err_cap, n < 0 ? "read failed" : "answer too large");
            return PF_FAIL;
        }
        if (n == 0) break;
        carddav_props_feed(&d->parser, buf, (size_t)n);
    }
    pb_http_stream_close(stream);
    if (!d->parser.saw_multistatus) return PF_OTHER;
    if (!d->parser.saw_end) {
        snprintf(err, err_cap, "answer cut short");
        return PF_FAIL;
    }
    return PF_OK;
}

static bool refused(int http)
{
    return http == 401 || http == 403;
}

static int found_book(disc_t *d, const char *url, const char *name)
{
    snprintf(d->found.url, sizeof(d->found.url), "%s", url);
    snprintf(d->found.name, sizeof(d->found.name), "%s", name);
    return DISC_OK;
}

// The address books in the home set d->target. `prefer`: the stored one,
// kept when it is among several.
static int discover_home(disc_t *d, const char *prefer, int *http,
                         uint8_t *reason, char *err, size_t err_cap)
{
    // The home set may be the address book itself (PhoneBlock): asked alone
    // first, so its cards are not listed one by one.
    int rc = propfind(d, d->target, false, http, err, err_cap);
    if (rc == PF_FAIL) return DISC_FAIL;
    if (refused(*http)) goto refused;
    if (rc == PF_OK && d->have_first && d->first.addressbook)
        return found_book(d, d->url, d->first.name);
    memcpy(d->target, d->url, sizeof(d->target));
    rc = propfind(d, d->target, true, http, err, err_cap);
    if (rc == PF_FAIL) return DISC_FAIL;
    if (refused(*http)) goto refused;
    if (d->count == 1) return found_book(d, d->books[0].url, d->books[0].name);
    for (uint8_t i = 0; i < d->count; i++) {
        if (strcmp(d->books[i].url, prefer) == 0)
            return found_book(d, d->books[i].url, d->books[i].name);
    }
    if (d->count > 1) {
        snprintf(err, err_cap, "%u address books found, none chosen",
                 (unsigned)d->count);
        *reason = CARDDAV_REASON_CHOOSE;
        return DISC_CHOOSE;
    }
    *reason = CARDDAV_REASON_NO_BOOK;
    snprintf(err, err_cap, "no address book found");
    return DISC_FAIL;
refused:
    snprintf(err, err_cap, "HTTP %d", *http);
    return DISC_FAIL;
}

// From the URL `entered` to the address book (d->found) or the choice
// (d->books).
static int discover(disc_t *d, const char *entered, const char *prefer,
                    int *http, uint8_t *reason, char *err, size_t err_cap)
{
    snprintf(d->target, sizeof(d->target), "%s", entered);
    d->base[0] = '\0';
    int first_http = 0;
    int well_known = 0;
    bool principal = false;
    for (int step = 0; step < MAX_STEPS; step++) {
        int rc = propfind(d, d->target, false, http, err, err_cap);
        if (rc == PF_FAIL) return DISC_FAIL;
        if (refused(*http)) {
            snprintf(err, err_cap, "HTTP %d", *http);
            return DISC_FAIL;
        }
        if (!d->base[0]) {
            memcpy(d->base, d->url, sizeof(d->base));
            first_http = *http;
        }
        if (rc == PF_OK && d->have_first) {
            const carddav_resp_t *r = &d->first;
            if (r->addressbook) return found_book(d, d->url, r->name);
            if (r->home[0] && carddav_url_resolve(d->url, r->home, d->target,
                                                  sizeof(d->target))) {
                return discover_home(d, prefer, http, reason, err, err_cap);
            }
            if (r->principal[0] && !principal
                    && carddav_url_resolve(d->url, r->principal, d->target,
                                           sizeof(d->target))) {
                principal = true;
                continue;
            }
        }
        // Nothing to go on: the well-known URLs, unless the principal
        // itself named no home set.
        if (principal
                || !carddav_url_well_known(d->base, well_known++, d->target,
                                           sizeof(d->target))) {
            break;
        }
    }
    *http = first_http;
    *reason = CARDDAV_REASON_NO_BOOK;
    snprintf(err, err_cap, "no address book found");
    return DISC_FAIL;
}

// --- Run -------------------------------------------------------------------

// The outcome of one run, for the status.
typedef struct {
    bool     ok;
    int      http;
    uint8_t  reason;
    char     err[64];
    carddav_list_info_t info;
    bool     discovered;      // a discovery ran: its choice replaces the old
    carddav_book_t *books;    // the choice (>= 2), handed to the status
    uint8_t  count;
    bool     more;
} outcome_t;

static unsigned settings_gen(void)
{
    pb_mutex_lock(s_lock);
    unsigned gen = s_gen;
    pb_mutex_unlock(s_lock);
    return gen;
}

// Discovery from `entered` into `book` (stored unless the settings changed
// meanwhile). false: no address book (o says why, or holds the choice).
static bool resolve_book(const char *entered, char *book, size_t cap,
                         outcome_t *o, unsigned gen)
{
    disc_t *d = calloc(1, sizeof(*d));
    if (!d) {
        snprintf(o->err, sizeof(o->err), "out of memory");
        return false;
    }
    o->reason = CARDDAV_REASON_NONE;
    int r = discover(d, entered, book, &o->http, &o->reason, o->err, sizeof(o->err));
    o->discovered = true;
    bool current = settings_gen() == gen;
    if (r == DISC_CHOOSE || (r == DISC_OK && d->count > 1)) {
        // Kept for the settings view, also once one is used.
        o->books = d->books;
        o->count = d->count;
        o->more = d->more;
        d->books = NULL;
    }
    if (r == DISC_OK) {
        snprintf(book, cap, "%s", d->found.url);
        if (current && (strcmp(config_carddav_book(), d->found.url) != 0
                        || strcmp(config_carddav_book_name(), d->found.name) != 0)) {
            config_set_carddav_book(d->found.url, d->found.name);
        }
        pb_log_info(TAG, "address book found");
    } else if (r == DISC_CHOOSE && current && config_carddav_book()[0]) {
        config_set_carddav_book("", "");
    }
    free(d->books);
    free(d);
    return r == DISC_OK;
}

static bool fetch(const char *book, outcome_t *o)
{
    fetch_t *f = calloc(1, sizeof(*f));
    if (!f) {
        snprintf(o->err, sizeof(o->err), "out of memory");
        return false;
    }
    f->url = book;
    f->dial_prefix = config_dial_prefix();
    o->err[0] = '\0';
    o->reason = CARDDAV_REASON_NONE;
    unlink(CARDDAV_TMP_PATH);
    bool ok = storage_download(CARDDAV_TMP_PATH, fetch_attempt, f, o->err, sizeof(o->err));
    if (ok && rename(CARDDAV_TMP_PATH, CARDDAV_LIST_PATH) != 0) {
        snprintf(o->err, sizeof(o->err), "rename: %s", strerror(errno));
        unlink(CARDDAV_TMP_PATH);
        ok = false;
    }
    o->ok = ok;
    o->http = f->http_status;
    o->info = f->writer.info;
    bool rediscover = !ok && wrong_url(f);
    free(f);
    return rediscover;
}

static void run_once(unsigned gen, outcome_t *o)
{
    char entered[CONFIG_CARDDAV_URL_CAP], book[CONFIG_CARDDAV_URL_CAP];
    snprintf(entered, sizeof(entered), "%s", config_carddav_url());
    snprintf(book, sizeof(book), "%s", config_carddav_book());

    if (!book[0]) {
        if (!resolve_book(entered, book, sizeof(book), o, gen)) return;
        fetch(book, o);
        return;
    }
    if (!fetch(book, o)) return;
    // Once: the address book may have moved or never been one.
    char again[CONFIG_CARDDAV_URL_CAP];
    snprintf(again, sizeof(again), "%s", book);
    outcome_t d;
    memset(&d, 0, sizeof(d));
    if (resolve_book(entered, again, sizeof(again), &d, gen)) {
        o->discovered = true;
        o->books = d.books;
        o->count = d.count;
        o->more = d.more;
        if (strcmp(again, book) != 0) fetch(again, o);
    } else {
        // What the discovery found out says more than the failed fetch.
        *o = d;
    }
}

void carddav_sync_run(void)
{
    if (!s_lock) return;
    if (!carddav_sync_configured()) {
        // Switched off: a list kept from before goes.
        if (access(CARDDAV_LIST_PATH, F_OK) == 0) carddav_sync_clear();
        return;
    }

    pb_mutex_lock(s_lock);
    s_status.running = true;
    pb_mutex_unlock(s_lock);

    outcome_t o;
    // A settings change during the run: once more with the new settings.
    for (int pass = 0; pass < 2; pass++) {
        unsigned gen = settings_gen();
        memset(&o, 0, sizeof(o));
        run_once(gen, &o);
        if (settings_gen() == gen || !carddav_sync_configured()) break;
        free(o.books);
        o.books = NULL;
    }

    pb_mutex_lock(s_lock);
    s_status.running    = false;
    s_status.ever_ran   = true;
    s_status.last_ok    = o.ok;
    s_status.last_at_us = (int64_t)pb_monotonic_us();
    s_status.last_http  = o.http;
    s_status.reason     = o.reason;
    snprintf(s_status.last_error, sizeof(s_status.last_error), "%s", o.ok ? "" : o.err);
    if (o.ok) {
        // A failed attempt keeps the figures of the list still in use.
        s_status.info    = o.info;
        s_status.fetched = time_sync_now_epoch();
    }
    if (o.discovered) {
        free(s_books);
        s_books = o.books;
        s_status.book_count = o.count;
        s_status.books_more = o.more;
    } else {
        free(o.books);
    }
    refresh_info_locked();
    carddav_list_info_t info = s_status.info;
    pb_mutex_unlock(s_lock);

    // The URL and the credentials stay out of the log; the status code says
    // what went wrong.
    if (o.reason == CARDDAV_REASON_CHOOSE) {
        pb_log_info(TAG, "%s", o.err);
    } else if (!o.ok) {
        pb_log_warn(TAG, "address book fetch failed, previous list kept: %s", o.err);
    } else if (info.dropped) {
        pb_log_warn(TAG, "address book: %u entries kept, %u more numbers over the "
                    "limit of %u", (unsigned)info.count, (unsigned)info.dropped,
                    (unsigned)CARDDAV_LIST_MAX);
    } else {
        pb_log_info(TAG, "address book: %u entries, %u skipped",
                    (unsigned)info.count, (unsigned)(info.skipped + info.too_long));
    }
}

// --- Settings and the choice -----------------------------------------------

static void forget_books_locked(void)
{
    free(s_books);
    s_books = NULL;
    s_status.book_count = 0;
    s_status.books_more = false;
}

void carddav_sync_settings_changed(bool target_changed)
{
    if (target_changed && config_carddav_book()[0]) config_set_carddav_book("", "");
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    s_gen++;
    if (target_changed) {
        forget_books_locked();
        if (s_status.reason == CARDDAV_REASON_CHOOSE) s_status.reason = CARDDAV_REASON_NONE;
    }
    pb_mutex_unlock(s_lock);
}

void carddav_sync_each_book(void (*fn)(const carddav_book_t *book, void *ctx),
                            void *ctx)
{
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    for (uint8_t i = 0; s_books && i < s_status.book_count; i++) fn(&s_books[i], ctx);
    pb_mutex_unlock(s_lock);
}

bool carddav_sync_choose(const char *url)
{
    if (!s_lock || !url) return false;
    carddav_book_t chosen;
    memset(&chosen, 0, sizeof(chosen));
    bool found = false;
    pb_mutex_lock(s_lock);
    for (uint8_t i = 0; s_books && i < s_status.book_count && !found; i++) {
        if (strcmp(s_books[i].url, url) == 0) {
            chosen = s_books[i];
            found = true;
        }
    }
    if (found && s_status.reason == CARDDAV_REASON_CHOOSE) {
        s_status.reason = CARDDAV_REASON_NONE;
        s_status.ever_ran = false;   // "not fetched yet" until the fetch
    }
    pb_mutex_unlock(s_lock);
    return found && config_set_carddav_book(chosen.url, chosen.name) == PB_KV_OK;
}
