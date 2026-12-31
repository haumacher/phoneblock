// Implementation of i18n_sync.h: fetch the firmware bundle's manifest (UI
// and mail packs) and the audio channel's (announcement, dialog clips) from
// the CDN, download what the active ui_lang needs with SHA-256
// verification, prune stale-locale files.

#ifndef ESP_PLATFORM
#define _POSIX_C_SOURCE 200809L
#endif

#include "i18n_sync.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>


#include "cJSON.h"


#include "announcement.h"
#include "audio_manifest.h"
#include "config.h"
#include "dialog_manifest.h"
#include "dialog_store.h"
#include "heap_guard.h"
#include "http_util.h"
#include "platform.h"
#ifndef CONFIG_PHONEBLOCK_OTA_BASE_URL
#define CONFIG_PHONEBLOCK_OTA_BASE_URL "https://cdn.phoneblock.net/dongle/firmware"
#endif
#include "scheduler.h"
#include "storage.h"
#include "version_cmp.h"

static const char *TAG = "i18nsync";

#ifdef ESP_PLATFORM

#define SPIFFS_DIR       "/spiffs"
#else
#define SPIFFS_DIR       PHONEBLOCK_DATA_DIR
#endif
#define DOWNLOAD_CHUNK   1024
// Temp file path next to an asset: paths on the device are short, a Linux
// data directory can be anywhere.
#ifdef ESP_PLATFORM
#define TMP_PATH_CAP     80
#else
#define TMP_PATH_CAP     512
#endif
// Manifests are small JSON (the audio channel's, the larger one, holds the
// announcement and the dialog index of 14 locales, a few KB); cap with room for
// more locales and heap-allocate so a growing locale set never smashes the
// task stack. One contiguous block, so not more than needed.
#define MANIFEST_CAP     (12 * 1024)
// Largest UI / mail pack or announcement accepted; the dialog set is bounded
// by its manifest size instead (its tier may be larger on the Linux port).
#define ASSET_MAX_BYTES  ANNOUNCEMENT_MAX_BYTES

static pb_mutex_t *   s_lock = NULL;
static i18n_sync_status_t  s_status;
// A trigger arrived while a pass was running: the state it reacts to (a
// speaker choice, a dropped own dialog set, ...) may have changed after
// that pass looked, so one more pass follows.
static bool                s_rerun;

// ---------------------------------------------------------------------------
// Small helpers.
// ---------------------------------------------------------------------------

const char *i18n_dialog_state_name(i18n_dialog_state_t state)
{
    switch (state) {
    case I18N_DIALOG_PENDING:     return "pending";
    case I18N_DIALOG_DOWNLOADING: return "downloading";
    case I18N_DIALOG_FAILED:      return "failed";
    case I18N_DIALOG_UNAVAILABLE: return "unavailable";
    case I18N_DIALOG_OK:          return "ok";
    case I18N_DIALOG_IDLE:        break;
    }
    return "idle";
}

static void set_dialog_state(i18n_dialog_state_t state, uint32_t bytes, const char *why)
{
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    s_status.dialog_state = state;
    s_status.dialog_bytes = bytes;
    snprintf(s_status.dialog_error, sizeof(s_status.dialog_error), "%s", why ? why : "");
    pb_mutex_unlock(s_lock);
}

static void set_anon_state(i18n_dialog_state_t state)
{
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    s_status.anon_state = state;
    pb_mutex_unlock(s_lock);
}

#if PB_CALL_RECORDING
static void set_rec_notice_state(i18n_dialog_state_t state)
{
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    s_status.rec_notice_state = state;
    pb_mutex_unlock(s_lock);
}

// Whether the localized recording notice (#961) belongs on the device: only
// a recorded dialog plays it, and an own one replaces it.
static bool rec_notice_wanted(void)
{
    return config_ab_dialog() && config_rec_enabled() && config_rec_notice()
        && !announcement_rec_is_custom();
}
#endif

static void set_status(bool ok, const char *lang, const char *err)
{
    if (!s_lock) return;
    pb_mutex_lock(s_lock);
    s_status.ever_ran   = true;
    s_status.last_ok    = ok;
    s_status.last_at_us = pb_monotonic_us();
    strncpy(s_status.lang, lang ? lang : "", sizeof(s_status.lang) - 1);
    s_status.lang[sizeof(s_status.lang) - 1] = '\0';
    if (ok || !err) {
        s_status.last_error[0] = '\0';
    } else {
        strncpy(s_status.last_error, err, sizeof(s_status.last_error) - 1);
        s_status.last_error[sizeof(s_status.last_error) - 1] = '\0';
    }
    pb_mutex_unlock(s_lock);
}



static void bytes_to_hex(const uint8_t *in, size_t n, char *out)
{
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) {
        out[i * 2]     = hex[in[i] >> 4];
        out[i * 2 + 1] = hex[in[i] & 0x0f];
    }
    out[n * 2] = '\0';
}

// SHA-256 of an existing file as lowercase hex, into out[65]. False if the
// file cannot be read.
static bool sha256_file_hex(const char *path, char out[65])
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    pb_sha256_t *sha = pb_sha256_create();
    if (!sha) {
        fclose(f);
        return false;
    }
    uint8_t buf[DOWNLOAD_CHUNK];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        if (pb_sha256_update(sha, buf, n) != PB_OK) {
            fclose(f);
            pb_sha256_destroy(sha);
            return false;
        }
    }
    bool read_ok = !ferror(f);
    fclose(f);
    uint8_t digest[32];
    bool hash_ok = pb_sha256_finish(sha, digest) == PB_OK;
    pb_sha256_destroy(sha);
    if (!hash_ok) return false;
    if (!read_ok) return false;
    bytes_to_hex(digest, sizeof(digest), out);
    return true;
}

// ---------------------------------------------------------------------------
// HTTP GET into a caller buffer (for the small manifest file).
// ---------------------------------------------------------------------------

// *outcome tells a definite 404 from a failure worth retrying
// (http_fetch_classify()); a body that cannot be read in full is RETRY.
static bool http_get_buf(const char *url, char *body, size_t cap,
                         char *err, size_t err_cap,
                         http_fetch_outcome_t *outcome)
{
    *outcome = HTTP_FETCH_RETRY;
    const pb_http_header_t headers[] = {
        { "User-Agent", http_util_user_agent() },
    };
    pb_http_stream_t *stream = NULL;
    int64_t content_len = 0;
    int status = 0;
    heap_guard_note("i18n:fetch");
    int rc = pb_http_stream_open(url, headers, 1, 15000, &stream, &status,
                                 &content_len);
    if (rc != PB_HTTP_OK) {
        snprintf(err, err_cap, "open: %s", pb_http_err_name(rc));
        return false;
    }

    bool ok = false;
    if (status != 200) {
        snprintf(err, err_cap, "HTTP %d", status);
        *outcome = http_fetch_classify(rc, status);
        goto out;
    }
    int total = 0;
    while (total < (int)cap - 1) {
        int n = pb_http_stream_read(stream, body + total, cap - 1 - total);
        if (n <= 0) break;
        total += n;
        if (content_len > 0 && total >= content_len) break;
    }
    body[total] = '\0';
    if (total == 0) {
        snprintf(err, err_cap, "empty body");
    } else if (content_len > 0 && total < content_len) {
        snprintf(err, err_cap, "truncated (%d/%lld)", total,
                 (long long)content_len);
    } else if (content_len <= 0 && total >= (int)cap - 1) {
        snprintf(err, err_cap, "manifest too large");
    } else {
        ok = true;
        *outcome = HTTP_FETCH_OK;
    }
out:
    pb_http_stream_close(stream);
    return ok;
}

// ---------------------------------------------------------------------------
// Streaming asset download → SHA-256 verify → atomic rename into place
// (both platforms).
// ---------------------------------------------------------------------------

// One asset download: `url` into `tmp_path`, SHA-256 checked against
// `expected_sha_hex`, refused beyond `max_bytes`; `final_path` is the file
// the temp supersedes (handed to storage_make_room() so the old copy goes
// first when space is short).
typedef struct {
    const char *url;
    const char *final_path;
    const char *tmp_path;
    const char *expected_sha_hex;
    uint32_t    max_bytes;
} asset_dl_t;

// One download attempt of an asset into its temp file, SHA-256 checked
// (storage_attempt_fn). Removes the temp file again on any failure.
static storage_dl_t download_to_tmp(void *ctx, char *err, size_t err_cap)
{
    const asset_dl_t *a = ctx;
    storage_dl_t result = STORAGE_DL_FAILED;
    int64_t content_length = 0;
    int64_t total = 0;

    storage_file_t out;
    if (!storage_file_open(&out, a->tmp_path)) {
        snprintf(err, err_cap, "fopen %s: %s", a->tmp_path, strerror(errno));
        return STORAGE_DL_FAILED;
    }

    pb_http_stream_t *stream = NULL;
    pb_sha256_t *sha = pb_sha256_create();
    if (!sha) { snprintf(err, err_cap, "sha256 init"); goto out; }

    const pb_http_header_t headers[] = {
        { "User-Agent", http_util_user_agent() },
    };
    int status = 0;
    heap_guard_note("i18n:asset");
    int rc = pb_http_stream_open(a->url, headers, 1, 30000, &stream, &status,
                                 &content_length);
    if (rc != PB_HTTP_OK) {
        snprintf(err, err_cap, "open: %s", pb_http_err_name(rc));
        goto out;
    }
    if (status != 200) { snprintf(err, err_cap, "HTTP %d", status); goto out; }

    if (content_length > 0) {
        if (content_length > a->max_bytes) {
            snprintf(err, err_cap, "asset too large: %lld B", (long long)content_length);
            goto out;
        }
        // The assets have precedence over the community blocklist cache on
        // the shared partition (storage.h).
        storage_make_room((size_t)content_length, a->final_path);
    }

    char buf[DOWNLOAD_CHUNK];
    for (;;) {
        int n = pb_http_stream_read(stream, buf, sizeof(buf));
        if (n < 0) { snprintf(err, err_cap, "read failed at %lld", (long long)total); goto out; }
        if (n == 0) break;
        if (pb_sha256_update(sha, buf, (size_t)n) != PB_OK) {
            snprintf(err, err_cap, "sha256 update failed");
            goto out;
        }
        if (!storage_file_write(&out, buf, (size_t)n)) {
            snprintf(err, err_cap, "fwrite short at %lld: %s",
                     (long long)total, strerror(errno));
            if (errno == ENOSPC) result = STORAGE_DL_FULL;
            goto out;
        }
        total += n;
        if (total > a->max_bytes) {
            snprintf(err, err_cap, "asset too large: over %u B",
                     (unsigned)a->max_bytes);
            goto out;
        }
    }
    pb_http_stream_close(stream);
    stream = NULL;

    if (!storage_file_close(&out)) {
        snprintf(err, err_cap, "close %s: %s", a->tmp_path, strerror(errno));
        if (errno == ENOSPC) result = STORAGE_DL_FULL;
        goto out;
    }

    uint8_t digest[32];
    char got_hex[65];
    if (pb_sha256_finish(sha, digest) != PB_OK) {
        snprintf(err, err_cap, "sha256 finish failed");
        goto out;
    }
    bytes_to_hex(digest, sizeof(digest), got_hex);
    if (strcasecmp(got_hex, a->expected_sha_hex) != 0) {
        snprintf(err, err_cap, "sha mismatch");
        goto out;
    }
    pb_sha256_destroy(sha);
    return STORAGE_DL_OK;

out:
    pb_http_stream_close(stream);
    storage_file_close(&out);
    pb_sha256_destroy(sha);
    unlink(a->tmp_path);
    return result;
}

// `max_bytes`: ASSET_MAX_BYTES, or for the dialog set its size in the
// manifest, which its tier was chosen by.
static bool download_verify_rename(const char *url, const char *final_path,
                                   const char *expected_sha_hex,
                                   uint32_t max_bytes,
                                   char *err, size_t err_cap)
{
    char tmp_path[TMP_PATH_CAP];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", final_path);
    unlink(tmp_path);

    asset_dl_t a = {
        .url              = url,
        .final_path       = final_path,
        .tmp_path         = tmp_path,
        .expected_sha_hex = expected_sha_hex,
        .max_bytes        = max_bytes,
    };
    if (!storage_download(tmp_path, download_to_tmp, &a, err, err_cap)) {
        return false;
    }

    // rename() replaces the live file atomically (LittleFS, a plain
    // filesystem): the old copy stays readable until the new one is in place.
    if (rename(tmp_path, final_path) != 0) {
        snprintf(err, err_cap, "rename: %s", strerror(errno));
        unlink(tmp_path);
        return false;
    }
    pb_log_info(TAG, "downloaded → %s", final_path);

    return true;
}

// ---------------------------------------------------------------------------
// Prune localized files that are not for `keep_lang`.
// ---------------------------------------------------------------------------

// True if `name` is "<prefix><lang><suffix>" for some lang != keep_lang.
static bool is_stale_localized(const char *name, const char *prefix,
                               const char *suffix, const char *keep_lang)
{
    size_t pn = strlen(prefix), sn = strlen(suffix), nn = strlen(name);
    if (nn <= pn + sn) return false;
    if (strncmp(name, prefix, pn) != 0) return false;
    if (strcmp(name + nn - sn, suffix) != 0) return false;
    size_t lang_len = nn - pn - sn;
    return !(lang_len == strlen(keep_lang) &&
             strncmp(name + pn, keep_lang, lang_len) == 0);
}

static void prune_stale(const char *keep_lang)
{
    DIR *d = opendir(SPIFFS_DIR);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        // readdir yields the basename; match against the localized
        // announcement / mail-pack naming. The user-uploaded custom file
        // "announcement.alaw" has no "-<lang>" and never matches. The
        // suppressed-number slot (#847) needs care: its localized files are
        // "announcement-anon-<lang>.alaw", but the user's own recording
        // "announcement-anon.alaw" would look like the spam announcement of a
        // language "anon" — it is never pruned. The recording notice (#961)
        // is the same case with "rec".
        bool anon_custom =
            strncmp(e->d_name, "announcement-anon.",
                    sizeof("announcement-anon.") - 1) == 0;
        bool rec_custom =
            strncmp(e->d_name, "announcement-rec.",
                    sizeof("announcement-rec.") - 1) == 0;
        bool stale = !anon_custom && !rec_custom && (
            (strncmp(e->d_name, "announcement-anon-",
                     sizeof("announcement-anon-") - 1) != 0 &&
             strncmp(e->d_name, "announcement-rec-",
                     sizeof("announcement-rec-") - 1) != 0 &&
             is_stale_localized(e->d_name, "announcement-", ".alaw", keep_lang)) ||
            is_stale_localized(e->d_name, "announcement-anon-", ".alaw", keep_lang) ||
            is_stale_localized(e->d_name, "announcement-rec-", ".alaw", keep_lang) ||
            is_stale_localized(e->d_name, "mail-", ".json", keep_lang) ||
            is_stale_localized(e->d_name, "ui-", ".json", keep_lang) ||
            // Temp files a download interrupted by a reboot left behind, of
            // any locale (an empty keep_lang matches every one): nothing else
            // ever removes them, and they hold space for good.
            is_stale_localized(e->d_name, "announcement-", ".alaw.tmp", "") ||
            is_stale_localized(e->d_name, "announcement-anon-", ".alaw.tmp", "") ||
            is_stale_localized(e->d_name, "announcement-rec-", ".alaw.tmp", "") ||
            is_stale_localized(e->d_name, "mail-", ".json.tmp", "") ||
            is_stale_localized(e->d_name, "ui-", ".json.tmp", "") ||
            is_stale_localized(e->d_name, "dialog-", ".alaw.tmp", "") ||
            is_stale_localized(e->d_name, "dialog-", ".json.tmp", ""));
        if (stale) {
            // Sized for SPIFFS_DIR + '/' + a full dirent name so the
            // formatted path can never be truncated (-Wformat-truncation).
            char path[sizeof(SPIFFS_DIR) + sizeof(e->d_name)];
            snprintf(path, sizeof(path), "%s/%s", SPIFFS_DIR, e->d_name);
            if (unlink(path) == 0) {
                pb_log_info(TAG, "pruned stale asset %s", e->d_name);
            }
        }
    }
    closedir(d);
}

// ---------------------------------------------------------------------------
// Download one manifest asset into final_path (skip if the on-disk SHA already
// matches). The asset is stored under the ui_lang name regardless of which
// fallback locale it came from — the device keeps exactly one file per kind.
// ---------------------------------------------------------------------------

static bool download_asset(cJSON *asset, const char *kind, const char *base_url,
                           const char *final_path, char *err, size_t err_cap)
{
    cJSON *jpath = cJSON_GetObjectItem(asset, "path");
    cJSON *jsha  = cJSON_GetObjectItem(asset, "sha256");
    if (!cJSON_IsString(jpath) || !cJSON_IsString(jsha) ||
        strlen(jsha->valuestring) != 64) {
        snprintf(err, err_cap, "%s: bad asset entry", kind);
        return false;
    }

    char on_disk[65];
    if (sha256_file_hex(final_path, on_disk) &&
        strcasecmp(on_disk, jsha->valuestring) == 0) {
        pb_log_info(TAG, "%s up to date", kind);
        return true;   // already have exactly this content
    }

    char url[256];
    snprintf(url, sizeof(url), "%s/%s", base_url, jpath->valuestring);
    // No log here: run_once() reports a failed kind in one WARN line.
    return download_verify_rename(url, final_path, jsha->valuestring, ASSET_MAX_BYTES,
                                  err, err_cap);

}

// The localized announcement from the audio channel: the first locale of
// `chain` that has one (audio_manifest_announcement()), stored under
// final_path whichever locale it came from. Without any, the stale file goes;
// the SIP call path decides how an empty source is handled.
static bool sync_announcement(const cJSON *assets, const char *kind,
                              const char *base_url, const char *final_path,
                              const char **chain, int chain_n,
                              char *err, size_t err_cap)
{
    audio_asset_t a;
    bool found;
    uint32_t max_bytes;
    if (strcmp(kind, "announcement_anon") == 0) {
        found = audio_manifest_announcement_anon(assets, chain, chain_n, &a);
        max_bytes = ANNOUNCEMENT_ANON_MAX_BYTES;
#if PB_CALL_RECORDING
    } else if (strcmp(kind, "announcement_rec") == 0) {
        found = audio_manifest_announcement_rec(assets, chain, chain_n, &a);
        max_bytes = ANNOUNCEMENT_REC_MAX_BYTES;
#endif
    } else {
        found = audio_manifest_announcement(assets, chain, chain_n, &a);
        max_bytes = ASSET_MAX_BYTES;
    }
    if (!found) {
        unlink(final_path);
        return true;
    }
    if (a.lang != chain[0]) {
        pb_log_info(TAG, "%s: no '%s', falling back to '%s'", kind, chain[0], a.lang);
    }
    char on_disk[65];
    if (sha256_file_hex(final_path, on_disk) && strcasecmp(on_disk, a.sha256) == 0) {
        pb_log_info(TAG, "%s up to date", kind);
        return true;
    }
    char url[256];
    snprintf(url, sizeof(url), "%s/%s", base_url, a.path);
    return download_verify_rename(url, final_path, a.sha256, max_bytes,
                                  err, err_cap);
}

// The dialog clip set (#429), kept only while ab_mode is "dialog", in two
// steps (dialog_manifest.h): the index of the first locale of `chain` that
// has one, kept as dialog-speakers.json (downloaded only when its SHA-256
// changed), then from it the set of the chosen speaker (config
// dialog_speaker, or the locale's default) in the largest size tier within
// the partition's dialog budget (storage_dialog_budget()). One file, stored
// under the locale's name, its clip table in the header. The index line
// marks it complete only once the file is verified, in place and its header
// valid (dialog_store.h). Any other set on the device goes first, so the
// partition holds one set at a time; another tier or speaker of the same
// locale replaces the file like a new release does — delete-first, the old
// file removed before the download, so the set never needs room for two
// copies. The file is a rarely written asset like the announcement whose
// place it takes: download_verify_rename() claims its room ahead of the
// community blocklist.
//
// The user's own set (DIALOG_OWN_LANG) is never replaced: while it is on
// the device only the index is kept current, for the web UI's speaker list.
static bool sync_dialog(const cJSON *assets, const char *base_url,
                        const char **chain, int chain_n,
                        char *err, size_t err_cap)
{
    if (!config_ab_dialog()) {
        set_dialog_state(I18N_DIALOG_IDLE, 0, NULL);
        int removed = dialog_store_remove_all();
        if (removed > 0) {
            pb_log_info(TAG, "announcement mode — %d dialog file(s) removed", removed);
        }
        return true;
    }

    // An own set is being uploaded (web.c): its file and index are the
    // upload's until it ends; the next pass looks again.
    if (dialog_store_upload_active()) {
        pb_log_info(TAG, "dialog: own set upload in progress — set left alone");
        return true;
    }
    bool own = dialog_store_has_own();
    char spk_path[DIALOG_STORE_PATH_CAP];
    dialog_store_speakers_path(spk_path, sizeof(spk_path));
    char url[256];
    char on_disk[65];

    // Step 1: the locale's index.
    audio_asset_t ix;
    if (!dialog_manifest_index(assets, chain, chain_n, &ix)) {
        unlink(spk_path);
        if (own) {
            set_dialog_state(I18N_DIALOG_OK, 0, NULL);
            return true;
        }
        dialog_store_remove_all();
        set_dialog_state(I18N_DIALOG_UNAVAILABLE, 0, chain[0]);
        pb_log_warn(TAG, "dialog mode, but the audio channel has no dialog index "
                         "for '%s' or its fallbacks — calls are hung up without audio",
                    chain[0]);
        return true;   // nothing to fetch: not a failed pass
    }
    if (strcmp(ix.lang, chain[0]) != 0) {
        pb_log_info(TAG, "dialog: no set for '%s', using '%s'", chain[0], ix.lang);
    }
    if (!(sha256_file_hex(spk_path, on_disk) && strcasecmp(on_disk, ix.sha256) == 0)) {
        snprintf(url, sizeof(url), "%s/%s", base_url, ix.path);
        if (!download_verify_rename(url, spk_path, ix.sha256, ix.bytes, err, err_cap)) {
            set_dialog_state(I18N_DIALOG_FAILED, 0, err);
            return false;
        }
    }

    // The clip table is ~1.3 KB: on the heap, not the scheduler stack that
    // the TLS session of the download needs.
    dialog_set_t *have = malloc(sizeof(*have));
    char *text = dialog_store_read_speakers();
    cJSON *index = text ? cJSON_Parse(text) : NULL;
    free(text);
    bool ok = true;
    if (!have) {
        snprintf(err, err_cap, "dialog: out of memory");
        ok = false;
        goto out;
    }

    if (own && dialog_store_claim_own()) {
        pb_log_info(TAG, "own dialog set active — CDN set not fetched");
        set_dialog_state(I18N_DIALOG_OK, 0, NULL);
        goto out;
    }
    if (!index) {
        snprintf(err, err_cap, "dialog: index of '%s' is not JSON", ix.lang);
        ok = false;
        goto out;
    }

    // Step 2: the speaker's set.
    uint64_t budget = storage_dialog_budget();
    // No speaker yet (or since a ui_lang change), or one this locale does
    // not have: one of its speakers at random (dialog_manifest.h), kept from
    // then on — so the fleet does not all sound alike.
    bool repicked = false;
    const char *speaker = dialog_index_resolve_speaker(
        index, config_dialog_speaker(), pb_random_u32(), &repicked);
    char picked[DIALOG_SPEAKER_CAP] = "";
    if (repicked) {
        snprintf(picked, sizeof(picked), "%s", speaker);
        pb_log_info(TAG, "dialog: speaker '%s' picked at random for '%s'", picked, ix.lang);
        if (config_set_dialog_speaker(picked) != 0) {
            pb_log_warn(TAG, "dialog: could not store the speaker pick '%s'", picked);
        }
        speaker = picked;
    }
    if (!speaker) speaker = "";
    dialog_manifest_set_t want;
    dialog_pick_t pick = dialog_index_select(index, speaker, budget, &want);
    if (pick == DIALOG_PICK_NONE) {
        dialog_store_drop_index();
        dialog_store_remove_others(NULL);
        pb_log_warn(TAG, "dialog mode, but the '%s' dialog index has no set within "
                         "%llu bytes — calls are hung up without audio",
                    ix.lang, (unsigned long long)budget);
        set_dialog_state(I18N_DIALOG_UNAVAILABLE, 0, ix.lang);
        goto out;   // nothing to fetch: not a failed pass
    }
    if (pick != DIALOG_PICK_CHOSEN) {
        // The speaker is in the index (resolved above), but none of its
        // tiers fits this partition: a publishing gap, the default's set
        // stands in.
        pb_log_warn(TAG, "dialog: speaker '%s' has no '%s' set within %llu bytes, "
                         "using the default speaker '%s'", speaker, ix.lang,
                    (unsigned long long)budget, want.speaker);
    }
    want.lang = ix.lang;

    char path[DIALOG_STORE_PATH_CAP];
    dialog_store_file_path(path, sizeof(path), want.lang);
    bool file_ok = sha256_file_hex(path, on_disk) &&
                   strcasecmp(on_disk, want.sha256) == 0;
    bool index_ok = dialog_store_load(have) && strcmp(have->lang, want.lang) == 0 &&
                    strcmp(have->speaker, want.speaker) == 0;
    if (file_ok && index_ok) {
        pb_log_info(TAG, "dialog clip set '%s/%s' (%lu B) up to date", want.lang,
                    want.speaker, (unsigned long)want.bytes);
        set_dialog_state(I18N_DIALOG_OK, 0, NULL);
        goto out;
    }

    dialog_store_drop_index();
    int removed = dialog_store_remove_others(want.lang);
    if (removed > 0) {
        pb_log_info(TAG, "dialog: %d file(s) of another set removed", removed);
    }
    if (!file_ok) {
        // Delete-first: without the index the old set (another release,
        // tier or speaker of this locale) is unusable from here on anyway,
        // and keeping it through the download would make the set need room
        // for two copies (storage_budget.h, the M tier). Its leftover temp
        // went with dialog_store_remove_others(). A failed download leaves
        // no set; the next sync retries.
        unlink(path);
        set_dialog_state(I18N_DIALOG_DOWNLOADING, want.bytes, NULL);
        snprintf(url, sizeof(url), "%s/%s", base_url, want.path);
        if (!download_verify_rename(url, path, want.sha256, want.bytes, err, err_cap)) {
            ok = false;
            goto out;
        }
    }
    // Verified, so a bad header is a publishing error, not a transfer one:
    // the file stays (a new download would bring the same bytes), unused.
    if (!dialog_store_read_file(want.lang, have)) {
        if (errno == ENOMEM) {
            // The heap, not the file: the next pass reads it again (#770).
            snprintf(err, err_cap, "dialog: out of memory reading the '%s' clip table",
                     want.lang);
        } else {
            snprintf(err, err_cap, "dialog: '%s' set has a malformed clip table, unusable",
                     want.lang);
        }
        ok = false;
        goto out;
    }
    if (dialog_store_write_index(want.lang, want.speaker) != PB_OK) {
        snprintf(err, err_cap, "dialog: index write failed");
        ok = false;
        goto out;
    }
    pb_log_info(TAG, "dialog clip set '%s/%s' complete (%lu B, %s)", want.lang,
                want.speaker, (unsigned long)want.bytes, want.path);
    set_dialog_state(I18N_DIALOG_OK, 0, NULL);
out:
    if (!ok) set_dialog_state(I18N_DIALOG_FAILED, 0, err);
    cJSON_Delete(index);
    free(have);
    return ok;
}

// Download a single asset of `kind` (ui / mail) for the first locale
// in `chain` (ui_lang → en → de) whose manifest entry has it, storing it under
// final_path. Fetching only ONE file — the fallback is over which locale's
// content to pick, not over how many are kept. If no chain locale offers it,
// remove any stale file and treat as success (that content is unavailable, the
// caller's compiled/inline fallback or silence takes over).
static bool sync_kind_chain(cJSON *assets, const char *kind, const char *base_url,
                            const char *final_path, const char **chain, int chain_n,
                            char *err, size_t err_cap)
{
    for (int i = 0; i < chain_n; i++) {
        cJSON *lo = cJSON_GetObjectItem(assets, chain[i]);
        cJSON *asset = cJSON_IsObject(lo) ? cJSON_GetObjectItem(lo, kind) : NULL;
        if (cJSON_IsObject(asset)) {
            if (i > 0) pb_log_info(TAG, "%s: no '%s', falling back to '%s'",
                                kind, chain[0], chain[i]);
            return download_asset(asset, kind, base_url, final_path, err, err_cap);
        }
    }
    unlink(final_path);   // not offered in any chain locale → serve fallback
    return true;
}

// ---------------------------------------------------------------------------
// Run-loop.
// ---------------------------------------------------------------------------

// Fetches and parses the manifest at `url`. NULL (err set) if it cannot be
// fetched or is not JSON; *outcome then says whether the server reported it
// missing (HTTP_FETCH_ABSENT, logged by the caller) or the fetch may pass
// later (HTTP_FETCH_RETRY, logged here).
static cJSON *fetch_manifest(const char *url, char *err, size_t err_cap,
                             http_fetch_outcome_t *outcome)
{
    *outcome = HTTP_FETCH_RETRY;
    char *buf = malloc(MANIFEST_CAP);
    if (!buf) {
        snprintf(err, err_cap, "out of memory");
        return NULL;
    }
    if (!http_get_buf(url, buf, MANIFEST_CAP, err, err_cap, outcome)) {
        if (*outcome != HTTP_FETCH_ABSENT) {
            pb_log_warn(TAG, "manifest fetch %s: %s", url, err);
        }
        free(buf);
        return NULL;
    }
    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!root) {
        snprintf(err, err_cap, "manifest parse");
        *outcome = HTTP_FETCH_RETRY;
    }
    return root;
}

// The bundle of this firmware is not on the CDN (#673): said once per boot,
// later passes only at INFO.
static bool s_bundle_absent_warned;

static void run_once(void)
{
    const char *lang = config_ui_lang();   // validated, safe for URLs/paths
    // i18n is keyed by the release TAG. A release build reports its exact tag
    // (version.txt), e.g. "1.5.0" or "1.5.0-rc2" or "1.6.0-rc1" — each gets its
    // own bundle (an rc must be able to ship new strings). A dev build reports
    // git-describe, "<tag>-<N>-g<hash>[-dirty]"; we strip only that dev suffix
    // so it reuses its tag's bundle instead of needing a publish per commit.
    // release.sh publishes i18n under the same tag (VERSION).
    char tag[48];
    strncpy(tag, pb_firmware_version(), sizeof(tag) - 1);
    tag[sizeof(tag) - 1] = '\0';
    version_release_tag(tag);   // in-place strip of the git-describe dev suffix
    char base[160];
    snprintf(base, sizeof(base), "%s/%s/i18n",
             CONFIG_PHONEBLOCK_OTA_BASE_URL, tag);
    char err[64] = "";

    // Switched to announcement mode: the dialog clips go right away, even if
    // the CDN cannot be reached this time (sync_dialog() repeats it).
    if (!config_ab_dialog()) {
        int removed = dialog_store_remove_all();
        if (removed > 0) {
            pb_log_info(TAG, "announcement mode — %d dialog file(s) removed", removed);
        }
    }

    // The announcement has NO embedded fallback (a missing recording means the
    // device answers silently), so we try to salvage SOME speech with a
    // download-time chain: prefer the active ui_lang, then English, then German
    // recording. Whichever is chosen is stored under the ui_lang name, so only
    // ONE announcement ever lives on the device (announcement.c reads it).
    const char *ann_chain[3];
    int acn = 0;
    ann_chain[acn++] = lang;
    if (strcmp(lang, "en") != 0) ann_chain[acn++] = "en";
    if (strcmp(lang, "de") != 0) ann_chain[acn++] = "de";

    // Sized for the platform's data directory; a path that does not fit
    // (a Linux PHONEBLOCK_DATA_DIR too long) is an error, never a truncated
    // name that would write somewhere else.
    char ann_path[PB_DATA_PATH_CAP], ann_anon_path[PB_DATA_PATH_CAP];
    char mail_path[PB_DATA_PATH_CAP];
    char ui_path[PB_DATA_PATH_CAP];
#if PB_CALL_RECORDING
    char ann_rec_path[PB_DATA_PATH_CAP];
#endif
    if (!announcement_localized_path(ann_path, sizeof(ann_path), lang)
            || !announcement_anon_localized_path(ann_anon_path,
                                                  sizeof(ann_anon_path), lang)
#if PB_CALL_RECORDING
            || !announcement_rec_localized_path(ann_rec_path,
                                                sizeof(ann_rec_path), lang)
#endif
            || !i18n_sync_mail_path(mail_path, sizeof(mail_path), lang)
            || !i18n_sync_ui_path(ui_path, sizeof(ui_path), lang)) {
        pb_log_warn(TAG, "data directory path too long for the language files "
                    "(%d bytes per path): %s", PB_DATA_PATH_CAP, SPIFFS_DIR);
        set_status(false, lang, "data path too long");
        return;
    }

    // Prune the PREVIOUS locale's assets BEFORE downloading the new ones. The
    // storage partition (~640 KB, shared with the blocklist) cannot hold two
    // locales at once — an announcement alone is ~80-96 KB — so downloading
    // first and pruning last overflowed the partition mid-switch (fwrite short), which
    // left the new UI/mail pack half-written and falling back to English. Now
    // peak usage is one locale's assets. On-disk SHAs matching the manifest are
    // still skipped inside sync_kind_chain, so a no-op re-sync re-downloads
    // nothing. (A crash between prune and download self-heals on the next sync;
    // meanwhile the embedded English UI/mail and silent announcement cover it.)
    prune_stale(lang);

    // The user's own recorded announcement supersedes the localized one
    // (announcement_open() prefers it), so while there is one the localized
    // file is dead weight on the shared storage partition — up to 96 KB that
    // the community blocklist and a re-recording need more (#542). Neither
    // kept nor downloaded; announcement.c asks for a sync when the user's
    // recording goes away.
    //
    // The dialog (#429) supersedes it the same way: a call in dialog mode
    // never plays it, and its space is what the clip set needs. Switching
    // back to announcement mode brings it back on the sync the switch
    // triggers.
    bool custom_ann = announcement_is_custom();
    bool custom_anon = announcement_anon_is_custom();
    bool dialog_mode = config_ab_dialog();
    bool anon_blocked_by_dialog = dialog_mode && storage_anon_dialog_exclusive();
    bool anon_announcement_on = config_anon_announce() && !anon_blocked_by_dialog;
    if ((custom_ann || dialog_mode) && unlink(ann_path) == 0) {
        pb_log_info(TAG, "%s — localized announcement removed",
                    custom_ann ? "own announcement active" : "dialog mode");
    }
    // On large storage the anonymous slot can serve calls in dialog mode.
    // On small storage dialog mode takes precedence, so its localized file
    // is not kept or downloaded while that mode is active.
    if (!anon_announcement_on || custom_anon) set_anon_state(I18N_DIALOG_IDLE);
    if ((!anon_announcement_on || custom_anon) &&
        unlink(ann_anon_path) == 0) {
        pb_log_info(TAG, "%s — localized anonymous announcement removed",
                    custom_anon ? "own anonymous announcement active"
                    : anon_blocked_by_dialog ? "dialog mode takes precedence"
                    : "option off");
    }
#if PB_CALL_RECORDING
    bool rec_notice = rec_notice_wanted();
    if (!rec_notice) {
        set_rec_notice_state(I18N_DIALOG_IDLE);
        if (unlink(ann_rec_path) == 0) {
            pb_log_info(TAG, "%s — localized recording notice removed",
                        announcement_rec_is_custom() ? "own recording notice active"
                                                     : "not in use");
        }
    }
#endif

    // Download order is chosen for perceived responsiveness: the UI pack FIRST
    // (a browser waiting on the language switch re-renders as soon as it lands,
    // ~24 KB), then the small mail pack, and the big audio files
    // LAST — it is only needed on the next answered call, so it must not delay
    // the visible UI update.
    //
    // Mail and UI packs both have an embedded ENGLISH fallback (mail_i18n.c /
    // web.c), so they download ONLY the active locale's pack — no en/de chain.
    // If it isn't published, download nothing and use the embedded English. (A
    // chain fallback would pull German for a missing locale, contradicting the
    // English fallback.) en itself is embedded, so downloading it is redundant
    // but harmless — the manifest publishes every locale uniformly.
    //
    // The packs come from this firmware's bundle; the audio below from the
    // audio channel. Either one failing leaves the other to run.
    const char *single_chain[1] = { lang };
    bool ok = true;
    char url[256];
    snprintf(url, sizeof(url), "%s/manifest.json", base);
    http_fetch_outcome_t outcome;
    cJSON *root = fetch_manifest(url, err, sizeof(err), &outcome);
    cJSON *assets = root ? cJSON_GetObjectItem(root, "assets") : NULL;
    if (!root && outcome == HTTP_FETCH_ABSENT) {
        // No bundle published for this firmware (a dev build, typically):
        // nothing to sync, not a failure. Retrying every few minutes would
        // only poll the CDN for a file that will not appear; the daily
        // re-check picks it up if it is published later. The packs on the
        // device stay as they are, otherwise the embedded English is used.
        // The audio below does not depend on the bundle.
        if (!s_bundle_absent_warned) {
            s_bundle_absent_warned = true;
            pb_log_warn(TAG, "no UI/mail language pack bundle for firmware %s "
                        "(%s: %s), using the built-in English texts",
                        pb_firmware_version(), url, err);
        } else {
            pb_log_info(TAG, "still no language pack bundle at %s", url);
        }
        err[0] = '\0';
    } else if (!cJSON_IsObject(assets)) {
        if (root) {
            pb_log_warn(TAG, "manifest has no assets object");
            snprintf(err, sizeof(err), "no assets");
        }
        ok = false;
    } else {
        if (!sync_kind_chain(assets, "ui", base, ui_path, single_chain, 1,
                             err, sizeof(err))) {
            pb_log_warn(TAG, "ui pack sync: %s", err);
            ok = false;
        }
        char err2[64] = "";
        if (!sync_kind_chain(assets, "mail", base, mail_path, single_chain, 1,
                             err2, sizeof(err2))) {
            pb_log_warn(TAG, "mail pack sync: %s", err2);
            if (ok) { ok = false; snprintf(err, sizeof(err), "%s", err2); }
        }
    }
    cJSON_Delete(root);

    // The audio — announcement and dialog clips — from the audio channel,
    // versioned by its format, not by this firmware (audio_manifest.h).
    // Without it the files on the device stay as they are: a CDN hiccup must
    // not silence the bot.
    char abase[160];
    snprintf(abase, sizeof(abase), "%s/audio/v%d", CONFIG_PHONEBLOCK_OTA_BASE_URL,
             AUDIO_FORMAT_VERSION);
    snprintf(url, sizeof(url), "%s/manifest.json", abase);
    char err3[64] = "";
    cJSON *aroot = fetch_manifest(url, err3, sizeof(err3), &outcome);
    if (!aroot && outcome == HTTP_FETCH_ABSENT) {
        // Unlike the bundle, the audio channel is always published: missing,
        // it is a CDN fault, retried like any other.
        pb_log_warn(TAG, "manifest fetch %s: %s", url, err3);
    }
    const cJSON *aassets = audio_manifest_assets(aroot);
    if (!aassets) {
        if (aroot) {
            snprintf(err3, sizeof(err3), "audio manifest: not format %d",
                     AUDIO_FORMAT_VERSION);
            pb_log_warn(TAG, "%s", err3);
        }
        if (ok) { ok = false; snprintf(err, sizeof(err), "%s", err3); }
        if (anon_announcement_on && !custom_anon) set_anon_state(I18N_DIALOG_FAILED);
#if PB_CALL_RECORDING
        if (rec_notice) set_rec_notice_state(I18N_DIALOG_FAILED);
#endif
        if (dialog_mode) {
            // err3 alone: the 64-byte reason has no room for a prefix, and
            // the UI already says it is the dialog set that failed.
            set_dialog_state(I18N_DIALOG_FAILED, 0,
                             err3[0] ? err3 : "audio channel unreadable");
        }
    } else {
        // The announcement has no embedded fallback (silence), so it uses
        // the [ui_lang, en, de] chain built above; downloaded after the
        // packs (bigger, least time-critical).
        if (!custom_ann && !dialog_mode &&
            !sync_announcement(aassets, "announcement", abase, ann_path, ann_chain, acn,
                               err3, sizeof(err3))) {
            pb_log_warn(TAG, "announcement sync: %s", err3);
            if (ok) { ok = false; snprintf(err, sizeof(err), "%s", err3); }
        }
        if (anon_announcement_on && !custom_anon) {
            if (!sync_announcement(aassets, "announcement_anon", abase,
                                   ann_anon_path, ann_chain, acn,
                                   err3, sizeof(err3))) {
                pb_log_warn(TAG, "anonymous announcement sync: %s", err3);
                if (ok) { ok = false; snprintf(err, sizeof(err), "%s", err3); }
                set_anon_state(I18N_DIALOG_FAILED);
            } else {
                // sync_announcement() succeeds without a file when no locale
                // of the chain has one (it removes the stale file then).
                set_anon_state(access(ann_anon_path, F_OK) == 0
                               ? I18N_DIALOG_OK : I18N_DIALOG_UNAVAILABLE);
            }
        }
#if PB_CALL_RECORDING
        if (rec_notice) {
            if (!sync_announcement(aassets, "announcement_rec", abase,
                                   ann_rec_path, ann_chain, acn,
                                   err3, sizeof(err3))) {
                pb_log_warn(TAG, "recording notice sync: %s", err3);
                if (ok) { ok = false; snprintf(err, sizeof(err), "%s", err3); }
                set_rec_notice_state(I18N_DIALOG_FAILED);
            } else {
                set_rec_notice_state(access(ann_rec_path, F_OK) == 0
                                     ? I18N_DIALOG_OK : I18N_DIALOG_UNAVAILABLE);
            }
        }
#endif
        // The dialog clips last: only needed on a call, and only in dialog
        // mode (otherwise this removes them). Same [ui_lang, en, de] chain
        // as the announcement, whose place they take.
        char err4[64] = "";
        if (!sync_dialog(aassets, abase, ann_chain, acn, err4, sizeof(err4))) {
            pb_log_warn(TAG, "dialog clip sync: %s", err4);
            if (ok) { ok = false; snprintf(err, sizeof(err), "%s", err4); }
        }
    }
    cJSON_Delete(aroot);
    set_status(ok, lang, ok ? NULL : err);
    if (ok) pb_log_info(TAG, "i18n assets in sync for '%s'", lang);
}

// ---------------------------------------------------------------------------
// Public API.
// ---------------------------------------------------------------------------

void i18n_sync_init(void)
{
    if (s_lock) return;
    memset(&s_status, 0, sizeof(s_status));
    s_lock = pb_mutex_create();
}

bool i18n_sync_run(void)
{
    if (!s_lock) return false;
    pb_mutex_lock(s_lock);
    s_status.running = true;
    pb_mutex_unlock(s_lock);

    run_once();

    pb_mutex_lock(s_lock);
    s_status.running = false;
    bool ok = s_status.last_ok;
    bool rerun = s_rerun;
    s_rerun = false;
    pb_mutex_unlock(s_lock);
    if (rerun) scheduler_request_i18n_sync();
    return ok;
}

bool i18n_sync_trigger_now(void)
{
    if (!s_lock) return false;
    // Outside the lock: it looks at the file system.
    bool anon_due = config_anon_announce() && !announcement_anon_is_custom();
#if PB_CALL_RECORDING
    bool rec_notice_due = rec_notice_wanted();
#endif
    pb_mutex_lock(s_lock);
    bool running = s_status.running;
    if (running) s_rerun = true;
    // A change the dialog reacts to (speaker, locale, own set dropped): until
    // the pass gets there, the UI says a download is due rather than failed.
    if (config_ab_dialog() && s_status.dialog_state != I18N_DIALOG_DOWNLOADING) {
        s_status.dialog_state = I18N_DIALOG_PENDING;
        s_status.dialog_error[0] = '\0';
    }
    // Same for the suppressed-number announcement (#847): turning the option
    // on or switching the language makes a download due.
    if (anon_due) s_status.anon_state = I18N_DIALOG_PENDING;
#if PB_CALL_RECORDING
    if (rec_notice_due) s_status.rec_notice_state = I18N_DIALOG_PENDING;
#endif
    pb_mutex_unlock(s_lock);
    if (running) return false;
    return scheduler_request_i18n_sync();
}

void i18n_sync_snapshot(i18n_sync_status_t *out)
{
    if (!out) return;
    if (!s_lock) { memset(out, 0, sizeof(*out)); return; }
    pb_mutex_lock(s_lock);
    *out = s_status;
    pb_mutex_unlock(s_lock);
}

bool i18n_sync_ui_path(char *out, size_t cap, const char *lang)
{
    int n = snprintf(out, cap, "%s/ui-%s.json", SPIFFS_DIR, lang ? lang : "");
    return n >= 0 && (size_t)n < cap;
}

bool i18n_sync_mail_path(char *out, size_t cap, const char *lang)
{
    int n = snprintf(out, cap, "%s/mail-%s.json", SPIFFS_DIR, lang ? lang : "");
    return n >= 0 && (size_t)n < cap;
}

bool i18n_sync_have_ui_pack(const char *lang)
{
    if (!lang || !*lang) return false;
    char path[PB_DATA_PATH_CAP];
    if (!i18n_sync_ui_path(path, sizeof(path), lang)) return false;
    struct stat st;
    return stat(path, &st) == 0 && st.st_size > 0;
}
