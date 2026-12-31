#include "announcement.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>


#include "config.h"
#include "i18n_sync.h"
#include "platform.h"
#include "storage.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static const char *TAG = "announcement";

// No announcement is baked into the firmware anymore (issue #460): the
// binary carried a single German recording, which does not scale to the
// languages the web UI supports. The active announcement is now either a
// user-uploaded custom file or a localized file downloaded from the CDN for
// the selected ui_lang (see i18n_sync.c); with neither present the spam-call
// path answers silently and hangs up (announcement_open returns len == 0).
// The anonymous-call path treats the same empty source as unknown and does
// not answer.

#ifdef ESP_PLATFORM
#define SPIFFS_FILE       "/spiffs/announcement.alaw"
#define SPIFFS_TEMP       "/spiffs/announcement.alaw.tmp"
// Downloaded, per-locale announcement: "/spiffs/announcement-<lang>.alaw".
#define SPIFFS_LOCALIZED_PREFIX "/spiffs/announcement-"
#define SPIFFS_ANON_FILE       "/spiffs/announcement-anon.alaw"
#define SPIFFS_ANON_TEMP       "/spiffs/announcement-anon.alaw.tmp"
#define SPIFFS_ANON_LOCALIZED_PREFIX "/spiffs/announcement-anon-"
#define SPIFFS_REC_FILE        "/spiffs/announcement-rec.alaw"
#define SPIFFS_REC_LOCALIZED_PREFIX "/spiffs/announcement-rec-"
#else
#define SPIFFS_FILE       PHONEBLOCK_DATA_DIR "/announcement.alaw"
#define SPIFFS_TEMP       PHONEBLOCK_DATA_DIR "/announcement.alaw.tmp"
#define SPIFFS_LOCALIZED_PREFIX PHONEBLOCK_DATA_DIR "/announcement-"
#define SPIFFS_ANON_FILE       PHONEBLOCK_DATA_DIR "/announcement-anon.alaw"
#define SPIFFS_ANON_TEMP       PHONEBLOCK_DATA_DIR "/announcement-anon.alaw.tmp"
#define SPIFFS_ANON_LOCALIZED_PREFIX PHONEBLOCK_DATA_DIR "/announcement-anon-"
#define SPIFFS_REC_FILE        PHONEBLOCK_DATA_DIR "/announcement-rec.alaw"
#define SPIFFS_REC_LOCALIZED_PREFIX PHONEBLOCK_DATA_DIR "/announcement-rec-"
#endif
#define SPIFFS_LOCALIZED_SUFFIX ".alaw"

// The announcements, each with its own custom and localized file.
typedef enum {
    SLOT_SPAM,
    SLOT_ANON,          // suppressed-number calls (#847)
#if PB_CALL_RECORDING
    SLOT_REC,           // recording notice before the dialog (#961)
#endif
    SLOT_COUNT
} slot_t;

static const struct {
    const char *name;               // for the log
    const char *file;               // the user's recording
    const char *temp;               // leftover of older firmware, or NULL
    const char *localized_prefix;   // + "<lang>.alaw": the download
    size_t      max_bytes;
} SLOTS[SLOT_COUNT] = {
    [SLOT_SPAM] = { "spam", SPIFFS_FILE, SPIFFS_TEMP,
                    SPIFFS_LOCALIZED_PREFIX, ANNOUNCEMENT_MAX_BYTES },
    [SLOT_ANON] = { "anonymous", SPIFFS_ANON_FILE, SPIFFS_ANON_TEMP,
                    SPIFFS_ANON_LOCALIZED_PREFIX, ANNOUNCEMENT_ANON_MAX_BYTES },
#if PB_CALL_RECORDING
    [SLOT_REC]  = { "recording-notice", SPIFFS_REC_FILE, NULL,
                    SPIFFS_REC_LOCALIZED_PREFIX, ANNOUNCEMENT_REC_MAX_BYTES },
#endif
};

static bool     s_storage_ready = false;
// Latch for "there is no usable custom file" so we don't keep stat()-ing
// the storage partition (and re-warning about a bad size) on every
// /api/status poll.
// Cleared whenever a new file is written or the current one is reset.
static bool     s_no_custom[SLOT_COUNT];

// Streaming-write session state (see announcement_write_begin).
static FILE    *s_write_file     = NULL;
static size_t   s_write_total    = 0;
static size_t   s_write_got      = 0;
static slot_t   s_write_slot     = SLOT_SPAM;

// Drop the "no custom file" latch so the next open()/stat() re-checks
// SPIFFS. Called after a write or reset changes what's on flash.
static void forget_custom_state(slot_t slot)
{
    s_no_custom[slot] = false;
}

// Size of a valid custom SPIFFS announcement, or -1 if there is none
// (not mounted, missing, empty, or over the cap). stat()-only — never
// touches the heap — so the dashboard can poll it freely. Latches the
// "no custom" result so repeated polls don't re-stat or re-warn.
static long custom_size(slot_t slot)
{
    if (!s_storage_ready) return -1;
    if (s_no_custom[slot]) return -1;

    const char *path = SLOTS[slot].file;
    struct stat st;
    if (stat(path, &st) != 0) {
        s_no_custom[slot] = true;
        return -1;
    }
    size_t max_bytes = SLOTS[slot].max_bytes;
    if (st.st_size <= 0 || (size_t)st.st_size > max_bytes) {
        pb_log_warn(TAG, "SPIFFS file has invalid size %ld, ignoring",
                 (long)st.st_size);
        s_no_custom[slot] = true;
        return -1;
    }
    return (long)st.st_size;
}

static bool localized_path(slot_t slot, char *out, size_t cap, const char *lang)
{
    // lang comes from config_ui_lang(), which only ever returns a
    // config_lang_code_valid() string — no separators or "..", so this
    // cannot escape the data directory.
    int n = snprintf(out, cap, "%s%s%s", SLOTS[slot].localized_prefix, lang,
                     SPIFFS_LOCALIZED_SUFFIX);
    return n >= 0 && (size_t)n < cap;
}

bool announcement_localized_path(char *out, size_t cap, const char *lang)
{
    return localized_path(SLOT_SPAM, out, cap, lang);
}

bool announcement_anon_localized_path(char *out, size_t cap, const char *lang)
{
    return localized_path(SLOT_ANON, out, cap, lang);
}

// Size of the single downloaded announcement for the active ui_lang, or -1 if
// there is none / it is unusable. There is only ever one localized file on the
// device: i18n_sync.c picks the content via the ui_lang → en → de fallback
// chain at *download* time and stores it under the ui_lang name, so playback
// just reads that one file. stat()-only, like custom_size(); not latched — a
// missing file is the normal (not warned) case and it changes on locale
// switch / download.
static long localized_size(slot_t slot)
{
    if (!s_storage_ready) return -1;
    // A path that does not fit: no localized file (i18n_sync WARNs).
    char path[PB_DATA_PATH_CAP];
    if (!localized_path(slot, path, sizeof(path), config_ui_lang())) return -1;
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    size_t max_bytes = SLOTS[slot].max_bytes;
    if (st.st_size <= 0 || (size_t)st.st_size > max_bytes) return -1;
    return (long)st.st_size;
}

int announcement_init(void)
{
#ifdef ESP_PLATFORM
    // The storage partition (LittleFS, storage.h), logged there.
    if (!storage_mount()) {
        // Keep going — unavailable announcement data does not stop SIP service.
        return PB_FAIL;
    }
    s_storage_ready = true;

    // Legacy cleanup: older firmware uploaded via a temp file plus a
    // rename(). Drop any leftover temp so it doesn't waste a slot —
    // the current code writes the live file in place (see write_begin).
    unlink(SPIFFS_TEMP);
    unlink(SPIFFS_ANON_TEMP);
    return PB_OK;
#else
    if (mkdir(PHONEBLOCK_DATA_DIR, 0750) != 0 && errno != EEXIST) {
        pb_log_err(TAG, "mkdir %s: %s", PHONEBLOCK_DATA_DIR, strerror(errno));
        return PB_FAIL;
    }
    s_storage_ready = true;
    return PB_OK;
#endif
}

static int open_slot(slot_t slot, announcement_src_t *src)
{
    if (!src) return PB_ERR_INVALID_ARG;
    src->file = NULL;
    src->mem  = NULL;
    src->pos  = 0;
    src->len  = 0;

    // Resolution order: user-uploaded custom file > the single downloaded
    // localized file for the active locale > nothing (empty source). The
    // download-time ui_lang → en → de fallback lives in i18n_sync.c, so there
    // is only one file to consider here; the SIP path decides how to handle
    // an empty source.
    const char *path = SLOTS[slot].file;
    char lpath[PB_DATA_PATH_CAP];
    long sz = custom_size(slot);
    if (sz <= 0) {
        long lsz = localized_size(slot);   // > 0 only if the path fits
        if (lsz > 0) {
            localized_path(slot, lpath, sizeof(lpath), config_ui_lang());
            path = lpath;
            sz   = lsz;
        }
    }

    if (sz > 0) {
        FILE *f = fopen(path, "rb");
        if (f) {
            src->file = f;
            src->len  = (size_t)sz;
            return PB_OK;
        }
        // Lost the race with a delete, or a filesystem hiccup. There is no
        // embedded fallback anymore, so leave the source empty for the SIP
        // call path to handle without audio.
        pb_log_warn(TAG, "fopen(%s): %s — announcement unavailable",
                 path, strerror(errno));
    }
    src->len = 0;   // no audio available (see announcement.h)
    return PB_OK;
}

int announcement_open(announcement_src_t *src)
{
    return open_slot(SLOT_SPAM, src);
}

int announcement_anon_open(announcement_src_t *src)
{
    return open_slot(SLOT_ANON, src);
}

size_t announcement_read(announcement_src_t *src, uint8_t *out, size_t max)
{
    if (!src || !out || max == 0) return 0;
    if (src->file) {
        return fread(out, 1, max, src->file);
    }
    if (src->mem) {
        size_t remaining = src->len - src->pos;
        size_t n = remaining < max ? remaining : max;
        memcpy(out, src->mem + src->pos, n);
        src->pos += n;
        return n;
    }
    return 0;
}

void announcement_close(announcement_src_t *src)
{
    if (src && src->file) {
        fclose(src->file);
        src->file = NULL;
    }
}

// The user's recording is gone (failed upload, reset): the localized
// announcement, which i18n_sync does not keep alongside a recording, has to
// be fetched again. Until then spam calls are answered silently, while
// calls with a suppressed number go through as before and dialog calls that
// are to be announced as recorded are not recorded.
static void lost_custom(void)
{
    i18n_sync_trigger_now();
}

static int write_begin(slot_t slot, size_t total_bytes)
{
    if (!s_storage_ready) return PB_FAIL;
    if (s_write_file)      return PB_FAIL;
    size_t max_bytes = SLOTS[slot].max_bytes;
    if (total_bytes == 0 || total_bytes > max_bytes) {
        return PB_ERR_INVALID_ARG;
    }
    // Write straight into the live file: fopen("wb") truncates it in
    // place, so the partition only ever holds one announcement-sized
    // blob. The old temp+rename approach needed room for both the temp
    // and the live file at once and then a rename(), which SPIFFS (up to
    // 1.7.0-beta7) failed once the slot was near-full — that left every re-upload of a large
    // (near-240 KB) announcement permanently stuck on the embedded
    // default (issue #359). Losing the announcement if a write is
    // interrupted is acceptable here: the default takes over until the
    // user re-uploads.
    forget_custom_state(slot);

    // The recording supersedes the localized announcement (see open()), and
    // i18n_sync does not keep that one while a custom file exists. Drop it
    // now so its space serves this upload; an upload that fails asks for it
    // back (lost_custom()). Then claim the room on the shared partition —
    // the user's own file has precedence over the community blocklist cache.
    char lpath[PB_DATA_PATH_CAP];
    if (localized_path(slot, lpath, sizeof(lpath), config_ui_lang())) unlink(lpath);
    const char *path = SLOTS[slot].file;
    storage_make_room(total_bytes, path);

    s_write_file = fopen(path, "wb");
    if (!s_write_file) {
        pb_log_err(TAG, "fopen(%s): %s", path, strerror(errno));
        lost_custom();
        return PB_FAIL;
    }
    // Crank the stdio buffer up: the filesystem pays per write call, not
    // per byte, so bigger batched writes are noticeably faster than the
    // default BUFSIZ (~1 KB on IDF).
    static char s_write_bufio[8192];
    setvbuf(s_write_file, s_write_bufio, _IOFBF, sizeof(s_write_bufio));
    s_write_total = total_bytes;
    s_write_got   = 0;
    s_write_slot  = slot;
    return PB_OK;
}

int announcement_write_begin(size_t total_bytes)
{
    return write_begin(SLOT_SPAM, total_bytes);
}

int announcement_anon_write_begin(size_t total_bytes)
{
    return write_begin(SLOT_ANON, total_bytes);
}

static int write_append(slot_t slot, const uint8_t *buf, size_t len)
{
    if (!s_write_file || s_write_slot != slot) return PB_FAIL;
    if (!buf || len == 0) return PB_ERR_INVALID_ARG;
    if (s_write_got + len > s_write_total) return PB_ERR_INVALID_SIZE;
    size_t w = fwrite(buf, 1, len, s_write_file);
    if (w != len) {
        pb_log_err(TAG, "short write: %u of %u bytes", (unsigned)w, (unsigned)len);
        return PB_FAIL;
    }
    s_write_got += len;
    return PB_OK;
}

int announcement_write_append(const uint8_t *buf, size_t len)
{
    return write_append(SLOT_SPAM, buf, len);
}

int announcement_anon_write_append(const uint8_t *buf, size_t len)
{
    return write_append(SLOT_ANON, buf, len);
}

static int write_commit(slot_t slot)
{
    if (!s_write_file || s_write_slot != slot) return PB_FAIL;
    fclose(s_write_file);
    s_write_file = NULL;
    if (s_write_got != s_write_total) {
        pb_log_err(TAG, "commit: got %u of expected %u",
                 (unsigned)s_write_got, (unsigned)s_write_total);
        // Drop the partial live file → fall back to the localized file or silence.
        unlink(SLOTS[slot].file);
        forget_custom_state(slot);
        s_write_got = s_write_total = 0;
        lost_custom();
        return PB_ERR_INVALID_SIZE;
    }
    size_t stored = s_write_got;
    s_write_got = s_write_total = 0;
    forget_custom_state(slot);
    pb_log_info(TAG, "stored custom announcement: %u bytes", (unsigned)stored);
    return PB_OK;
}

int announcement_write_commit(void)
{
    return write_commit(SLOT_SPAM);
}

int announcement_anon_write_commit(void)
{
    return write_commit(SLOT_ANON);
}

static void write_abort(slot_t slot)
{
    if (s_write_file && s_write_slot == slot) {
        fclose(s_write_file);
        s_write_file = NULL;
    }
    // The aborted write was going straight into the live file, so it is
    // now partial — discard it and fall back to the localized file or silence.
    unlink(SLOTS[slot].file);
    forget_custom_state(slot);
    s_write_got = s_write_total = 0;
    lost_custom();
}

void announcement_write_abort(void)
{
    write_abort(SLOT_SPAM);
}

void announcement_anon_write_abort(void)
{
    write_abort(SLOT_ANON);
}

static int reset_slot(slot_t slot)
{
    if (!s_storage_ready) return PB_FAIL;
    const char *path = SLOTS[slot].file;
    int result = PB_OK;
    if (unlink(path) != 0 && errno != ENOENT) {
        pb_log_warn(TAG, "unlink(%s): %s", path, strerror(errno));
        result = PB_FAIL;
    }
    if (SLOTS[slot].temp) unlink(SLOTS[slot].temp);  // best-effort cleanup of any stale temp
    forget_custom_state(slot);
    lost_custom();
    pb_log_info(TAG, "%s announcement reset (localized/silent takes over)",
                SLOTS[slot].name);
    return result;
}

int announcement_reset(void)
{
    return reset_slot(SLOT_SPAM);
}

int announcement_anon_reset(void)
{
    return reset_slot(SLOT_ANON);
}

bool announcement_is_custom(void)
{
    return custom_size(SLOT_SPAM) > 0;
}

const char *announcement_source(void)
{
    if (custom_size(SLOT_SPAM) > 0)    return "custom";
    if (localized_size(SLOT_SPAM) > 0) return "localized";
    return "none";
}

size_t announcement_length(void)
{
    long sz = custom_size(SLOT_SPAM);
    if (sz > 0) return (size_t)sz;
    sz = localized_size(SLOT_SPAM);
    return sz > 0 ? (size_t)sz : 0;
}

bool announcement_anon_is_custom(void)
{
    return custom_size(SLOT_ANON) > 0;
}

const char *announcement_anon_source(void)
{
    if (custom_size(SLOT_ANON) > 0)    return "custom";
    if (localized_size(SLOT_ANON) > 0) return "localized";
    return "none";
}

size_t announcement_anon_length(void)
{
    long sz = custom_size(SLOT_ANON);
    if (sz > 0) return (size_t)sz;
    sz = localized_size(SLOT_ANON);
    return sz > 0 ? (size_t)sz : 0;
}

bool announcement_anon_available(void)
{
    // An upload writes the recording in place (see write_begin): while it
    // runs, the file is incomplete, so a call meanwhile goes through as if
    // there were no announcement rather than playing half of it.
    if (s_write_file && s_write_slot == SLOT_ANON) return false;
    return announcement_anon_length() > 0;
}

void announcement_anon_remove_localized(void)
{
    char path[PB_DATA_PATH_CAP];
    if (!localized_path(SLOT_ANON, path, sizeof(path), config_ui_lang())) {
        pb_log_warn(TAG,
                    "anonymous announcement path too long; cannot remove "
                    "localized file");
        return;
    }
    if (unlink(path) == 0) {
        pb_log_info(TAG, "localized anonymous announcement removed");
    } else if (errno != ENOENT) {
        pb_log_warn(TAG, "unlink(%s): %s", path, strerror(errno));
    }
}

#if PB_CALL_RECORDING
bool announcement_rec_localized_path(char *out, size_t cap, const char *lang)
{
    return localized_path(SLOT_REC, out, cap, lang);
}

int announcement_rec_open(announcement_src_t *src)
{
    return open_slot(SLOT_REC, src);
}

int announcement_rec_write_begin(size_t total_bytes)
{
    return write_begin(SLOT_REC, total_bytes);
}

int announcement_rec_write_append(const uint8_t *buf, size_t len)
{
    return write_append(SLOT_REC, buf, len);
}

int announcement_rec_write_commit(void)
{
    return write_commit(SLOT_REC);
}

void announcement_rec_write_abort(void)
{
    write_abort(SLOT_REC);
}

int announcement_rec_reset(void)
{
    return reset_slot(SLOT_REC);
}

bool announcement_rec_is_custom(void)
{
    return custom_size(SLOT_REC) > 0;
}

const char *announcement_rec_source(void)
{
    if (custom_size(SLOT_REC) > 0)    return "custom";
    if (localized_size(SLOT_REC) > 0) return "localized";
    return "none";
}

size_t announcement_rec_length(void)
{
    long sz = custom_size(SLOT_REC);
    if (sz > 0) return (size_t)sz;
    sz = localized_size(SLOT_REC);
    return sz > 0 ? (size_t)sz : 0;
}

bool announcement_rec_available(void)
{
    // As for the suppressed-number slot: a notice still being uploaded is
    // incomplete.
    if (s_write_file && s_write_slot == SLOT_REC) return false;
    return announcement_rec_length() > 0;
}
#endif  // PB_CALL_RECORDING
