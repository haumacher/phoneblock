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

// --- Fetch ---------------------------------------------------------------

typedef struct {
    carddav_list_writer_t writer;
    const char           *dial_prefix;
    int                   http_status;
} fetch_t;

static void on_tel(const char *value, void *ctx)
{
    fetch_t *f = ctx;
    carddav_list_add(&f->writer, value, f->dial_prefix);
}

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

// One attempt (storage_attempt_fn): REPORT → temp file. Removes the temp
// file on any failure.
static storage_dl_t fetch_attempt(void *ctx, char *err, size_t err_cap)
{
    fetch_t *f = ctx;
    storage_dl_t result = STORAGE_DL_FAILED;
    f->http_status = 0;

    // Precedence over the community cache (storage.h): the sorted runs and
    // the new list (CARDDAV_FETCH_ROOM at most) next to the old copy.
    storage_make_room(CARDDAV_FETCH_ROOM, NULL);

    if (!carddav_list_begin(&f->writer, CARDDAV_RUN_PATH)) {
        snprintf(err, err_cap, "out of memory");
        return STORAGE_DL_FAILED;
    }

    char auth[200];
    basic_auth(auth, sizeof(auth));
    const pb_http_header_t headers[] = {
        { "User-Agent", http_util_user_agent() },
        { "Depth", "1" },
        { "Content-Type", "application/xml; charset=utf-8" },
        { "Accept", "application/xml, text/xml" },
        { "Authorization", auth[0] ? auth : NULL },
    };

    pb_http_stream_t *stream = NULL;
    int64_t content_length = 0;
    int rc = pb_http_stream_open_ex("REPORT", config_carddav_url(), headers,
                                    sizeof(headers) / sizeof(headers[0]),
                                    QUERY, sizeof(QUERY) - 1, 30000,
                                    &stream, &f->http_status, &content_length);
    memset(auth, 0, sizeof(auth));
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

    fetch_t f;
    memset(&f, 0, sizeof(f));
    f.dial_prefix = config_dial_prefix();
    char err[64] = "";
    unlink(CARDDAV_TMP_PATH);
    bool ok = storage_download(CARDDAV_TMP_PATH, fetch_attempt, &f, err, sizeof(err));
    if (ok && rename(CARDDAV_TMP_PATH, CARDDAV_LIST_PATH) != 0) {
        snprintf(err, sizeof(err), "rename: %s", strerror(errno));
        unlink(CARDDAV_TMP_PATH);
        ok = false;
    }

    pb_mutex_lock(s_lock);
    s_status.running    = false;
    s_status.ever_ran   = true;
    s_status.last_ok    = ok;
    s_status.last_at_us = (int64_t)pb_monotonic_us();
    s_status.last_http  = f.http_status;
    snprintf(s_status.last_error, sizeof(s_status.last_error), "%s", ok ? "" : err);
    if (ok) {
        // A failed attempt keeps the figures of the list still in use.
        s_status.info    = f.writer.info;
        s_status.fetched = time_sync_now_epoch();
    }
    refresh_info_locked();
    carddav_list_info_t info = s_status.info;
    pb_mutex_unlock(s_lock);

    // The URL and the credentials stay out of the log; the status code says
    // what went wrong.
    if (!ok) {
        pb_log_warn(TAG, "address book fetch failed, previous list kept: %s", err);
    } else if (info.dropped) {
        pb_log_warn(TAG, "address book: %u entries kept, %u more numbers over the "
                    "limit of %u", (unsigned)info.count, (unsigned)info.dropped,
                    (unsigned)CARDDAV_LIST_MAX);
    } else {
        pb_log_info(TAG, "address book: %u entries, %u skipped",
                    (unsigned)info.count, (unsigned)(info.skipped + info.too_long));
    }
}
