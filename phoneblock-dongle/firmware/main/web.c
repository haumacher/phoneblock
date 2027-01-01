#include "web.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"   // heap_caps_get_largest_free_block
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"       // esp_restart
#include "esp_wifi.h"         // esp_wifi_restore for factory-reset
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"     // INET_ADDRSTRLEN
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "cJSON.h"

#include "announcement.h"
#include "call_rec_cfg.h"
#if PB_CALL_RECORDING
#include "call_rec.h"
#include <fcntl.h>
#endif
#include "chip_temp.h"
#include "api.h"
#include "blocklist_sync.h"
#include "carddav_sync.h"
#include "i18n_sync.h"
#include "storage.h"
#include "config.h"
#include "dialog_manifest.h"
#include "dialog_store.h"
#include "board_hw.h"
#ifdef ESP_PLATFORM
#include "board.h"
#include "chip_family.h"
#include "status_led.h"
#endif
#include "display.h"
#if DISPLAY_PRESENT
#include "display_model.h"
#endif
#include "heap_guard.h"
#include "hostname.h"
#include "firmware_update.h"
#include "log_capture.h"
#include "mail.h"
#include "mail_rcpt.h"
#include "name_filter.h"
#include "platform.h"
#include "rtp.h"
#include "scheduler.h"
#include "sip_register.h"
#include "sip_parse.h"   // is_known_contact() for the "a contact is never spam" rule
#include "stats.h"
#include "sync.h"
#include "strbuf.h"
#include "time_sync.h"
#include "tr064.h"
#include "tr064_parse.h"
#include "web_auth.h"
#include "web_access.h"
#include "webhook.h"
#include "webhook_list.h"
#ifdef ESP_PLATFORM
#include "wifi.h"
#else
#include "link.h"
#endif
#include "web_http.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static const char *TAG = "web";

static web_http_server_t *s_server = NULL;
#ifdef ESP_PLATFORM
static uint16_t s_web_port = 80;
#else
static uint16_t s_web_port = 8080;
#endif
static char s_web_bind_address[64];

// Gate handlers behind the home network check and the SSO session cookie.
// A client from outside always gets a 403 (#896). With the gate disabled
// (config_auth_enabled() == false) every other one passes; once activated
// they bounce unauthenticated callers either to "/" (HTML
// — index.html itself renders the in-page login state) or to a 401
// (API). The do/while wrapper keeps the macro safe inside an
// if/else without braces.
//
// These macros also carry the heap sentinel's breadcrumb: every handler opens
// with one of them, which makes them the only central "a request is being
// served" hook short of touching each handler individually. See heap_guard.h.
#define REQUIRE_AUTH_HTML(req) do { \
    heap_guard_note("http:html"); \
    if (!web_auth_required((req), false)) return WEB_HTTP_OK; \
} while (0)
#define REQUIRE_AUTH_API(req) do { \
    heap_guard_note("http:api"); \
    if (!web_auth_required((req), true)) return WEB_HTTP_OK; \
} while (0)
// For the API routes behind the start page (#890): as REQUIRE_AUTH_API, but
// with the level "Settings only" also open without a login on the home
// network. VIEW only shows; ACTION changes something and is refused while the
// start page is read-only. Every other route stays at REQUIRE_AUTH_API.
#define REQUIRE_START_VIEW(req) do { \
    heap_guard_note("http:api"); \
    if (!web_auth_start_page((req), false)) return WEB_HTTP_OK; \
} while (0)
#define REQUIRE_START_ACTION(req) do { \
    heap_guard_note("http:api"); \
    if (!web_auth_start_page((req), true)) return WEB_HTTP_OK; \
} while (0)
// For the routes that need no login: they still answer the home network
// only. See docs/network-access-control.md.
#define REQUIRE_LOCAL_HTML(req) do { \
    if (!web_public_allowed((req), false)) return WEB_HTTP_OK; \
} while (0)
#define REQUIRE_LOCAL_API(req) do { \
    if (!web_public_allowed((req), true)) return WEB_HTTP_OK; \
} while (0)

// In-flight OAuth provisioning state: a random nonce set by
// /register-start, consumed once by /token-callback to defeat CSRF.
// Single entry — only one browser tab can provision at a time, which
// matches the "user sets up the dongle once" UX.
static char s_oauth_nonce[33] = "";

// Per-boot confirmation nonce for /api/factory-reset. Generated once
// at web_start and exposed through /api/status. Without this defense
// Firefox silently re-submits a queued factory-reset POST (body
// "confirm=yes" and all) as soon as the dongle is reachable again
// after reboot — so pressing the red button once and then rebooting
// the device (for any reason) effectively rearms another reset.
static char s_reset_nonce[17] = "";

static void generate_reset_nonce(void)
{
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        s_reset_nonce[i] = hex[pb_random_u32() & 0xf];
    }
    s_reset_nonce[16] = '\0';
}

// In-flight Fritz!Box 2FA state: when the initial TR-064 SetClient4 call
// fails with errorCode 866 we stash enough context here to complete the
// provisioning once the user has pressed a button / entered a DTMF code.
// Polled from the web UI via /api/fritzbox-2fa-status.
static struct {
    bool  active;
    int64_t started_us;
    char  fritz_host[64];
    char  fritz_user[32];
    char  fritz_pass[64];
    char  phone_name[48];
    char  on_conflict[48];   // the user's conflict decision, re-applied (#708)
    char  token[64];
    char  state[32];
    char  methods[64];
} s_2fa;

// --- Embedded HTML (placeholder; full UI lands in the next step) ---

#ifdef ESP_PLATFORM
// Embedded via EMBED_FILES in CMakeLists.txt; the linker emits
// _binary_<file>_<ext>_{start,end} symbols which we alias to friendlier
// C names.
// The dashboard SPA is embedded gzip-compressed (see main/CMakeLists.txt) and
// served with Content-Encoding: gzip. Symbol name follows the .gz filename.
extern const uint8_t index_html_gz_start[] asm("_binary_index_html_gz_start");
extern const uint8_t index_html_gz_end[]   asm("_binary_index_html_gz_end");

extern const uint8_t ab_logo_bot_svg_start[] asm("_binary_ab_logo_bot_svg_start");
extern const uint8_t ab_logo_bot_svg_end[]   asm("_binary_ab_logo_bot_svg_end");
#if DISPLAY_PRESENT
// The display's part of the web UI (#773), gzipped like the SPA and embedded
// only where a display exists (main/CMakeLists.txt).
extern const uint8_t display_js_gz_start[] asm("_binary_display_js_gz_start");
extern const uint8_t display_js_gz_end[]   asm("_binary_display_js_gz_end");
#endif
#if PB_CALL_RECORDING
// The call recordings' part of the web UI (#663), gzipped like the SPA and
// embedded only where recordings exist (main/CMakeLists.txt).
extern const uint8_t rec_js_gz_start[] asm("_binary_rec_js_gz_start");
extern const uint8_t rec_js_gz_end[]   asm("_binary_rec_js_gz_end");
#endif
#else
#define WEB_ASSET_DIR "/usr/share/phoneblock-dongle/web"

static FILE *open_web_asset(const char *name)
{
    const char *directory = getenv("PHONEBLOCK_WEB_DIR");
    if (!directory || !directory[0]) directory = WEB_ASSET_DIR;
    char path[512];
    int length = snprintf(path, sizeof(path), "%s/%s", directory, name);
    if (length < 0 || (size_t)length >= sizeof(path)) return NULL;
    return fopen(path, "rb");
}

// `encoding` (e.g. "gzip") is announced only once the file is open, so a
// missing asset gets a plain-text 404 a browser can display.
static web_http_error_t send_web_asset(web_http_request_t *request,
                                       const char *name, const char *encoding)
{
    FILE *file = open_web_asset(name);
    if (!file) {
        web_http_send_error(request, WEB_HTTP_STATUS_NOT_FOUND,
                            "web asset not installed");
        return WEB_HTTP_OK;
    }
    if (encoding) web_http_set_header(request, "Content-Encoding", encoding);
    char buffer[4096];
    size_t length;
    while ((length = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        if (web_http_send_chunk(request, buffer, length) != WEB_HTTP_OK) {
            fclose(file);
            return WEB_HTTP_FAIL;
        }
    }
    bool read_error = ferror(file);
    fclose(file);
    if (read_error) return WEB_HTTP_FAIL;
    return web_http_send_chunk(request, NULL, 0) == WEB_HTTP_OK
        ? WEB_HTTP_OK : WEB_HTTP_FAIL;
}
#endif

// --- Helpers --------------------------------------------------------

// One address book of the discovery's choice into the JSON array `ctx`.
static void add_book_json(const carddav_book_t *book, void *ctx)
{
    cJSON *b = cJSON_CreateObject();
    cJSON_AddStringToObject(b, "url",  book->url);
    cJSON_AddStringToObject(b, "name", book->name);
    cJSON_AddItemToArray((cJSON *)ctx, b);
}

static void send_json(web_http_request_t *req, cJSON *root)
{
    char *body = cJSON_PrintUnformatted(root);
    web_http_set_type(req, "application/json; charset=utf-8");
    web_http_set_header(req, "Cache-Control", "no-store");
    if (body) {
        web_http_send_text(req, body);
        cJSON_free(body);
    } else {
        web_http_send(req, "{}", 2);
    }
    cJSON_Delete(root);
}

// Wire name for the log characterisation. The web UI (verdictLabel in
// index.html) maps these onto localised labels and colour classes; keep
// the set in sync with pb_assessment_t and the JS switch.
static const char *assessment_string(pb_assessment_t a)
{
    switch (a) {
        case PB_ASSESS_LEGITIMATE: return "legitimate";
        case PB_ASSESS_SUSPECT:    return "suspect";
        case PB_ASSESS_SPAM:       return "spam";
        case PB_ASSESS_SPAM_LIST:  return "spam_list";
        case PB_ASSESS_BLACKLIST:  return "blacklist";
        case PB_ASSESS_NAME_PATTERN: return "name_pattern";
        case PB_ASSESS_TEST:       return "test";
        case PB_ASSESS_ANONYMOUS: return "anonymous";
        case PB_ASSESS_ERROR:      return "error";
        case PB_ASSESS_UNKNOWN:
        default:                   return "unknown";
    }
}

// Whether a listed call is currently blocked as spam, from any source.
static bool assessment_is_spam(pb_assessment_t a)
{
    return a == PB_ASSESS_SPAM || a == PB_ASSESS_SPAM_LIST
        || a == PB_ASSESS_BLACKLIST || a == PB_ASSESS_NAME_PATTERN
        || a == PB_ASSESS_ANONYMOUS;
}

static void local_ip_str(char *out, size_t cap)
{
    if (!web_local_ipv4_string(out, cap)) out[0] = '\0';
}

// --- Private Network Access opt-in ---------------------------------
//
// Chrome 130+ / current Edge enforce a CORS preflight when a top-level
// navigation crosses from a public origin (https://phoneblock.net) to a
// private IP target (this dongle on http://192.168.x.x/). Without an
// explicit Allow-Private-Network: true response the navigation is
// silently blocked and the install page appears to "do nothing" after
// flashing — every diagnostic looks fine, the browser just refuses to
// hop networks. The opt-in is two pieces:
//
//  1. Answer the OPTIONS preflight on any URI with the PNA + ACAO
//     headers (handle_pna_preflight, registered as a wildcard route).
//  2. Mirror the PNA + ACAO headers on the regular response the
//     browser actually navigates to (set_pna_response_headers, called
//     from handle_root).
//
// The Origin allowlist is exactly one value. Anything else gets the
// regular 404/no-headers response so drive-by scanners don't see we
// even speak PNA.

static const char PNA_ALLOWED_ORIGIN[] = "https://phoneblock.net";

static bool pna_origin_allowed(const char *origin)
{
    return origin != NULL && strcmp(origin, PNA_ALLOWED_ORIGIN) == 0;
}

// Mirrors the PNA/ACAO headers onto a regular 2xx response if the
// caller's Origin is on the allowlist. No-op otherwise.
static void set_pna_response_headers(web_http_request_t *req)
{
    char origin[64];
    if (web_http_get_header(req, "Origin", origin, sizeof(origin)) != WEB_HTTP_OK) {
        return;
    }
    if (!pna_origin_allowed(origin)) {
        return;
    }
    web_http_set_header(req, "Access-Control-Allow-Origin",          PNA_ALLOWED_ORIGIN);
    web_http_set_header(req, "Access-Control-Allow-Private-Network", "true");
    web_http_set_header(req, "Vary",
                       "Origin, Access-Control-Request-Private-Network");
}

static web_http_error_t handle_pna_preflight(web_http_request_t *req)
{
    REQUIRE_LOCAL_HTML(req);
    char origin[64];
    if (web_http_get_header(req, "Origin", origin, sizeof(origin)) != WEB_HTTP_OK
            || !pna_origin_allowed(origin)) {
        web_http_set_status(req, "404 Not Found");
        web_http_send(req, NULL, 0);
        return WEB_HTTP_OK;
    }

    // The preflight is *triggered* by the PNA header; mirror it back
    // only when present so plain CORS-only callers (no PNA in use) see
    // a clean ACAO response.
    char pna[8];
    bool wants_pna = web_http_get_header(
        req, "Access-Control-Request-Private-Network",
        pna, sizeof(pna)) == WEB_HTTP_OK
        && strcmp(pna, "true") == 0;

    web_http_set_header(req, "Access-Control-Allow-Origin",  PNA_ALLOWED_ORIGIN);
    if (wants_pna) {
        web_http_set_header(req, "Access-Control-Allow-Private-Network", "true");
    }
    web_http_set_header(req, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    web_http_set_header(req, "Access-Control-Allow-Headers", "Content-Type");
    web_http_set_header(req, "Access-Control-Max-Age",       "600");
    web_http_set_header(req, "Vary",
                       "Origin, Access-Control-Request-Private-Network");

    web_http_set_status(req, "204 No Content");
    web_http_send(req, NULL, 0);
    return WEB_HTTP_OK;
}

// --- Handlers -------------------------------------------------------

static web_http_error_t handle_health(web_http_request_t *req)
{
    REQUIRE_LOCAL_HTML(req);
    web_http_set_type(req, "text/plain; charset=utf-8");
    return web_http_send_text(req, "ok\n");
}

static web_http_error_t handle_favicon(web_http_request_t *req)
{
    REQUIRE_LOCAL_HTML(req);
    web_http_set_type(req, "image/svg+xml");
    web_http_set_header(req, "Cache-Control", "public, max-age=31536000, immutable");
#ifdef ESP_PLATFORM
    return web_http_send(req, ab_logo_bot_svg_start,
                         ab_logo_bot_svg_end - ab_logo_bot_svg_start) == 0
        ? WEB_HTTP_OK : WEB_HTTP_FAIL;
#else
    return send_web_asset(req, "ab-logo-bot.svg", NULL);
#endif
}

static web_http_error_t handle_root(web_http_request_t *req)
{
    // Locality-gated but NOT auth-gated. The SPA shell is harmless static
    // markup and contains both the dashboard and the in-page login state;
    // it chooses between them at runtime based on a 200/401 from the gated
    // /api/status. Auth-gating "/" would break the in-page login bounce
    // (web_auth_required redirects HTML routes to "/"). REQUIRE_LOCAL_HTML
    // still keeps it from a remote scanner.
    REQUIRE_LOCAL_HTML(req);
    set_pna_response_headers(req);
    web_http_set_type(req, "text/html; charset=utf-8");
    // Served pre-compressed. Every browser that reaches this dashboard sends
    // "Accept-Encoding: gzip", so we emit gzip unconditionally rather than
    // embedding a second uncompressed copy (which would defeat the saving).
#ifdef ESP_PLATFORM
    web_http_set_header(req, "Content-Encoding", "gzip");
    return web_http_send(req, index_html_gz_start,
                         index_html_gz_end - index_html_gz_start) == 0
        ? WEB_HTTP_OK : WEB_HTTP_FAIL;
#else
    return send_web_asset(req, "index.html.gz", "gzip");
#endif
}

// Add heap figures and, where the run-time stats are compiled in, a
// per-task CPU breakdown under "system". This is the live field-diagnosis
// readout for "the dongle is hot / unstable": a runaway task shows up as a
// high cpu_pct instead of having to guess. The CPU figures are sampled
// over a short window (so they reflect *current* load, not a boot
// average), which briefly delays this one request — fine for a diagnostic
// poll. Percentages are of total CPU across both cores, so a task pegging
// a single core reads ~50%.
static void add_system_load(cJSON *root)
{
#ifdef ESP_PLATFORM
    cJSON *sys = cJSON_AddObjectToObject(root, "system");
    cJSON_AddNumberToObject(sys, "free_heap",     (double)esp_get_free_heap_size());
    cJSON_AddNumberToObject(sys, "min_free_heap", (double)esp_get_minimum_free_heap_size());
    // Largest contiguous free block (MALLOC_CAP_DEFAULT — what malloc/mbedTLS
    // draw from). When this falls below a TLS connection's buffer the
    // handshake fails with -0x7F00 even though free_heap still looks fine, so
    // a low value here vs. free_heap is the fingerprint of heap fragmentation.
    cJSON_AddNumberToObject(sys, "largest_free_block",
                            (double)heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));

    // Data-partition ("storage", LittleFS, storage.h) usage. The
    // blocklist cache, the announcement blob, the packs, the dialog set and
    // the temp files used during sync all share this one mount; surface the
    // live free-byte count here for field diagnosis.
    size_t fs_total = 0, fs_used = 0;
    if (storage_info(&fs_total, &fs_used)) {
        cJSON_AddNumberToObject(sys, "fs_total", (double)fs_total);
        cJSON_AddNumberToObject(sys, "fs_used",  (double)fs_used);
        cJSON_AddNumberToObject(sys, "fs_free",  (double)(fs_total - fs_used));
    }

    // Die temperature, only on chips with a sensor (not the classic ESP32).
    float temp_c;
    if (chip_temp_read(&temp_c)) {
        cJSON_AddNumberToObject(sys, "temp_c", (double)((int)(temp_c * 10.0f + 0.5f)) / 10.0);
    }

    // Link quality: RSSI is what the dongle receives from the AP; tx_dbm is
    // the driver's transmit-power limit in effect. Network, AP (which mesh
    // box), channel, link age and lost links since boot for the System
    // section.
    wifi_link_t link;
    if (wifi_link_status(&link)) {
        cJSON_AddNumberToObject(sys, "wifi_rssi", link.rssi);
        cJSON_AddStringToObject(sys, "wifi_ssid", link.ssid);
        cJSON_AddStringToObject(sys, "wifi_bssid", link.bssid);
        cJSON_AddNumberToObject(sys, "wifi_channel", link.channel);
        cJSON_AddNumberToObject(sys, "wifi_connected_s", link.connected_s);
    }
    if (link.tx_dbm > 0) cJSON_AddNumberToObject(sys, "wifi_tx_dbm", link.tx_dbm);
    cJSON_AddNumberToObject(sys, "wifi_tx_power_dbm", config_wifi_tx_power_dbm());
    cJSON_AddNumberToObject(sys, "wifi_drops", link.drops);

#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    UBaseType_t cap = uxTaskGetNumberOfTasks() + 4;   // headroom for mid-sample spawns
    TaskStatus_t *a = malloc(cap * sizeof(TaskStatus_t));
    TaskStatus_t *b = malloc(cap * sizeof(TaskStatus_t));
    if (!a || !b) { free(a); free(b); return; }

    uint32_t t0 = 0, t1 = 0;
    UBaseType_t na = uxTaskGetSystemState(a, cap, &t0);
    vTaskDelay(pdMS_TO_TICKS(250));
    UBaseType_t nb = uxTaskGetSystemState(b, cap, &t1);
    uint32_t dtotal = t1 - t0;

    cJSON *tasks = cJSON_AddArrayToObject(sys, "tasks");
    for (UBaseType_t i = 0; i < nb; i++) {
        uint32_t prev = 0;
        for (UBaseType_t j = 0; j < na; j++) {
            if (a[j].xHandle == b[i].xHandle) { prev = a[j].ulRunTimeCounter; break; }
        }
        uint32_t d   = b[i].ulRunTimeCounter - prev;   // wraps cleanly (unsigned)
        uint32_t pct = dtotal ? (uint32_t)(((uint64_t)d * 100) / dtotal) : 0;
        cJSON *t = cJSON_CreateObject();
        cJSON_AddStringToObject(t, "name",       b[i].pcTaskName);
        cJSON_AddNumberToObject(t, "cpu_pct",    pct);
        cJSON_AddNumberToObject(t, "stack_free", b[i].usStackHighWaterMark);
        cJSON_AddItemToArray(tasks, t);
    }
    free(a);
    free(b);
#endif
#else
    (void)root;
#endif
}

// The state of the access protection, for both answers of /api/status.
static cJSON *add_auth_json(cJSON *root, bool logged_in)
{
    cJSON *au = cJSON_AddObjectToObject(root, "auth");
    cJSON_AddBoolToObject  (au, "enabled",   config_auth_enabled());
    cJSON_AddStringToObject(au, "level",     config_auth_settings_only() ? "settings"
                                             : config_auth_enabled() ? "all" : "off");
    cJSON_AddBoolToObject  (au, "readonly",  config_auth_settings_only()
                                             && config_auth_start_readonly());
    cJSON_AddBoolToObject  (au, "logged_in", logged_in);
    return au;
}

// /api/status without a login (level "Settings only", #890): what the start
// page shows, and nothing of the configuration. Deliberately its own list
// instead of the full answer with fields taken out: a field added to the full
// answer later is not exposed by accident. The list is checked by
// test/test_web_exposure_linux.c. With the setup incomplete there is no start
// page; the answer is the login then.
static web_http_error_t send_guest_status(web_http_request_t *req,
                                          const stats_counters_t *c,
                                          int64_t now_us)
{
    if (!config_sip_host()[0] || !config_sip_user()[0]
            || !config_phoneblock_token()[0]) {
        web_auth_send_login_required(req);
        return WEB_HTTP_OK;
    }
    char ip[INET_ADDRSTRLEN] = "";
    local_ip_str(ip, sizeof(ip));

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "firmware_version", pb_firmware_version());
    cJSON_AddNumberToObject(root, "uptime_s",   (double)(now_us / 1000000));
    cJSON_AddStringToObject(root, "ip_address", ip);
    cJSON_AddStringToObject(root, "ui_lang",    config_ui_lang());

    i18n_sync_status_t is;
    i18n_sync_snapshot(&is);
    cJSON *i18 = cJSON_AddObjectToObject(root, "i18n");
    cJSON_AddBoolToObject  (i18, "have_ui_pack", i18n_sync_have_ui_pack(config_ui_lang()));
    cJSON_AddBoolToObject  (i18, "running",      is.running);
    cJSON_AddBoolToObject  (i18, "ever_ran",     is.ever_ran);
    cJSON_AddStringToObject(i18, "sync_lang",    is.lang);

    cJSON *sip = cJSON_AddObjectToObject(root, "sip");
    cJSON_AddBoolToObject  (sip, "registered", c->sip_registered);
    cJSON_AddNumberToObject(sip, "registered_for_s", c->sip_registered
        ? (double)((now_us - c->sip_registered_since_us) / 1000000) : 0);

    cJSON *pb = cJSON_AddObjectToObject(root, "phoneblock");
    cJSON_AddBoolToObject  (pb, "token_ok",        api_token_is_valid());
    cJSON_AddNumberToObject(pb, "last_api_ms",     (double)(c->last_api_duration_us / 1000));
    cJSON_AddBoolToObject  (pb, "last_api_failed", c->last_api_failed);
    if (c->last_api_failure.kind != API_FAIL_NONE) {
        const api_failure_t *f = &c->last_api_failure;
        cJSON *fe = cJSON_AddObjectToObject(pb, "last_api_error");
        cJSON_AddStringToObject(fe, "kind",        api_fail_kind_name(f->kind));
        cJSON_AddStringToObject(fe, "detail",      f->detail);
        cJSON_AddNumberToObject(fe, "http_status", f->http_status);
        cJSON_AddNumberToObject(fe, "ago_s",       (double)((now_us - f->at_us) / 1000000));
    }

    // Whether callers can be added to the phone book at all; not which one.
    cJSON *pbk = cJSON_AddObjectToObject(root, "phonebook");
    cJSON_AddBoolToObject  (pbk, "available", config_fritzbox_app_user()[0] != '\0');

    cJSON *cnt = cJSON_AddObjectToObject(root, "counters");
    cJSON_AddNumberToObject(cnt, "total",        c->total_calls);
    cJSON_AddNumberToObject(cnt, "spam_blocked", c->spam_blocked);
    cJSON_AddNumberToObject(cnt, "legitimate",   c->legitimate);
    cJSON_AddNumberToObject(cnt, "errors",       c->errors);

    // Makes the page load rec.js, which plays the calls' recordings.
    cJSON *rec = cJSON_AddObjectToObject(root, "recording");
    cJSON_AddBoolToObject  (rec, "available", PB_CALL_RECORDING);

    add_auth_json(root, false);
    send_json(req, root);
    return WEB_HTTP_OK;
}

static web_http_error_t handle_status(web_http_request_t *req)
{
    REQUIRE_START_VIEW(req);
    stats_counters_t c;
    stats_snapshot_counters(&c);

    int64_t now_us   = pb_monotonic_us();
    if (web_auth_is_guest(req)) return send_guest_status(req, &c, now_us);

    int64_t uptime_s = now_us / 1000000;
    int64_t registered_for_s =
        c.sip_registered ? (now_us - c.sip_registered_since_us) / 1000000 : 0;

#ifdef ESP_PLATFORM
    const esp_app_desc_t *app = esp_app_get_description();
    const esp_partition_t *running = esp_ota_get_running_partition();
#endif

    char ip[INET_ADDRSTRLEN] = "";
    local_ip_str(ip, sizeof(ip));

    cJSON *root = cJSON_CreateObject();
#ifdef ESP_PLATFORM
    cJSON_AddStringToObject(root, "firmware_version",   app ? app->version : "");
    cJSON_AddStringToObject(root, "firmware_partition", running ? running->label : "");
    cJSON_AddStringToObject(root, "project_name",       app ? app->project_name : "");
#else
    cJSON_AddStringToObject(root, "firmware_version", pb_firmware_version());
    cJSON_AddStringToObject(root, "firmware_partition", "");
    cJSON_AddStringToObject(root, "project_name", "PhoneBlock-Dongle");
#endif
    cJSON_AddStringToObject(root, "firmware_failed", config_last_failed_ota());
    cJSON_AddNumberToObject(root, "uptime_s",         (double)uptime_s);
    cJSON_AddStringToObject(root, "ip_address",       ip);
    cJSON_AddStringToObject(root, "reset_nonce",      s_reset_nonce);
#ifdef ESP_PLATFORM
    cJSON_AddBoolToObject(root, "mail_reporting", true);
    cJSON_AddBoolToObject(root, "firmware_update", true);
    cJSON_AddBoolToObject(root, "factory_reset", true);
#else
    cJSON_AddBoolToObject(root, "mail_reporting", false);
    cJSON_AddBoolToObject(root, "firmware_update", false);
    cJSON_AddBoolToObject(root, "factory_reset", false);
#endif
#ifdef CONFIG_CRASH_TEST_ENABLE
    cJSON_AddBoolToObject  (root, "crash_test_enabled", true);
#else
    cJSON_AddBoolToObject  (root, "crash_test_enabled", false);
#endif

    cJSON *sip = cJSON_AddObjectToObject(root, "sip");
    cJSON_AddBoolToObject  (sip,  "registered",        c.sip_registered);
    cJSON_AddNumberToObject(sip,  "registered_for_s",  (double)registered_for_s);
    cJSON_AddStringToObject(sip,  "host",              config_sip_host());
    cJSON_AddNumberToObject(sip,  "port",              config_sip_port());
    cJSON_AddStringToObject(sip,  "user",              config_sip_user());
    // Never expose the password itself; surface only whether one is stored
    // so the manual form can pre-tick the "anonymous" (no-password) box.
    cJSON_AddBoolToObject  (sip,  "pass_set",          strlen(config_sip_pass()) > 0);
    cJSON_AddStringToObject(sip,  "internal_number",   config_sip_internal_number());
    cJSON_AddStringToObject(sip,  "transport",         config_sip_transport());
    cJSON_AddStringToObject(sip,  "auth_user",         config_sip_auth_user());
    cJSON_AddStringToObject(sip,  "outbound",          config_sip_outbound());
    cJSON_AddStringToObject(sip,  "realm",             config_sip_realm());
    cJSON_AddStringToObject(sip,  "srtp",              config_sip_srtp());
    cJSON_AddStringToObject(sip,  "stun",              config_stun_server());
    cJSON_AddStringToObject(sip,  "nat_mapping",       rtp_nat_mapping_str());
    // Local bind ports (to forward) + the public IP the registrar sees
    // us at — together these are what a UDP-behind-NAT setup needs.
    cJSON_AddNumberToObject(sip,  "local_port",        config_sip_local_port());
    cJSON_AddNumberToObject(sip,  "rtp_port",          config_rtp_port());
    cJSON_AddStringToObject(sip,  "public_ip",         sip_register_public_ip());

    cJSON *pb = cJSON_AddObjectToObject(root, "phoneblock");
    cJSON_AddStringToObject(pb,   "base_url",           config_phoneblock_base_url());
    cJSON_AddBoolToObject  (pb,   "token_set",          strlen(config_phoneblock_token()) > 0);
    cJSON_AddBoolToObject  (pb,   "token_ok",           api_token_is_valid());
    // The web sign-in (/register-start -> phoneblock.net -> /token-callback)
    // cannot complete through Home Assistant ingress: phoneblock.net refuses
    // most HA callback hosts, and ingress rejects the cross-site redirect
    // back (#619, #621). HA marks every ingress request with X-Ingress-Path;
    // there the UI hides the redirect sign-in (on Linux it offers the
    // device-code link below instead). Everywhere else it stays as it is.
    cJSON_AddBoolToObject  (pb,   "token_signin",
                            !web_http_has_header(req, "X-Ingress-Path"));
#ifndef ESP_PLATFORM
    // Under ingress the Linux service links the account with a code instead
    // (POST /api/link/start, #621): the token travels from phoneblock.net
    // to the service directly, nothing comes back through the browser.
    // Only set when true, so a direct request looks as before.
    if (web_http_has_header(req, "X-Ingress-Path")) {
        cJSON_AddBoolToObject(pb, "token_link", true);
    }
#endif
    // Latency of the last *successful* call; 0 before the first one. A
    // failed call no longer shows up here as its timeout (issue #551).
    cJSON_AddNumberToObject(pb,   "last_api_ms",        (double)(c.last_api_duration_us / 1000));
    // Whether the most recent timed call failed, and the most recent
    // failure (kept after a later success, so a flapping link stays
    // visible). The object is present only once a call has failed.
    cJSON_AddBoolToObject  (pb,   "last_api_failed",    c.last_api_failed);
    if (c.last_api_failure.kind != API_FAIL_NONE) {
        const api_failure_t *f = &c.last_api_failure;
        cJSON *fe = cJSON_AddObjectToObject(pb, "last_api_error");
        cJSON_AddStringToObject(fe, "kind",        api_fail_kind_name(f->kind));
        cJSON_AddStringToObject(fe, "detail",      f->detail);
        cJSON_AddNumberToObject(fe, "http_status", f->http_status);
        cJSON_AddStringToObject(fe, "call",        f->call);
        cJSON_AddNumberToObject(fe, "ago_s",       (double)((now_us - f->at_us) / 1000000));
        cJSON_AddNumberToObject(fe, "elapsed_ms",  (double)(f->elapsed_us / 1000));
    }
    // Phase breakdown of the last successful API call — investigation aid
    // for issue #329 (connect/request/wait/download split).
    cJSON *ph = cJSON_AddObjectToObject(pb, "last_api_phases");
    cJSON_AddBoolToObject  (ph, "valid",       c.last_api_phases.valid);
    cJSON_AddNumberToObject(ph, "total_ms",    (double)(c.last_api_phases.total_us    / 1000));
    cJSON_AddNumberToObject(ph, "connect_ms",  (double)(c.last_api_phases.connect_us  / 1000));
    cJSON_AddNumberToObject(ph, "request_ms",  (double)(c.last_api_phases.request_us  / 1000));
    cJSON_AddNumberToObject(ph, "wait_ms",     (double)(c.last_api_phases.wait_us     / 1000));
    cJSON_AddNumberToObject(ph, "download_ms", (double)(c.last_api_phases.download_us / 1000));
    cJSON_AddNumberToObject(pb,   "min_direct_votes",   config_min_direct_votes());
    cJSON_AddNumberToObject(pb,   "min_range_votes",    config_min_range_votes());

    cJSON *syn = cJSON_AddObjectToObject(root, "sync");
    sync_status_t ss;
    sync_snapshot(&ss);
    int64_t ago_s = ss.ever_ran ? (now_us - ss.last_at_us) / 1000000 : -1;
    cJSON_AddBoolToObject  (syn, "available", config_fritzbox_app_user()[0] != '\0');
    cJSON_AddBoolToObject  (syn, "enabled",   config_sync_enabled());
    cJSON_AddBoolToObject  (syn, "ever_ran",  ss.ever_ran);
    cJSON_AddBoolToObject  (syn, "last_ok",   ss.last_ok);
    cJSON_AddBoolToObject  (syn, "running",   ss.running);
    cJSON_AddNumberToObject(syn, "last_ago_s", (double)ago_s);
    cJSON_AddNumberToObject(syn, "last_pushed", ss.last_pushed);
    cJSON_AddNumberToObject(syn, "last_failed", ss.last_failed);
    cJSON_AddNumberToObject(syn, "last_skipped", ss.last_skipped);
    cJSON_AddStringToObject(syn, "last_error", ss.last_error);

    // Personal allowlist: whether the "add this caller to the
    // Fritz!Box address book" action can be offered at all, plus the
    // phonebook it would write to once one has been chosen.
    cJSON *pbk = cJSON_AddObjectToObject(root, "phonebook");
    cJSON_AddBoolToObject  (pbk, "available", config_fritzbox_app_user()[0] != '\0');
    cJSON_AddStringToObject(pbk, "id",        config_fritzbox_phonebook());
    cJSON_AddStringToObject(pbk, "name",      config_fritzbox_phonebook_name());

    cJSON *bl = cJSON_AddObjectToObject(root, "blocklist");
    blocklist_sync_status_t bs;
    blocklist_sync_snapshot(&bs);
    int64_t bl_ago_s = bs.ever_ran ? (now_us - bs.last_at_us) / 1000000 : -1;
    cJSON_AddBoolToObject  (bl, "have_community",  bs.have_community);
    cJSON_AddBoolToObject  (bl, "have_personal",   bs.have_personal);
    cJSON_AddNumberToObject(bl, "community_size",  bs.community_size);
    cJSON_AddNumberToObject(bl, "personal_size",   bs.personal_size);
    cJSON_AddBoolToObject  (bl, "ever_ran",        bs.ever_ran);
    cJSON_AddBoolToObject  (bl, "last_ok",         bs.last_ok);
    cJSON_AddBoolToObject  (bl, "running",         bs.running);
    cJSON_AddNumberToObject(bl, "last_ago_s",      (double)bl_ago_s);
    cJSON_AddStringToObject(bl, "last_error",      bs.last_error);
    cJSON_AddBoolToObject  (bl, "wildcards",       config_blocklist_wildcards());
    cJSON_AddBoolToObject  (bl, "enabled",         config_blocklist_enabled());

    // Subscribed CardDAV address book (#765). The password is never echoed
    // (#792): `pass_set` only tells the UI whether one is stored.
    cJSON *cd = cJSON_AddObjectToObject(root, "carddav");
    carddav_sync_status_t cs;
    carddav_sync_snapshot(&cs);
    cJSON_AddStringToObject(cd, "url",        config_carddav_url());
    cJSON_AddStringToObject(cd, "user",       config_carddav_user());
    cJSON_AddBoolToObject  (cd, "pass_set",   config_carddav_pass()[0] != '\0');
    // The fetch figures are RAM status: 0/false after a reboot until the
    // next fetch; the count comes from the list file.
    cJSON_AddBoolToObject  (cd, "have_list",  cs.have_list);
    cJSON_AddNumberToObject(cd, "count",      cs.count);
    cJSON_AddNumberToObject(cd, "seen",       cs.info.seen);
    cJSON_AddNumberToObject(cd, "skipped",    cs.info.skipped + cs.info.too_long);
    cJSON_AddNumberToObject(cd, "limit",      CARDDAV_LIST_MAX);
    cJSON_AddBoolToObject  (cd, "truncated",  cs.info.dropped > 0);
    cJSON_AddNumberToObject(cd, "fetched_epoch_s", (double)cs.fetched);
    cJSON_AddBoolToObject  (cd, "running",    cs.running || bs.running);
    cJSON_AddBoolToObject  (cd, "ever_ran",   cs.ever_ran);
    cJSON_AddBoolToObject  (cd, "last_ok",    cs.last_ok);
    cJSON_AddNumberToObject(cd, "last_ago_s",
        cs.ever_ran ? (double)((now_us - cs.last_at_us) / 1000000) : -1.0);
    cJSON_AddNumberToObject(cd, "last_http",  cs.last_http);
    cJSON_AddStringToObject(cd, "last_error", cs.last_error);
    // Discovery: the address book the URL led to, and — when it found
    // several — the choice (RAM only, gone after a reboot).
    cJSON_AddStringToObject(cd, "book_url",   config_carddav_book());
    cJSON_AddStringToObject(cd, "book_name",  config_carddav_book_name());
    cJSON_AddStringToObject(cd, "reason",
        cs.reason == CARDDAV_REASON_NO_BOOK ? "no_book"
        : cs.reason == CARDDAV_REASON_CHOOSE ? "choose" : "");
    cJSON_AddBoolToObject  (cd, "books_more", cs.books_more);
    carddav_sync_each_book(add_book_json,
                           cJSON_AddArrayToObject(cd, "books"));

    // Caller-name filter (issue #502): the stored spec is echoed verbatim so
    // the form field round-trips exactly what the device will match on.
    cJSON *nm = cJSON_AddObjectToObject(root, "names");
    cJSON_AddStringToObject(nm, "patterns", config_spam_names());

    cJSON *ann = cJSON_AddObjectToObject(root, "announcement");
    cJSON_AddBoolToObject  (ann,  "custom",  announcement_is_custom());
    cJSON_AddStringToObject(ann,  "source",  announcement_source());
    cJSON_AddNumberToObject(ann,  "bytes",   (double)announcement_length());
    cJSON_AddNumberToObject(ann,  "max_bytes", (double)ANNOUNCEMENT_MAX_BYTES);
    cJSON_AddBoolToObject  (ann,  "accept_test_calls", config_accept_test_calls());
    cJSON_AddBoolToObject  (ann,  "anon_announce", config_anon_announce());
    cJSON_AddBoolToObject  (ann,  "anon_custom", announcement_anon_is_custom());
    cJSON_AddStringToObject(ann,  "anon_source", announcement_anon_source());
    cJSON_AddNumberToObject(ann,  "anon_bytes", (double)announcement_anon_length());
    cJSON_AddNumberToObject(ann,  "anon_max_bytes",
                            (double)ANNOUNCEMENT_ANON_MAX_BYTES);
    cJSON_AddBoolToObject  (ann,  "anon_dialog_exclusive",
                            storage_anon_dialog_exclusive());
    // Where the localized anonymous announcement's download stands
    // (i18n_sync.h), so the UI can say "being downloaded" or "none for this
    // language" instead of just "none".
    {
        i18n_sync_status_t sync;
        i18n_sync_snapshot(&sync);
        cJSON_AddStringToObject(ann, "anon_sync", i18n_dialog_state_name(sync.anon_state));
    }

    // Answer-bot mode and the interactive dialog (#429): its tuning, and
    // whether a complete clip set is on the device and from which locale
    // (the set may come from a fallback locale, e.g. German for "fr").
    cJSON *dlg = cJSON_AddObjectToObject(root, "dialog");
    // ~1.3 KB of clip table: on the heap, not the httpd worker's stack.
    dialog_set_t *dset = malloc(sizeof(*dset));
    bool have_set = dset && dialog_store_load(dset);
    cJSON_AddStringToObject(dlg, "mode",                config_ab_mode());
    cJSON_AddNumberToObject(dlg, "vad_silence_db",      config_vad_silence_db());
    cJSON_AddNumberToObject(dlg, "vad_min_silence_ms",  config_vad_min_silence_ms());
    cJSON_AddNumberToObject(dlg, "comfort_noise_level", config_comfort_noise_db());
    cJSON_AddBoolToObject  (dlg, "clips_present",       have_set);
    cJSON_AddStringToObject(dlg, "clips_lang",          have_set ? dset->lang : "");
    // Whose set it is ("" for an own set), the chosen speaker ("" until the
    // sync picks one) and whether the set is the user's own (lang "own").
    cJSON_AddStringToObject(dlg, "clips_speaker",       have_set ? dset->speaker : "");
    cJSON_AddBoolToObject  (dlg, "own",
                            have_set && strcmp(dset->lang, DIALOG_OWN_LANG) == 0);
    cJSON_AddStringToObject(dlg, "speaker",             config_dialog_speaker());
    free(dset);
    // Where the set's download stands (i18n_sync.h): what the UI says while
    // there is no set — due, downloading, failed (and why), not published.
    {
        i18n_sync_status_t sync;
        i18n_sync_snapshot(&sync);
        cJSON_AddStringToObject(dlg, "sync", i18n_dialog_state_name(sync.dialog_state));
        cJSON_AddNumberToObject(dlg, "sync_bytes", (double)sync.dialog_bytes);
        cJSON_AddStringToObject(dlg, "sync_error", sync.dialog_error);
    }
    // Largest clip set file this device takes (the size tier it downloads,
    // STORAGE_DIALOG_PLAIN_FS_MAX on Linux). scripts/dev-i18n-push.sh picks
    // by it.
    cJSON_AddNumberToObject(dlg, "budget_bytes", (double)storage_dialog_budget());

    // Locale the device persisted (from the language selector's POST). The
    // UI reconciles its own localStorage pick against this so mail/audio
    // and the page agree; "de" when the user never changed it.
    cJSON_AddStringToObject(root, "ui_lang", config_ui_lang());
    // Whether ui_lang is a real user choice or still the "en" default — the web
    // UI auto-selects the browser's language on first contact when unset.
    cJSON_AddBoolToObject(root, "ui_lang_set", config_ui_lang_is_set());
    // State of the localized-asset download, so the page can tell "the pack is
    // on its way" from "it will not come". Without this the UI could only
    // observe that /api/i18n/ui keeps serving the English fallback, and had to
    // poll for a minute before concluding the pack was unavailable — on every
    // single page load. `sync_lang` is the locale the last pass handled: when
    // it differs from ui_lang, that pass says nothing about the current
    // locale (a switch was just requested), so the page keeps waiting.
    cJSON *i18 = cJSON_AddObjectToObject(root, "i18n");
    i18n_sync_status_t is;
    i18n_sync_snapshot(&is);
    cJSON_AddBoolToObject  (i18, "have_ui_pack", i18n_sync_have_ui_pack(config_ui_lang()));
    cJSON_AddBoolToObject  (i18, "running",      is.running);
    cJSON_AddBoolToObject  (i18, "ever_ran",     is.ever_ran);
    cJSON_AddBoolToObject  (i18, "last_ok",      is.last_ok);
    cJSON_AddStringToObject(i18, "sync_lang",    is.lang);
    cJSON_AddStringToObject(i18, "last_error",   is.last_error);
    // Country of the line, used to expand national caller IDs to E.164.
    // Shown (and changed) under Setup ▸ Region; "+49" until a token
    // activation adopts the account's value or the user picks one.
    cJSON_AddStringToObject(root, "dial_prefix", config_dial_prefix());
    cJSON_AddBoolToObject(root, "dial_prefix_set", config_dial_prefix_is_set());
    // The stable device id (#850): minted once and kept across restarts,
    // IP and host name changes. API clients (Home Assistant) use it to
    // recognize the same device; the System section shows it.
    cJSON_AddStringToObject(root, "device_id", config_device_id());
    // The name the user gave the dongle in the account, "" without one:
    // shown in the header and the title of the page.
    cJSON_AddStringToObject(root, "device_name", config_device_name());
#ifdef ESP_PLATFORM
    // The host name on the LAN (#714, DHCP + mDNS). Only the stick has one
    // of its own: its absence tells the UI to hide the setting (the Linux
    // service runs under the host's name).
    cJSON_AddStringToObject(root, "hostname", config_hostname());
#endif

    cJSON *cnt = cJSON_AddObjectToObject(root, "counters");
    cJSON_AddNumberToObject(cnt,  "total",        c.total_calls);
    cJSON_AddNumberToObject(cnt,  "spam_blocked", c.spam_blocked);
    cJSON_AddNumberToObject(cnt,  "legitimate",   c.legitimate);
    cJSON_AddNumberToObject(cnt,  "errors",       c.errors);

    cJSON *cl = cJSON_AddObjectToObject(root, "calls");
    cJSON_AddBoolToObject  (cl,   "log_known",   config_log_known_calls());

    cJSON *lg = cJSON_AddObjectToObject(root, "log");
    cJSON_AddBoolToObject  (lg,   "capture_info", config_log_info());

    cJSON *led = cJSON_AddObjectToObject(root, "led");
    cJSON_AddBoolToObject  (led,  "quiet",        config_led_quiet());

#ifdef ESP_PLATFORM
    // Board hardware (#730, board.h): the LED and display in use, what was
    // detected, and the stored settings ("" = detected). Only the stick
    // has any; the Linux service omits the object and the UI the section.
    {
        board_led_t led, dled;
        bool disp, ddisp;
        board_effective(&led, &disp);
        board_detected(&dled, &ddisp);
        char spec[BOARD_LED_SPEC_CAP];
        cJSON *hw = cJSON_AddObjectToObject(root, "hardware");
        cJSON_AddStringToObject(hw, "chip",             PB_CHIP_FAMILY);
        board_led_format(&led, spec, sizeof(spec));
        cJSON_AddStringToObject(hw, "led",              spec);
        board_led_format(&dled, spec, sizeof(spec));
        cJSON_AddStringToObject(hw, "led_detected",     spec);
        cJSON_AddStringToObject(hw, "led_set",          config_led_hw());
        cJSON_AddBoolToObject  (hw, "display_supported", board_display_supported());
        cJSON_AddBoolToObject  (hw, "display",          disp);
        cJSON_AddBoolToObject  (hw, "display_detected", ddisp);
        cJSON_AddStringToObject(hw, "display_set",      config_display());
        // Only with the display on: its absence tells the UI to hide the
        // orientation option.
        if (disp) {
            cJSON *dsp = cJSON_AddObjectToObject(root, "display");
            cJSON_AddBoolToObject(dsp, "flipped", config_lcd_flipped());
#if DISPLAY_PRESENT
            // The backlight timeout (#773): the stored value and whether this
            // board offers "always". display.js builds the controls from it.
            cJSON_AddStringToObject(dsp, "dim", config_display_dim());
            cJSON_AddBoolToObject  (dsp, "dim_always_ok", DISPLAY_DIM_ALWAYS_OK);
            cJSON_AddBoolToObject  (dsp, "buttons", PIN_BUTTON_NEWER >= 0 && PIN_BUTTON_OLDER >= 0);
#endif
        }
    }
#endif

    cJSON *au = add_auth_json(root, web_auth_is_logged_in(req));
    cJSON_AddStringToObject(au,   "user",        config_auth_user());

    cJSON *tm = cJSON_AddObjectToObject(root, "time");
    bool clock_ok = time_sync_valid();
    cJSON_AddBoolToObject  (tm,   "valid",   clock_ok);
    cJSON_AddStringToObject(tm,   "tz",      config_timezone());
    if (clock_ok) {
        time_t tnow = time(NULL);
        struct tm lt;
        char iso[32];
        time_sync_tz_lock();
        localtime_r(&tnow, &lt);
        strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%S", &lt);
        time_sync_tz_unlock();
        cJSON_AddNumberToObject(tm, "epoch_s", (double)tnow);
        cJSON_AddStringToObject(tm, "local",   iso);
    } else {
        cJSON_AddNumberToObject(tm, "epoch_s", 0);
        cJSON_AddStringToObject(tm, "local",   "");
    }

    cJSON *fw = cJSON_AddObjectToObject(root, "firmware");
    cJSON_AddBoolToObject  (fw,   "auto_update",  config_auto_update_enabled());
    cJSON_AddStringToObject(fw,   "channel",      config_ota_channel());
    cJSON_AddBoolToObject  (fw,   "crash_report", config_crash_report_enabled());

    cJSON *ml = cJSON_AddObjectToObject(root, "mail");
    cJSON_AddStringToObject(ml,   "host",     config_smtp_host());
    cJSON_AddNumberToObject(ml,   "port",     config_smtp_port());
    cJSON_AddStringToObject(ml,   "security", config_smtp_security());
    cJSON_AddStringToObject(ml,   "user",     config_smtp_user());
    cJSON_AddStringToObject(ml,   "from",     config_smtp_from());
    cJSON_AddStringToObject(ml,   "to",       config_smtp_to());
    // Never echo the password; the UI only needs to know whether one is
    // stored (to render a "leave blank to keep" placeholder).
    cJSON_AddBoolToObject  (ml,   "pass_set", config_smtp_pass()[0] != '\0');
    cJSON_AddBoolToObject  (ml,   "on_error", config_mail_on_error());
    cJSON_AddBoolToObject  (ml,   "on_spam",  config_mail_on_spam());
    cJSON_AddBoolToObject  (ml,   "spam_only", config_mail_spam_only());
    cJSON_AddBoolToObject  (ml,   "on_update", config_mail_on_update());

    // "url" is the first receiver, as before #843 (Home Assistant and other
    // clients read it); "urls" lists all of them.
    cJSON *wh = cJSON_AddObjectToObject(root, "webhook");
    char wh_url[WEBHOOK_URL_CAP];
    webhook_list_get(config_webhook_urls(), 0, wh_url, sizeof(wh_url));
    cJSON_AddStringToObject(wh,   "url",      wh_url);
    cJSON *wh_urls = cJSON_AddArrayToObject(wh, "urls");
    for (int i = 0; webhook_list_get(config_webhook_urls(), i, wh_url, sizeof(wh_url)); i++) {
        cJSON_AddItemToArray(wh_urls, cJSON_CreateString(wh_url));
    }

    // Call recordings (#663): only the S3 and the Linux service have them;
    // the web UI shows the option only where "available" is true.
    cJSON *rec = cJSON_AddObjectToObject(root, "recording");
#if PB_CALL_RECORDING
    call_rec_info_t ri;
    call_rec_get_info(&ri);
    cJSON_AddBoolToObject  (rec, "available",  true);
    cJSON_AddBoolToObject  (rec, "enabled",    config_rec_enabled());
    cJSON_AddNumberToObject(rec, "count",      ri.count);
    cJSON_AddNumberToObject(rec, "used_bytes", (double)ri.used_bytes);
    cJSON_AddNumberToObject(rec, "cap_bytes",  (double)ri.cap_bytes);
    cJSON_AddNumberToObject(rec, "max_s",      ri.call_max_s);
    // The recording notice (#961), in the terms of the suppressed-number
    // announcement above.
    cJSON_AddBoolToObject  (rec, "notice",           config_rec_notice());
    cJSON_AddBoolToObject  (rec, "notice_custom",    announcement_rec_is_custom());
    cJSON_AddStringToObject(rec, "notice_source",    announcement_rec_source());
    cJSON_AddNumberToObject(rec, "notice_bytes",     (double)announcement_rec_length());
    cJSON_AddNumberToObject(rec, "notice_max_bytes", (double)ANNOUNCEMENT_REC_MAX_BYTES);
    {
        i18n_sync_status_t sync;
        i18n_sync_snapshot(&sync);
        cJSON_AddStringToObject(rec, "notice_sync",
                                i18n_dialog_state_name(sync.rec_notice_state));
    }
#else
    cJSON_AddBoolToObject  (rec, "available",  false);
#endif

    add_system_load(root);

    send_json(req, root);
    return WEB_HTTP_OK;
}

int64_t web_call_age_s(const stats_call_t *call, int64_t now_us, int64_t now_epoch)
{
    int64_t age_s;
    if (call->epoch_s && now_epoch) {
        age_s = now_epoch - call->epoch_s;
    } else if (call->this_boot) {
        age_s = (now_us - call->at_us) / 1000000;
    } else {
        return -1;
    }
    // A clock stepped back must not make a call lie in the future.
    return age_s < 0 ? 0 : age_s;
}

cJSON *web_call_json(const stats_call_t *call, int64_t now_us,
                     int64_t now_epoch)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddNumberToObject(o, "age_s",   (double)web_call_age_s(call, now_us, now_epoch));
    cJSON_AddNumberToObject(o, "epoch_s", (double)call->epoch_s);
    cJSON_AddStringToObject(o, "number",      call->number);
    // Additive (#916): the user's own number that was called, only when known.
    if (call->called[0]) cJSON_AddStringToObject(o, "called", call->called);
    cJSON_AddStringToObject(o, "display",     call->display);
    cJSON_AddStringToObject(o, "label",       call->label);
    cJSON_AddStringToObject(o, "location",    call->location);
    cJSON_AddStringToObject(o, "assessment",   assessment_string(call->assessment));
    cJSON_AddNumberToObject(o, "direct_votes", call->direct_votes);
    cJSON_AddNumberToObject(o, "range_votes",  call->range_votes);
    cJSON_AddBoolToObject  (o, "wildcard",     call->wildcard);
    // Additive (#765): which local list answered, only for list hits.
    if (call->source != BL_SRC_NONE) {
        cJSON_AddStringToObject(o, "source",
            call->source == BL_SRC_PERSONAL ? "personal"
            : call->source == BL_SRC_CARDDAV ? "carddav" : "community");
    }
    cJSON_AddNumberToObject(o, "duration_s",   call->duration_s);
    return o;
}

// Calls per page of handle_calls(): copied from the list under its lock,
// then sent without it. On the heap (4 x ~270 B).
#define CALLS_PAGE 4

// GET /api/calls[?limit=N] — the call list, newest first: every listed call
// (up to STATS_CALL_CAPACITY, #589), or the N newest. "total" is the number
// of listed calls, so the web UI can poll only the rows it shows and still
// offer "show all (total)". Streamed in chunks, one call at a time, so
// neither the whole list nor its JSON is ever in memory: 200 calls are
// ~70 KB of JSON, more than the ESP32's heap should hold for a poll every
// 3 s. The lock is held only per page, never while sending.
static web_http_error_t handle_calls(web_http_request_t *req)
{
    REQUIRE_START_VIEW(req);
    int limit = STATS_CALL_CAPACITY;
    char query[32], value[8];
    if (web_http_get_query_string(req, query, sizeof(query)) == WEB_HTTP_OK
            && web_http_query_value(query, "limit", value, sizeof(value)) == WEB_HTTP_OK) {
        int v = atoi(value);
        if (v > 0 && v < limit) limit = v;
    }
    stats_call_t *page = malloc(CALLS_PAGE * sizeof(*page));
    if (!page) {
        web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "out of memory");
        return WEB_HTTP_OK;
    }
    stats_calls_info_t info;
    stats_calls_info(&info);
    int64_t now_us = pb_monotonic_us();
    // 0 while the clock is not set, as in /api/status; a call's own epoch_s
    // is stored with it (0: time not known).
    int64_t now_epoch = time_sync_now_epoch();

    web_http_set_type(req, "application/json; charset=utf-8");
    web_http_set_header(req, "Cache-Control", "no-store");
    char head[40];
    int hl = snprintf(head, sizeof(head), "{\"total\":%d,\"calls\":[", info.count);
    bool ok = web_http_send_chunk(req, head, (size_t)hl) == WEB_HTTP_OK;

    // Only calls up to the newest at the start: a call that comes in while
    // this runs is not half in the answer.
    uint32_t before = info.newest_seq + 1;
    int sent = 0;
    while (ok && info.newest_seq && sent < limit) {
        int max = limit - sent < CALLS_PAGE ? limit - sent : CALLS_PAGE;
        int n = stats_read_calls(before, page, max);
        for (int i = 0; ok && i < n; i++) {
            cJSON *o = web_call_json(&page[i], now_us, now_epoch);
#if PB_CALL_RECORDING
            // The call's sequence number (GET /api/recording?seq=) and the
            // seconds of its recording, 0 = none (#663).
            if (o) {
                cJSON_AddNumberToObject(o, "seq",   page[i].seq);
                cJSON_AddNumberToObject(o, "rec_s", call_rec_seconds(page[i].seq));
            }
#endif
            char *json = o ? cJSON_PrintUnformatted(o) : NULL;
            cJSON_Delete(o);
            if (!json) { ok = false; break; }
            if (sent > 0) ok = web_http_send_chunk(req, ",", 1) == WEB_HTTP_OK;
            if (ok) ok = web_http_send_chunk(req, json, strlen(json)) == WEB_HTTP_OK;
            cJSON_free(json);
            sent++;
        }
        if (n < max) break;
        before = page[n - 1].seq;
    }
    free(page);
    if (ok) ok = web_http_send_chunk(req, "]}", 2) == WEB_HTTP_OK;
    // Terminates the chunked answer; after a failure the client sees it cut.
    web_http_send_chunk(req, NULL, 0);
    return ok ? WEB_HTTP_OK : WEB_HTTP_FAIL;
}

// --- URL-encoded form parsing --------------------------------------

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decode src (percent-encoded, '+' = space) into dst; NUL-terminates.
void url_decode(const char *src, int src_len, char *dst, size_t cap)
{
    size_t o = 0;
    for (int i = 0; i < src_len && o + 1 < cap; i++) {
        char c = src[i];
        if (c == '+') {
            dst[o++] = ' ';
        } else if (c == '%' && i + 2 < src_len) {
            int hi = hex_digit(src[i + 1]);
            int lo = hex_digit(src[i + 2]);
            if (hi >= 0 && lo >= 0) {
                dst[o++] = (char)((hi << 4) | lo);
                i += 2;
            } else {
                dst[o++] = c;
            }
        } else {
            dst[o++] = c;
        }
    }
    dst[o] = '\0';
}

// Look up `key` in a URL-encoded body, copy the (decoded) value into
// `out`. Returns true if the key was present (even if empty value).
static bool form_get(const char *body, const char *key, char *out, size_t cap)
{
    size_t keylen = strlen(key);
    const char *p = body;
    while (*p) {
        if (strncmp(p, key, keylen) == 0 && p[keylen] == '=') {
            const char *v = p + keylen + 1;
            const char *end = v;
            while (*end && *end != '&') end++;
            url_decode(v, (int)(end - v), out, cap);
            return true;
        }
        while (*p && *p != '&') p++;
        if (*p == '&') p++;
    }
    out[0] = '\0';
    return false;
}

// Fingerprint of every setting the SIP registration reads (FNV-1a, 64 bit).
// handle_config_post() compares it before and after a save, so a toggle
// unrelated to SIP (LED, display, mail, ...) does not drop a working
// registration. Hashing instead of copying keeps the httpd stack small.
static uint64_t sip_config_digest(void)
{
    uint64_t h = 0xcbf29ce484222325ULL;
    const char *strs[] = {
        config_sip_host(), config_sip_user(), config_sip_pass(),
        config_sip_internal_number(), config_sip_transport(),
        config_sip_auth_user(), config_sip_outbound(), config_sip_realm(),
        config_sip_srtp(), config_stun_server(),
    };
    for (size_t i = 0; i < sizeof(strs) / sizeof(strs[0]); i++) {
        // Include the terminator, so field boundaries count ("ab","" != "a","b").
        for (const char *c = strs[i] ? strs[i] : ""; ; c++) {
            h = (h ^ (uint8_t)*c) * 0x100000001b3ULL;
            if (!*c) break;
        }
    }
    const int ints[] = {
        config_sip_port(), config_sip_expires(),
        config_sip_local_port(), config_rtp_port(),
    };
    for (size_t i = 0; i < sizeof(ints) / sizeof(ints[0]); i++) {
        for (int b = 0; b < 4; b++) {
            h = (h ^ (uint8_t)(ints[i] >> (8 * b))) * 0x100000001b3ULL;
        }
    }
    return h;
}

static void send_fail_code(web_http_request_t *req, const char *status,
                           const char *code, const char *message);

// The webhook field as the web UI sends it (#843): WEBHOOK_MAX_URLS URLs
// and some room for blanks, CRLF and blank lines.
#define WEBHOOK_FIELD_CAP 512

// The address book fields (#765), each with one byte of slack so an
// over-long value is refused instead of arriving clipped.
#define CARDDAV_URL_FIELD  (CONFIG_CARDDAV_URL_CAP + 1)
#define CARDDAV_CRED_FIELD 65

static web_http_error_t handle_config_post(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    int total = web_http_body_length(req);
    if (total <= 0 || total > 2048) {
        web_http_send_error(req, WEB_HTTP_STATUS_BAD_REQUEST, "body missing or too large");
        return WEB_HTTP_OK;
    }
    char *body = malloc(total + 1);
    if (!body) {
        web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "oom");
        return WEB_HTTP_OK;
    }
    int got = 0;
    while (got < total) {
        int n = web_http_read_body(req, body + got, total - got);
        if (n <= 0) {
            free(body);
            web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "recv");
            return WEB_HTTP_OK;
        }
        got += n;
    }
    body[got] = '\0';

    // Call webhook URLs (#843): the field as typed, one URL per line, with
    // room for blanks and blank lines (a longer one arrives clipped and is
    // refused), and the stored list. On the heap: this handler runs on the
    // httpd stack, which has little to spare on the ESP32-C3. Freed once
    // config_update() has copied it.
    // The address book fields (#765) share the block, for the same reason.
    char *webhook_url = calloc(1, WEBHOOK_FIELD_CAP + WEBHOOK_LIST_CAP
                                  + CARDDAV_URL_FIELD + 2 * CARDDAV_CRED_FIELD);
    if (!webhook_url) {
        free(body);
        web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "oom");
        return WEB_HTTP_OK;
    }

    char sip_host[64], sip_user[32], sip_pass[64];
    char pb_url[128],  pb_token[64];
    char sip_port_s[8] = "", sip_exp_s[8] = "";
    char sip_lport_s[8] = "", rtp_port_s[8] = "";
    char tx_power_s[4] = "";
    char min_direct_s[8] = "", min_range_s[8] = "";
    char sip_transp[8]    = "";
    char sip_authuser[32] = "";
    char sip_outbound[80] = "";
    char sip_realm[64]    = "";
    char sip_srtp[16]     = "";
    char sip_stun[64]     = "";
    char sip_anon_s[4]    = "";
    char sync_en_s[4]     = "";
    char log_known_s[4]   = "";
    char anon_announce_s[4] = "";
    char log_info_s[4]    = "";
    char led_quiet_s[4]   = "";
    char lcd_flip_s[4]    = "";
    char led_hw_s[BOARD_LED_SPEC_CAP] = "";
    char display_s[4]     = "";
#if DISPLAY_PRESENT
    char display_dim_s[8] = "";
#endif
    char auto_update_s[4] = "";
    char channel_s[8]     = "";
    char crash_rep_s[4]   = "";
    char test_calls_s[4]  = "";
    char bl_wild_s[4]     = "";
    char bl_enabled_s[4]  = "";
    // One byte more than the longest level, so a longer value is refused
    // instead of arriving clipped to a valid one.
    char auth_lvl_s[sizeof(CONFIG_AUTH_LEVEL_SETTINGS) + 1] = "";
    char auth_ro_s[4]     = "";
    char smtp_host[64]    = "";
    char smtp_port_s[8]   = "";
    char smtp_sec[10]     = "";
    char smtp_user[64]    = "";
    char smtp_pass[64]    = "";
    char smtp_from[64]    = "";
    // ';'-separated recipient list. One byte of slack over what config can
    // store, so an over-long value is detectable below instead of arriving
    // pre-clipped by form_get.
    char smtp_to[MAIL_RCPT_SPEC_CAP + 1] = "";
    // '|'-separated caller-name patterns, with the same one byte of slack so an
    // over-long spec is detectable below instead of arriving pre-clipped.
    char spam_names[NAME_FILTER_SPEC_CAP + 1] = "";
    char mail_err_s[4]    = "";
    char mail_spam_s[4]   = "";
    char mail_only_s[4]   = "";
    char mail_upd_s[4]    = "";
    char tz_s[64]         = "";
    char ui_lang_s[12]    = "";
    char dial_prefix_s[8] = "";
    // Wider than HOSTNAME_CAP: an over-long name must arrive whole to be
    // refused, not be clipped by form_get() to something that passes.
    char hostname_s[64]   = "";
    char fb_pb_id_s[8]    = "";
    char fb_pb_name_s[64] = "";
    char ab_mode_s[16]    = "";
    char vad_db_s[8]      = "";
    char vad_ms_s[8]      = "";
    char cn_level_s[8]    = "";
#if PB_CALL_RECORDING
    char rec_en_s[4]      = "";
    char rec_notice_s[4]  = "";
#endif
    // Room for one character more than an id may have, so an over-long one
    // is refused instead of arriving clipped.
    char dlg_spk_s[DIALOG_SPEAKER_CAP + 8] = "";

    bool have_sip_host  = form_get(body, "sip_host",  sip_host,  sizeof(sip_host));
    bool have_sip_user  = form_get(body, "sip_user",  sip_user,  sizeof(sip_user));
    bool have_sip_pass  = form_get(body, "sip_pass",  sip_pass,  sizeof(sip_pass));
    bool have_sip_port  = form_get(body, "sip_port",  sip_port_s, sizeof(sip_port_s));
    bool have_sip_lport = form_get(body, "sip_local_port", sip_lport_s, sizeof(sip_lport_s));
    bool have_rtp_port  = form_get(body, "rtp_port",  rtp_port_s, sizeof(rtp_port_s));
    bool have_tx_power  = form_get(body, "wifi_tx_power_dbm", tx_power_s, sizeof(tx_power_s));
    bool have_sip_exp   = form_get(body, "sip_expires", sip_exp_s, sizeof(sip_exp_s));
    bool have_sip_trans = form_get(body, "sip_transport", sip_transp, sizeof(sip_transp));
    bool have_sip_auth  = form_get(body, "sip_auth_user", sip_authuser, sizeof(sip_authuser));
    bool have_sip_out   = form_get(body, "sip_outbound",  sip_outbound, sizeof(sip_outbound));
    bool have_sip_realm = form_get(body, "sip_realm",     sip_realm,    sizeof(sip_realm));
    bool have_sip_srtp  = form_get(body, "sip_srtp",      sip_srtp,     sizeof(sip_srtp));
    bool have_sip_stun  = form_get(body, "sip_stun",      sip_stun,     sizeof(sip_stun));
    // Present only when the manual form's "anonymous" box is ticked. Its
    // presence (not its value) is the signal to clear a stored password.
    bool have_sip_anon  = form_get(body, "sip_anon",      sip_anon_s,   sizeof(sip_anon_s));
    bool have_sync_en   = form_get(body, "sync_enabled",  sync_en_s,    sizeof(sync_en_s));
    bool have_log_known = form_get(body, "log_known_calls", log_known_s, sizeof(log_known_s));
    bool have_anon_announce = form_get(body, "anon_announce", anon_announce_s,
                                       sizeof(anon_announce_s));
    bool have_log_info  = form_get(body, "log_info", log_info_s, sizeof(log_info_s));
    bool have_led_quiet = form_get(body, "led_quiet", led_quiet_s, sizeof(led_quiet_s));
    bool have_lcd_flip  = form_get(body, "lcd_flip",  lcd_flip_s,  sizeof(lcd_flip_s));
    bool have_auto_upd  = form_get(body, "auto_update",   auto_update_s, sizeof(auto_update_s));
    bool have_channel   = form_get(body, "channel",       channel_s,     sizeof(channel_s));
    bool have_crash_rep = form_get(body, "crash_report",  crash_rep_s,   sizeof(crash_rep_s));
    bool have_test_call = form_get(body, "accept_test_calls", test_calls_s, sizeof(test_calls_s));
    bool have_bl_wild   = form_get(body, "blocklist_wildcards", bl_wild_s, sizeof(bl_wild_s));
    bool have_bl_en     = form_get(body, "blocklist_enabled", bl_enabled_s, sizeof(bl_enabled_s));
    bool have_auth_lvl  = form_get(body, "auth_level", auth_lvl_s, sizeof(auth_lvl_s));
    bool have_auth_ro   = form_get(body, "auth_readonly", auth_ro_s, sizeof(auth_ro_s));
    bool have_spam_names = form_get(body, "spam_names", spam_names, sizeof(spam_names));
    bool have_pb_url     = form_get(body, "pb_url",    pb_url,    sizeof(pb_url));
    bool have_pb_token   = form_get(body, "pb_token",  pb_token,  sizeof(pb_token));
    bool have_min_direct = form_get(body, "min_direct_votes", min_direct_s, sizeof(min_direct_s));
    bool have_min_range  = form_get(body, "min_range_votes",  min_range_s,  sizeof(min_range_s));
    bool have_smtp_host  = form_get(body, "smtp_host",     smtp_host,   sizeof(smtp_host));
    bool have_smtp_port  = form_get(body, "smtp_port",     smtp_port_s, sizeof(smtp_port_s));
    bool have_smtp_sec   = form_get(body, "smtp_security", smtp_sec,    sizeof(smtp_sec));
    bool have_smtp_user  = form_get(body, "smtp_user",     smtp_user,   sizeof(smtp_user));
    bool have_smtp_pass  = form_get(body, "smtp_pass",     smtp_pass,   sizeof(smtp_pass));
    bool have_smtp_from  = form_get(body, "smtp_from",     smtp_from,   sizeof(smtp_from));
    bool have_smtp_to    = form_get(body, "smtp_to",       smtp_to,     sizeof(smtp_to));
    bool have_webhook    = form_get(body, "webhook_url",   webhook_url, WEBHOOK_FIELD_CAP);
    char *cd_url  = webhook_url + WEBHOOK_FIELD_CAP + WEBHOOK_LIST_CAP;
    char *cd_user = cd_url + CARDDAV_URL_FIELD;
    char *cd_pass = cd_user + CARDDAV_CRED_FIELD;
    bool have_cd_url     = form_get(body, "carddav_url",   cd_url,  CARDDAV_URL_FIELD);
    bool have_cd_user    = form_get(body, "carddav_user",  cd_user, CARDDAV_CRED_FIELD);
    bool have_cd_pass    = form_get(body, "carddav_pass",  cd_pass, CARDDAV_CRED_FIELD);
    bool have_mail_err   = form_get(body, "mail_on_error", mail_err_s,  sizeof(mail_err_s));
    bool have_mail_spam  = form_get(body, "mail_on_spam",  mail_spam_s, sizeof(mail_spam_s));
    bool have_mail_only  = form_get(body, "mail_spam_only", mail_only_s, sizeof(mail_only_s));
    bool have_mail_upd   = form_get(body, "mail_on_update", mail_upd_s, sizeof(mail_upd_s));
    bool have_tz         = form_get(body, "timezone",      tz_s,        sizeof(tz_s));
    bool have_ui_lang    = form_get(body, "ui_lang",       ui_lang_s,   sizeof(ui_lang_s));
    bool have_dial_pfx   = form_get(body, "dial_prefix",   dial_prefix_s, sizeof(dial_prefix_s));
#ifdef ESP_PLATFORM
    // The Linux service runs under the host's name; there is none of its own.
    bool have_hostname   = form_get(body, "hostname",      hostname_s,  sizeof(hostname_s));
    // Board hardware (#730): the stick's own LED and display.
    bool have_led_hw     = form_get(body, "led_hw",        led_hw_s,    sizeof(led_hw_s));
    bool have_display    = form_get(body, "display",       display_s,   sizeof(display_s));
#if DISPLAY_PRESENT
    bool have_display_dim = form_get(body, "display_dim",  display_dim_s, sizeof(display_dim_s));
#endif
#else
    bool have_hostname   = false;
    bool have_led_hw     = false;
    bool have_display    = false;
#endif
    bool have_fb_pb      = form_get(body, "fb_phonebook", fb_pb_id_s, sizeof(fb_pb_id_s));
    bool have_fb_pb_name = form_get(body, "fb_phonebook_name", fb_pb_name_s, sizeof(fb_pb_name_s));
    bool have_ab_mode    = form_get(body, "ab_mode",            ab_mode_s,  sizeof(ab_mode_s));
    bool have_vad_db     = form_get(body, "vad_silence_db",     vad_db_s,   sizeof(vad_db_s));
    bool have_vad_ms     = form_get(body, "vad_min_silence_ms", vad_ms_s,   sizeof(vad_ms_s));
    bool have_cn_level   = form_get(body, "comfort_noise_level", cn_level_s, sizeof(cn_level_s));
    bool have_dlg_spk    = form_get(body, "dialog_speaker",     dlg_spk_s,  sizeof(dlg_spk_s));
#if PB_CALL_RECORDING
    bool have_rec_en     = form_get(body, "rec_enabled",        rec_en_s,   sizeof(rec_en_s));
    bool have_rec_notice = form_get(body, "rec_notice",         rec_notice_s, sizeof(rec_notice_s));
#endif
    free(body);
    // Phonebook selection for new contacts: only a decimal ID is stored, so
    // a malformed value can't reach the SOAP argument later. An empty field
    // clears the selection (back to "ask on the next add").
    if (have_fb_pb) {
        for (const char *p = fb_pb_id_s; *p; p++) {
            if (*p < '0' || *p > '9') { have_fb_pb = false; break; }
        }
    }

    // POSIX TZ string (e.g. "CET-1CEST,M3.5.0,M10.5.0/3"): accept only a
    // sane length of printable ASCII so a malformed POST can never feed
    // garbage into setenv/tzset. An empty / rejected value leaves the
    // stored timezone untouched. The browser derives this from its own
    // DST rules — newlib has no IANA database to map "Europe/Berlin".
    const char *timezone = NULL;
    if (have_tz) {
        size_t n = strlen(tz_s);
        bool ok = n >= 2 && n < sizeof(tz_s);
        for (size_t i = 0; ok && i < n; i++) {
            unsigned char ch = (unsigned char)tz_s[i];
            if (ch < 0x20 || ch >= 0x7f) ok = false;
        }
        if (ok) timezone = tz_s;
    }

    const char *new_host = have_sip_host && sip_host[0] ? sip_host : NULL;
    // A changed registrar (provider / manual edit moving to a different
    // box) invalidates the Fritz!Box-supplied extension number — blank
    // it out explicitly so the dashboard does not keep showing it.
    const char *clear_int_num = NULL;
    if (new_host && strcmp(new_host, config_sip_host()) != 0) {
        clear_int_num = "";
    }

    // OTA channel: only the two known channels are accepted. An
    // unrecognised value is ignored (left unchanged) rather than
    // persisted, so a malformed POST can never write a string the
    // manifest-URL builder would have to defend against.
    const char *channel = NULL;
    if (have_channel && (strcmp(channel_s, "stable") == 0 ||
                         strcmp(channel_s, "beta")   == 0)) {
        channel = channel_s;
    }

    // SMTP security: accept only the two known modes; anything else is
    // ignored (left unchanged) rather than persisted, mirroring the OTA
    // channel guard. config_smtp_security() clamps on read too.
    const char *smtp_security = NULL;
    if (have_smtp_sec && (strcmp(smtp_sec, "tls") == 0 ||
                          strcmp(smtp_sec, "starttls") == 0)) {
        smtp_security = smtp_sec;
    }

    // Status-mail recipients: a ';'-separated list (see mail_rcpt.h). The UI
    // validates it, but the API is open, so re-check here and ignore (leave
    // unchanged) a spec that would not survive being stored: one that is too
    // long for the NVS field, or whose entries do not all fit. Storing a
    // clipped address is the failure worth preventing — it would silently
    // mail the household's status report to whoever owns the shortened
    // address. An empty value is accepted: that is how the UI clears the
    // recipient and turns the status mail off.
    const char *smtp_to_val = NULL;
    if (have_smtp_to) {
        mail_rcpt_list_t rcpts;
        mail_rcpt_parse(smtp_to, &rcpts);
        if (strlen(smtp_to) < MAIL_RCPT_SPEC_CAP && !rcpts.dropped)
            smtp_to_val = smtp_to;
        else
            pb_log_warn(TAG, "smtp_to rejected: too long or too many recipients");
    }

    // Caller-name patterns: reject a spec that would not survive storage in
    // full, for the same reason as the recipient list — a clipped pattern is a
    // *shorter* pattern and would block more callers than the user wrote. An
    // empty value is accepted: that is how the UI turns the name filter off.
    const char *spam_names_val = NULL;
    if (have_spam_names) {
        name_filter_t nf;
        name_filter_parse(spam_names, &nf);
        if (strlen(spam_names) < NAME_FILTER_SPEC_CAP && !nf.dropped)
            spam_names_val = spam_names;
        else
            pb_log_warn(TAG, "spam_names rejected: pattern too long or too many patterns");
    }

    // UI/content locale: accept only a well-formed code (validated the same
    // way the getter clamps on read), so a malformed POST can never write a
    // value that the asset-URL / file-name builder would have to
    // defend against. An unrecognised value is ignored (left unchanged).
    const char *ui_lang = (have_ui_lang && config_lang_code_valid(ui_lang_s))
                          ? ui_lang_s : NULL;

    // Country of the line — same guard: the value is prepended to a caller
    // ID that becomes an API URL and a SHA-1 lookup key, so only the "+NN"
    // shape the getter accepts is written; anything else is ignored.
    const char *dial_prefix = (have_dial_pfx && config_dial_prefix_valid(dial_prefix_s))
                              ? dial_prefix_s : NULL;
    if (have_dial_pfx && dial_prefix == NULL) {
        pb_log_warn(TAG, "dial_prefix rejected: expected \"+NN\"");
    }

    // Answer-bot mode and dialog settings (#429): only the two known modes,
    // a well-formed speaker id and values inside the documented ranges. Unlike
    // the older fields above (ignored with a WARN, the rest saved), an invalid
    // one refuses the WHOLE request — 400 naming the field(s), nothing
    // applied — so a caller never reads "Saved." for a value that was not.
    // An empty numeric field means "unchanged".
    char rejected[160] = "";
    strbuf_t rej = sb_init(rejected, sizeof(rejected));
    int tx_power = 0;
    if (have_tx_power && tx_power_s[0]) {
        bool numeric = true;
        for (const char *p = tx_power_s; *p; p++) {
            if (*p < '0' || *p > '9') {
                numeric = false;
                break;
            }
        }
        int value = atoi(tx_power_s);
        if (numeric && config_wifi_tx_power_dbm_valid(value)) {
            tx_power = value;
        } else {
            sb_appendf(&rej, "%swifi_tx_power_dbm (%d..%d)", rej.len ? ", " : "",
                       CONFIG_WIFI_TX_POWER_MIN_DBM, CONFIG_WIFI_TX_POWER_MAX_DBM);
        }
    }
    // Level of the access protection (#890). Reached with protection on, so
    // only with a session; with it off the level has no effect, and turning it
    // on (/auth/start) sets it anew. "settings" without auth_readonly means
    // actions allowed, the default.
    const char *auth_level = NULL;
    const char *auth_readonly = have_auth_ro
        ? (strcmp(auth_ro_s, "0") == 0 ? "0" : "1") : NULL;
    if (have_auth_lvl) {
        if (strcmp(auth_lvl_s, CONFIG_AUTH_LEVEL_SETTINGS) == 0) {
            auth_level = auth_lvl_s;
            if (!auth_readonly) auth_readonly = "0";
        } else if (strcmp(auth_lvl_s, "all") == 0) {
            auth_level = "";
        } else {
            sb_appendf(&rej, "%sauth_level (settings or all)", rej.len ? ", " : "");
        }
    }
    const char *ab_mode = NULL;
    if (have_ab_mode) {
        if (config_ab_mode_valid(ab_mode_s)) ab_mode = ab_mode_s;
        else sb_appendf(&rej, "%sab_mode (announcement or dialog)", rej.len ? ", " : "");
    }
    const char *dialog_speaker = NULL;
    if (have_dlg_spk) {
        // The user's choice; "" asks the next sync to pick again.
        if (config_dialog_speaker_valid(dlg_spk_s)) dialog_speaker = dlg_spk_s;
        else sb_appendf(&rej, "%sdialog_speaker ([a-z][a-z0-9-]{0,15} or empty)",
                        rej.len ? ", " : "");
    }
    int vad_db = 0, vad_ms = 0, cn_level = 0;
    if (have_vad_db && vad_db_s[0]) {
        int v = atoi(vad_db_s);
        if (config_vad_silence_db_valid(v)) vad_db = v;
        else sb_appendf(&rej, "%svad_silence_db (%d..%d)", rej.len ? ", " : "",
                        CONFIG_VAD_SILENCE_DB_MIN, CONFIG_VAD_SILENCE_DB_MAX);
    }
    if (have_vad_ms && vad_ms_s[0]) {
        int v = atoi(vad_ms_s);
        if (config_vad_min_silence_ms_valid(v)) vad_ms = v;
        else sb_appendf(&rej, "%svad_min_silence_ms (%d..%d)", rej.len ? ", " : "",
                        CONFIG_VAD_MIN_SILENCE_MS_MIN, CONFIG_VAD_MIN_SILENCE_MS_MAX);
    }
    if (have_cn_level && cn_level_s[0]) {
        int v = atoi(cn_level_s);
        if (config_comfort_noise_db_valid(v)) cn_level = v;
        else sb_appendf(&rej, "%scomfort_noise_level (%d..%d)", rej.len ? ", " : "",
                        CONFIG_COMFORT_NOISE_DB_MIN, CONFIG_COMFORT_NOISE_DB_MAX);
    }
    // Host name (#714): trimmed and lower-cased; "" goes back to the default.
    char hostname_val[HOSTNAME_CAP];
    const char *hostname = NULL;
    if (have_hostname) {
        if (hostname_normalize(hostname_s, hostname_val, sizeof(hostname_val)))
            hostname = hostname_val;
        else sb_appendf(&rej, "%shostname (a-z, 0-9 and -, 1..%d characters, "
                        "no - at the start or end)", rej.len ? ", " : "",
                        HOSTNAME_MAX_LEN);
    }
#ifdef ESP_PLATFORM
    if (have_led_hw || have_display) {
        const char *why = board_check_settings(have_led_hw ? led_hw_s : NULL,
                                               have_display ? display_s : NULL);
        if (why) sb_appendf(&rej, "%shardware (%s)", rej.len ? ", " : "", why);
    }
#endif
#if DISPLAY_PRESENT
    // A longer value than a setting has arrives clipped to the field and is
    // refused with it; "always" only where the board offers it.
    if (have_display_dim && !dm_dim_valid(display_dim_s, DISPLAY_DIM_ALWAYS_OK)) {
        sb_appendf(&rej, "%sdisplay_dim (30, 60, 120, 300%s or empty)",
                   rej.len ? ", " : "", DISPLAY_DIM_ALWAYS_OK ? ", always" : "");
    }
#endif
    // Call webhook (#843): up to WEBHOOK_MAX_URLS plain-http URLs that fit
    // in full (a clipped URL would post the household's calls somewhere
    // else), one per line; empty turns it off. The refusal names the line,
    // which the web UI reads back. Whether a host is in the home network
    // needs DNS; webhook.c checks that on every delivery.
    const char *webhook_val = NULL;
    if (have_webhook) {
        char *list = webhook_url + WEBHOOK_FIELD_CAP;
        int line = 0;
        webhook_list_result_t wr = strlen(webhook_url) >= WEBHOOK_FIELD_CAP - 1
                ? WEBHOOK_LIST_BAD_URL
                : webhook_list_normalize(webhook_url, list, &line);
        if (wr == WEBHOOK_LIST_OK) {
            webhook_val = list;
        } else if (wr == WEBHOOK_LIST_TOO_MANY) {
            sb_appendf(&rej, "%swebhook_url line %d (more than %d URLs)",
                       rej.len ? ", " : "", line, WEBHOOK_MAX_URLS);
        } else if (line) {
            sb_appendf(&rej, "%swebhook_url line %d (a plain http URL, at most "
                       "%d characters)", rej.len ? ", " : "", line,
                       WEBHOOK_URL_CAP - 1);
        } else {
            sb_appendf(&rej, "%swebhook_url (too long)", rej.len ? ", " : "");
        }
    }
    // Address book (#765): a URL that fits in full and can be requested;
    // credentials that fit in full (a clipped password would only fail later
    // as "HTTP 401").
    if (have_cd_url && !carddav_url_valid(cd_url, CONFIG_CARDDAV_URL_CAP)) {
        sb_appendf(&rej, "%scarddav_url (an http:// or https:// URL, at most %d "
                   "characters)", rej.len ? ", " : "", CONFIG_CARDDAV_URL_CAP - 1);
    }
    if ((have_cd_user && strlen(cd_user) >= CARDDAV_CRED_FIELD - 1)
            || (have_cd_pass && strlen(cd_pass) >= CARDDAV_CRED_FIELD - 1)) {
        sb_appendf(&rej, "%scarddav user or password (at most %d characters)",
                   rej.len ? ", " : "", CARDDAV_CRED_FIELD - 2);
    }
    if (rej.len) {
        // Clamped (sb.truncated) is fine: the first field names the problem.
        char msg[200];
        snprintf(msg, sizeof(msg), "Invalid: %s. Nothing was saved.", rejected);
        pb_log_warn(TAG, "settings refused: %s", msg);
        free(webhook_url);
        send_fail_code(req, "400 Bad Request", "invalid", msg);
        return WEB_HTTP_OK;
    }

    bool new_dialog_mode = ab_mode ? strcmp(ab_mode, "dialog") == 0
                                   : config_ab_dialog();
    bool new_anon_announce = have_anon_announce
                           ? anon_announce_s[0] == '1'
                           : config_anon_announce();
    if (storage_anon_dialog_exclusive() && new_dialog_mode && new_anon_announce) {
        free(webhook_url);
        send_fail_code(req, "409 Conflict", "storage_conflict",
                       "Dialog mode and the suppressed-number announcement "
                       "cannot both be enabled with this device's storage.");
        return WEB_HTTP_OK;
    }

    config_update_t u = {
        .sip_host   = new_host,
        // Port present in the form writes through; absent (a partial
        // update such as a settings toggle) leaves the stored value
        // alone. An empty *or* "0" field both mean "auto" (0 → DNS-SRV /
        // transport default): this matches the prefill, which renders a
        // stored 0 as an empty field, and lets a provider switch clear a
        // stale pinned port back to auto.
        .has_sip_port = have_sip_port,
        .sip_port     = have_sip_port && sip_port_s[0] ? atoi(sip_port_s) : 0,
        // Local bind ports. Present-but-empty field → 0 → reset to the
        // built-in default (15060 / 16000); absent → leave unchanged.
        .has_sip_local_port = have_sip_lport,
        .sip_local_port     = have_sip_lport && sip_lport_s[0] ? atoi(sip_lport_s) : 0,
        .has_rtp_port       = have_rtp_port,
        .rtp_port           = have_rtp_port && rtp_port_s[0] ? atoi(rtp_port_s) : 0,
        .wifi_tx_power_dbm  = tx_power,
        .sip_user   = have_sip_user && sip_user[0]  ? sip_user  : NULL,
        // Password resolution, in order:
        //   - "anonymous" box ticked → "" : explicitly clear the stored
        //     password (the only way to reach a passwordless account like
        //     anonymous@t-online.de once a password was ever saved).
        //   - non-empty field         → use it.
        //   - empty field, no box     → NULL : keep existing, so the user
        //     need not retype it when editing other fields.
        .sip_pass   = have_sip_anon                 ? ""
                    : have_sip_pass && sip_pass[0]  ? sip_pass
                    : NULL,
        .sip_expires = have_sip_exp && sip_exp_s[0] ? atoi(sip_exp_s) : 0,
        .sip_internal_number = clear_int_num,
        // Extended SIP parameters: explicit empty string clears, missing
        // field (e.g. manual form without expert row visible) leaves
        // current value untouched.
        .sip_transport = have_sip_trans ? sip_transp   : NULL,
        .sip_auth_user = have_sip_auth  ? sip_authuser : NULL,
        .sip_outbound  = have_sip_out   ? sip_outbound : NULL,
        .sip_realm     = have_sip_realm ? sip_realm    : NULL,
        .sip_srtp      = have_sip_srtp  ? sip_srtp     : NULL,
        .sip_stun      = have_sip_stun  ? sip_stun     : NULL,
        .sync_enabled    = have_sync_en   ? sync_en_s    : NULL,
        .log_known_calls = have_log_known ? log_known_s  : NULL,
        .anon_announce   = have_anon_announce ? anon_announce_s : NULL,
        .log_info        = have_log_info  ? log_info_s   : NULL,
        .led_quiet       = have_led_quiet ? led_quiet_s  : NULL,
        .lcd_flip        = have_lcd_flip  ? lcd_flip_s   : NULL,
#if DISPLAY_PRESENT
        .display_dim     = have_display_dim ? display_dim_s : NULL,
#endif
        .led_hw          = have_led_hw    ? led_hw_s     : NULL,
        .display         = have_display   ? display_s    : NULL,
        .auto_update     = have_auto_upd  ? auto_update_s : NULL,
        .ota_channel     = channel,
        .crash_report    = have_crash_rep ? crash_rep_s   : NULL,
        .accept_test_calls = have_test_call ? test_calls_s : NULL,
        .blocklist_wildcards = have_bl_wild ? bl_wild_s : NULL,
        .blocklist_enabled   = have_bl_en   ? bl_enabled_s : NULL,
        .auth_level          = auth_level,
        .auth_readonly       = auth_readonly,
        .spam_names          = spam_names_val,
        .fritzbox_phonebook      = have_fb_pb      ? fb_pb_id_s   : NULL,
        .fritzbox_phonebook_name = have_fb_pb_name ? fb_pb_name_s : NULL,
        .phoneblock_base_url = have_pb_url   && pb_url[0]   ? pb_url   : NULL,
        .phoneblock_token    = have_pb_token && pb_token[0] ? pb_token : NULL,
        .min_direct_votes = have_min_direct && min_direct_s[0] ? atoi(min_direct_s) : 0,
        // 0 is a meaningful value here (= disable range), so use the
        // explicit-flag setter pattern. Empty form field = leave alone.
        .has_min_range_votes = have_min_range && min_range_s[0],
        .min_range_votes     = have_min_range && min_range_s[0] ? atoi(min_range_s) : 0,
        // SMTP. Text fields write through when present (a present-but-empty
        // field clears the value — how the user disables mail by emptying
        // the recipient/host). Port: present-but-empty → 0 = "auto" (derive
        // 465/587 from the security mode). Password follows the SIP rule:
        // empty keeps the stored one, so editing other fields doesn't force
        // a re-type.
        .smtp_host     = have_smtp_host ? smtp_host : NULL,
        .has_smtp_port = have_smtp_port,
        .smtp_port     = have_smtp_port && smtp_port_s[0] ? atoi(smtp_port_s) : 0,
        .smtp_security = smtp_security,
        .smtp_user     = have_smtp_user ? smtp_user : NULL,
        .smtp_pass     = have_smtp_pass && smtp_pass[0] ? smtp_pass : NULL,
        .smtp_from     = have_smtp_from ? smtp_from : NULL,
        .smtp_to       = smtp_to_val,
        // Address book (#765): the password follows the SMTP rule — empty
        // keeps the stored one, so it is write-only towards the web UI.
        .carddav_url   = have_cd_url  ? cd_url  : NULL,
        .carddav_user  = have_cd_user ? cd_user : NULL,
        .carddav_pass  = have_cd_pass && cd_pass[0] ? cd_pass : NULL,
        .mail_on_error = have_mail_err  ? mail_err_s  : NULL,
        .mail_on_spam  = have_mail_spam ? mail_spam_s : NULL,
        .mail_spam_only = have_mail_only ? mail_only_s : NULL,
        .mail_on_update = have_mail_upd ? mail_upd_s  : NULL,
        .webhook_urls  = webhook_val,
        .timezone      = timezone,
        .ui_lang       = ui_lang,
        .dial_prefix   = dial_prefix,
        .hostname      = hostname,
        .ab_mode            = ab_mode,
        .vad_silence_db     = vad_db,
        .vad_min_silence_ms = vad_ms,
        .comfort_noise_db   = cn_level,
        .dialog_speaker     = dialog_speaker,
#if PB_CALL_RECORDING
        .rec_enabled        = have_rec_en ? (strcmp(rec_en_s, "1") == 0 ? "1" : "0") : NULL,
        .rec_notice         = have_rec_notice ? (strcmp(rec_notice_s, "1") == 0 ? "1" : "0") : NULL,
#endif
    };

    // Snapshot the PhoneBlock token before the update so we can detect
    // a fresh activation and kick off the blocklist sync immediately —
    // otherwise the user would wait up to 24 h for the local cache.
    char old_token[64];
    strncpy(old_token, config_phoneblock_token(), sizeof(old_token) - 1);
    old_token[sizeof(old_token) - 1] = '\0';

    // Snapshot the locale too: a change means the device needs a different
    // announcement (and mail pack) from the CDN.
    char old_lang[12];
    strncpy(old_lang, config_ui_lang(), sizeof(old_lang) - 1);
    old_lang[sizeof(old_lang) - 1] = '\0';

    char old_hostname[HOSTNAME_CAP];
    snprintf(old_hostname, sizeof(old_hostname), "%s", config_hostname());

    uint64_t old_sip = sip_config_digest();
    bool old_dialog = config_ab_dialog();
    bool old_anon_announce = config_anon_announce();
#if PB_CALL_RECORDING
    bool old_rec_notice = config_rec_enabled() && config_rec_notice();
#endif
    char old_speaker[DIALOG_SPEAKER_CAP];
    snprintf(old_speaker, sizeof(old_speaker), "%s", config_dialog_speaker());

    // A changed address book (URL or credentials) is fetched right away; a
    // cleared URL removes the list.
    // URL or user point somewhere else: the address book found from them
    // goes, the next run discovers anew.
    bool cd_target = (u.carddav_url && strcmp(u.carddav_url, config_carddav_url()) != 0)
        || (u.carddav_user && strcmp(u.carddav_user, config_carddav_user()) != 0);
    bool cd_changed = cd_target
        || (u.carddav_pass && strcmp(u.carddav_pass, config_carddav_pass()) != 0);

    int err = config_update(&u);
    memset(cd_pass, 0, CARDDAV_CRED_FIELD);
    free(webhook_url);
    if (err != PB_KV_OK) {
        web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "nvs write failed");
        return WEB_HTTP_OK;
    }

    // Apply a changed timezone to the running clock immediately so daily
    // jobs and the dashboard reflect it without a reboot.
    if (timezone) time_sync_set_timezone(config_timezone());

#ifdef ESP_PLATFORM
    if (u.wifi_tx_power_dbm) {
        esp_err_t tx_power_err = wifi_apply_tx_power();
        if (tx_power_err != ESP_OK) {
            ESP_LOGE(TAG, "Wi-Fi TX power saved but not applied: %s",
                     esp_err_to_name(tx_power_err));
            web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR,
                                "Wi-Fi TX power saved but not applied");
            return WEB_HTTP_OK;
        }
    }

    // A new host name: mDNS switches now, DHCP carries it from the next
    // request on. Nothing is restarted for it (#714).
    if (hostname && strcmp(old_hostname, config_hostname()) != 0) {
        wifi_apply_hostname();
    }
#else
    (void)old_hostname;
#endif

#if DISPLAY_PRESENT
    // Turn the display right away, so the user sees the effect of the
    // checkbox while still holding the stick.
    if (have_lcd_flip) {
        display_set_flipped(config_lcd_flipped());
    }
    if (have_display_dim) {
        display_dim_changed();
    }
#endif
#ifdef ESP_PLATFORM
    // New LED / display: applied now. A display going off first, a display
    // coming on last — the LED's reconfiguration is synchronous, so pins
    // only change hands once the previous owner released them.
    if (have_led_hw || have_display) {
        board_led_t led;
        bool disp;
        board_effective(&led, &disp);
#if DISPLAY_PRESENT
        if (!disp) display_set_enabled(false);
#endif
        status_led_reconfigure();
#if DISPLAY_PRESENT
        if (disp) display_set_enabled(true);
#endif
    }
#endif

    if (cd_changed) {
        carddav_sync_settings_changed(cd_target);
        if (carddav_sync_configured()) blocklist_sync_trigger_now();
        else carddav_sync_clear();
    }

    if (strcmp(old_token, config_phoneblock_token()) != 0
            && config_phoneblock_token()[0] != '\0') {
        // Token just arrived (or was rotated). Fire a sync; the trigger
        // is a no-op when one is already in flight, so this never
        // disrupts an ongoing run.
        blocklist_sync_trigger_now();
    }

    // Switched to dialog mode (#429): the own recording goes now — dialog
    // mode and an own recording do not coexist, the flash holds the clip set
    // in their place. The web UI asked the user before posting the switch.
    if (!old_dialog && config_ab_dialog() && announcement_is_custom()) {
        pb_log_info(TAG, "dialog mode on — own announcement deleted");
        announcement_reset();
    }

    if (old_anon_announce != config_anon_announce()) {
        if (!config_anon_announce()) announcement_anon_remove_localized();
        i18n_sync_trigger_now();
    }

#if PB_CALL_RECORDING
    // The recording notice (#961) is only kept while it is played: the sync
    // fetches or removes it.
    if (old_rec_notice != (config_rec_enabled() && config_rec_notice())) {
        i18n_sync_trigger_now();
    }
#endif

    // Choosing a CDN speaker (#429) replaces an own dialog set: only one set
    // fits on flash. The web UI asked the user before posting the choice.
    bool own_dropped = false;
    if (dialog_speaker && config_ab_dialog() && dialog_store_has_own()) {
        if (dialog_store_upload_active()) {
            pb_log_warn(TAG, "own dialog set kept: its upload is still running");
        } else {
            dialog_store_drop_index();
            dialog_store_remove_others(NULL);   // the speaker list stays
            own_dropped = true;
            pb_log_info(TAG, "speaker '%s' chosen — own dialog set deleted",
                        config_dialog_speaker()[0] ? config_dialog_speaker() : "(none)");
        }
    }

    // Locale changed: pull the matching announcement / mail pack now so the
    // user doesn't wait for the daily i18n slot. No-op if one is in flight.
    // A switch of the answer-bot mode fetches (or removes) the dialog clips,
    // another speaker its set.
    if (strcmp(old_lang, config_ui_lang()) != 0 || old_dialog != config_ab_dialog() ||
        strcmp(old_speaker, config_dialog_speaker()) != 0 || own_dropped) {
        i18n_sync_trigger_now();
    }

    // Re-register when a SIP setting changed, or when the SIP form itself
    // was submitted (saving it unchanged is how a user retries a failed
    // registration). The same endpoint stores unrelated toggles (LED,
    // display, mail, ...); re-registering on those dropped a working
    // registration for nothing. Manual edit / provider preset — no
    // Fritz!Box-internal extension race to absorb, no settle delay needed.
    bool sip_changed = have_sip_host || sip_config_digest() != old_sip;
    if (sip_changed) {
        sip_register_request_reload(false);
    }

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    cJSON_AddStringToObject(root, "message", sip_changed ? "Saved, re-registering." : "Saved.");
    send_json(req, root);
    return WEB_HTTP_OK;
}

// Receive up to `cap` bytes from the request body into `buf`.
// Returns bytes read, or a negative error code. NUL-terminates.
static int recv_body(web_http_request_t *req, char *buf, int cap)
{
    int total = web_http_body_length(req);
    if (total <= 0 || total > cap - 1) return -1;
    int got = 0;
    while (got < total) {
        int n = web_http_read_body(req, buf + got, total - got);
        if (n <= 0) return -1;
        got += n;
    }
    buf[got] = '\0';
    return got;
}

static void send_fail(web_http_request_t *req, const char *message)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", false);
    cJSON_AddStringToObject(root, "message", message);
    web_http_set_status(req, "400 Bad Request");
    send_json(req, root);
}

// Common tail for both Fritz!Box provisioning paths (direct setup and
// the post-2FA retry): register the dongle's TR-064 app instance (best
// effort, see below), persist the freshly provisioned SIP profile, kick
// off a re-register, and emit the success JSON. `res` must come from a
// successful tr064_provision_sip_client(); `auth_token` is the 2FA token
// when one is in play, NULL otherwise.
static web_http_error_t finish_fritzbox_setup(web_http_request_t *req,
        const char *fritz_host, const char *fritz_user,
        const char *fritz_pass, const char *auth_token,
        const tr064_sip_result_t *res)
{
    // Best-effort dedicated app instance on the box: gives the sync task
    // its own Phone-rights-only credentials so we don't have to persist
    // the admin password. Failure (older Fritz!OS without AppSetup, a
    // rate-limit, …) is logged but non-fatal — SIP still works, only the
    // sync feature stays disabled.
    char app_user[32] = "";
    char app_pass[40] = "";
    int  app_err_code = 0;
    char app_err_msg[128] = "";
    int app_err = tr064_register_dongle_app(
        fritz_host, 49000, fritz_user, fritz_pass, auth_token,
        app_user, sizeof(app_user),
        app_pass, sizeof(app_pass),
        &app_err_code, app_err_msg, sizeof(app_err_msg));
    if (app_err != PB_OK) {
        // ERROR, not WARN: failing to register the TR-064 app leaves the
        // blocklist sync to the Fritz!Box disabled — a real loss of
        // function worth surfacing (and shipping via the log beacon),
        // not transient noise.
        pb_log_err(TAG,
            "RegisterApp failed (code %d, %s) — sync feature disabled",
            app_err_code, app_err_msg);
        app_user[0] = '\0';
        app_pass[0] = '\0';
    }

    // Persist as a *complete* new SIP profile: reset the expert
    // parameters to the Fritz!Box happy-path defaults so stale
    // transport/realm/srtp/port from an earlier manual or provider setup
    // can't survive config_update()'s merge and break the new UDP/5060
    // registration (#363).
    config_update_t u = {
        .sip_host = fritz_host,
        .has_sip_port = true,
        .sip_port = 5060,
        .sip_user = res->sip_user,
        .sip_pass = res->sip_pass,
        .sip_internal_number = res->internal_number,
        .sip_transport = "udp",
        .sip_auth_user = "",
        .sip_outbound  = "",
        .sip_realm     = "",
        .sip_srtp      = "off",
        .sip_stun      = "",
        .fritzbox_app_user = app_user,
        .fritzbox_app_pass = app_pass,
    };
    if (config_update(&u) != PB_KV_OK) {
        send_fail(req, "NVS write failed.");
        return WEB_HTTP_OK;
    }
    // TR-064 just provisioned a new extension on the Fritz!Box — give the
    // box 1.5 s to make it live before the first REGISTER, otherwise it
    // hits a not-yet-active slot and falls into 30 s retry.
    sip_register_request_reload(true);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "message",
        "Extension created. The dongle is registering now — "
        "see the status bar above for the current state.");
    cJSON_AddStringToObject(root, "sip_user", res->sip_user);
    cJSON_AddStringToObject(root, "internal_number", res->internal_number);
    cJSON_AddBoolToObject  (root, "app_registered", app_user[0] != '\0');
    send_json(req, root);
    return WEB_HTTP_OK;
}

// Shown when the box refuses TR-064 for apps altogether (#651): neither
// the username nor the password is the problem then.
static const char FRITZ_APP_ACCESS_OFF[] =
    "The Fritz!Box does not allow access for apps (TR-064). "
    "Enable \"Allow access for apps\" under Home Network → Network → "
    "Network Settings and try again.";

// Answer to a setup that found other dongles' PhoneBlock entries on the box
// (#708): nothing was written, the wizard asks whether to replace one of
// them or to add this dongle as a further device, and re-posts the form
// with on_conflict=replace:<username> or on_conflict=add. `name` and
// `number` of an entry are left out when the box did not report them.
static void send_fritzbox_conflict(web_http_request_t *req, const sip_pick_t *pick)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", false);
    cJSON_AddBoolToObject(root, "conflict", true);
    cJSON *entries = cJSON_AddArrayToObject(root, "entries");
    for (int i = 0; entries && i < pick->entry_count; i++) {
        const sip_client_t *c = &pick->entries[i];
        cJSON *e = cJSON_CreateObject();
        if (!e) break;
        cJSON_AddStringToObject(e, "username", c->username);
        if (c->name[0])   cJSON_AddStringToObject(e, "name",   c->name);
        if (c->number[0]) cJSON_AddStringToObject(e, "number", c->number);
        cJSON_AddItemToArray(entries, e);
    }
    cJSON *add_as = cJSON_AddObjectToObject(root, "add_as");
    if (add_as) {
        cJSON_AddStringToObject(add_as, "username", pick->add_username);
        cJSON_AddStringToObject(add_as, "name",     pick->add_name);
    }
    // English fallback for direct API consumers; the UI renders the
    // localised question from the fields above.
    cJSON_AddStringToObject(root, "message",
        "A PhoneBlock device is already set up on this Fritz!Box. Repeat the "
        "request with on_conflict=replace:<username> to take over its entry, "
        "or on_conflict=add to add this dongle as a further device.");
    send_json(req, root);
}

// POST /api/fritzbox-setup
// Body (URL-encoded): fritz_host=…&fritz_user=…&fritz_pass=…&phone_name=…
//                     [&on_conflict=add|replace:<username>]
// Runs tr064_provision_sip_client; on success, stores the generated
// SIP credentials (plus the registrar host) via config_update() and
// triggers sip_register_request_reload() so the dongle registers
// with the new identity right away.
static web_http_error_t handle_fritzbox_setup(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    char body[512];
    if (recv_body(req, body, sizeof(body)) < 0) {
        send_fail(req, "Body missing or too large.");
        return WEB_HTTP_OK;
    }

    char fritz_host[64]  = "";
    char fritz_user[32]  = "";
    char fritz_pass[64]  = "";
    char phone_name[48]  = "";
    char on_conflict[48] = "";
    form_get(body, "fritz_host", fritz_host, sizeof(fritz_host));
    form_get(body, "fritz_user", fritz_user, sizeof(fritz_user));
    form_get(body, "fritz_pass", fritz_pass, sizeof(fritz_pass));
    form_get(body, "phone_name", phone_name, sizeof(phone_name));
    form_get(body, "on_conflict", on_conflict, sizeof(on_conflict));

    if (!fritz_host[0]) strncpy(fritz_host, "fritz.box", sizeof(fritz_host) - 1);
    if (!phone_name[0]) strncpy(phone_name, "PhoneBlock", sizeof(phone_name) - 1);

    // Username is optional — mirror the Fritz!Box web UI that only
    // asks for a password and falls back to the default (last-used)
    // account. Probe LANConfigSecurity:X_AVM-DE_GetUserList for the
    // preferred name before running the provisioning flow.
    if (!fritz_user[0] && fritz_pass[0]) {
        int code = 0;
        char detail[128] = "";
        int lerr = tr064_get_default_username(
            fritz_host, 49000, "", fritz_pass,
            fritz_user, sizeof(fritz_user),
            &code, detail, sizeof(detail));
        if (lerr != PB_OK && code == TR064_ERR_APP_ACCESS) {
            send_fail(req, FRITZ_APP_ACCESS_OFF);
            return WEB_HTTP_OK;
        }
        if (lerr != PB_OK || !fritz_user[0]) {
            char msg[240];
            snprintf(msg, sizeof(msg),
                "Could not auto-detect the Fritz!Box username (%s). "
                "Please enter it explicitly.",
                detail[0] ? detail : "no details");
            send_fail(req, msg);
            return WEB_HTTP_OK;
        }
    }
    if (!fritz_user[0]) strncpy(fritz_user, "admin", sizeof(fritz_user) - 1);
    if (!fritz_pass[0]) {
        send_fail(req, "Fritz!Box password missing.");
        return WEB_HTTP_OK;
    }

    tr064_sip_result_t res;
    memset(&res, 0, sizeof(res));
    sip_pick_t *pick = malloc(sizeof(*pick));
    if (!pick) {
        send_fail(req, "Out of memory.");
        return WEB_HTTP_OK;
    }
    int err = tr064_provision_sip_client(
        fritz_host, 49000, fritz_user, fritz_pass, phone_name, on_conflict,
        NULL, &res, pick);
    if (err != PB_OK && res.error_code == TR064_ERR_CONFLICT) {
        // Other dongles' entries on the box — ask before writing anything.
        // Comes before any 2FA: the conflict check only reads.
        send_fritzbox_conflict(req, pick);
        free(pick);
        return WEB_HTTP_OK;
    }
    free(pick);
    if (err != PB_OK && res.error_code == 866) {
        // Fritz!Box requires 2FA — start the handshake, stash the
        // credentials + phone name for the retry, and tell the web UI
        // to show the "press a button" instructions + start polling.
        memset(&s_2fa, 0, sizeof(s_2fa));
        int aerr = tr064_auth_start(fritz_host, 49000,
            fritz_user, fritz_pass,
            s_2fa.token,   sizeof(s_2fa.token),
            s_2fa.state,   sizeof(s_2fa.state),
            s_2fa.methods, sizeof(s_2fa.methods));
        if (aerr != PB_OK || !s_2fa.token[0]) {
            send_fail(req, "2FA start failed (X_AVM-DE_Auth unreachable?)");
            return WEB_HTTP_OK;
        }
        s_2fa.active      = true;
        s_2fa.started_us  = pb_monotonic_us();
        strncpy(s_2fa.fritz_host, fritz_host, sizeof(s_2fa.fritz_host) - 1);
        strncpy(s_2fa.fritz_user, fritz_user, sizeof(s_2fa.fritz_user) - 1);
        strncpy(s_2fa.fritz_pass, fritz_pass, sizeof(s_2fa.fritz_pass) - 1);
        strncpy(s_2fa.phone_name, phone_name, sizeof(s_2fa.phone_name) - 1);
        strncpy(s_2fa.on_conflict, on_conflict, sizeof(s_2fa.on_conflict) - 1);

        cJSON *root = cJSON_CreateObject();
        cJSON_AddBoolToObject  (root, "ok", false);
        cJSON_AddBoolToObject  (root, "two_factor", true);
        cJSON_AddStringToObject(root, "methods", s_2fa.methods);
        cJSON_AddStringToObject(root, "state",   s_2fa.state);
        // `methods` is the machine-readable discriminator; the UI
        // renders the actual localised instructions from that (see
        // render2FAInstructions in index.html). `message` is just an
        // English fallback for direct API consumers.
        cJSON_AddStringToObject(root, "message",
            "Please press any button on the Fritz!Box now. "
            "Alternatively dial the DTMF sequence on a connected phone.");
        send_json(req, root);
        return WEB_HTTP_OK;
    }
    if (err != PB_OK) {
        char msg[320];
        switch (res.error_code) {
            case TR064_ERR_TRANSPORT:
                snprintf(msg, sizeof(msg),
                    "Fritz!Box at '%s:49000' unreachable (%s). "
                    "Check the hostname/IP and that the dongle is on the same LAN.",
                    fritz_host,
                    res.error_message[0] ? res.error_message : "unknown");
                break;
            case TR064_ERR_AUTH:
                snprintf(msg, sizeof(msg),
                    "Fritz!Box rejected the login: wrong username or password. "
                    "Note: this is the box's admin account, not MyFRITZ!.");
                break;
            case TR064_ERR_HTTP:
                snprintf(msg, sizeof(msg),
                    "Unexpected response from the Fritz!Box: %s. "
                    "Is TR-064 enabled on the router (Home Network → Network Settings)?",
                    res.error_message[0] ? res.error_message : "(no details)");
                break;
            case TR064_ERR_PARSE:
                snprintf(msg, sizeof(msg),
                    "Could not parse the Fritz!Box response: %s.",
                    res.error_message);
                break;
            case TR064_ERR_APP_ACCESS:
                snprintf(msg, sizeof(msg), "%s", FRITZ_APP_ACCESS_OFF);
                break;
            case TR064_ERR_REFUSED:
                snprintf(msg, sizeof(msg), "%s", res.error_message);
                break;
            case 820:
            case 402:
                snprintf(msg, sizeof(msg),
                    "Fritz!Box rejected the arguments (code %d, %s).",
                    res.error_code, res.error_message);
                break;
            default:
                snprintf(msg, sizeof(msg),
                    "Fritz!Box error %d: %s",
                    res.error_code,
                    res.error_message[0] ? res.error_message : "(no details)");
                break;
        }
        send_fail(req, msg);
        return WEB_HTTP_OK;
    }

    // Provisioning succeeded — register the app instance, persist the
    // profile, re-register and answer (token=NULL: no 2FA was needed).
    return finish_fritzbox_setup(req, fritz_host, fritz_user, fritz_pass,
                                 NULL, &res);
}

// Percent-encode the unsafe characters in `in` into `out`. RFC 3986
// unreserved set (letters, digits, -_.~) plus a safe colon-safe
// handling for URLs. Good enough for our `callback=` parameter.
static void url_encode(const char *in, char *out, size_t cap)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in;
         *p && o + 4 < cap; p++) {
        unsigned char c = *p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
            || (c >= '0' && c <= '9')
            || c == '-' || c == '_' || c == '.' || c == '~') {
            out[o++] = c;
        } else {
            out[o++] = '%';
            out[o++] = hex[c >> 4];
            out[o++] = hex[c & 0x0f];
        }
    }
    out[o] = '\0';
}

// GET /register-start
// Generate a CSRF nonce, build http(s)://<phoneblock>/pb/dongle-register
// ?callback=<us>&state=<nonce>, redirect the browser there. The server
// handles OAuth, then redirects back to /token-callback with ?token=…
// &state=<nonce>.
static web_http_error_t handle_register_start(web_http_request_t *req)
{
    REQUIRE_AUTH_HTML(req);
    // Random 32-hex-char nonce.
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) {
        s_oauth_nonce[i] = hex[pb_random_u32() & 0x0f];
    }
    s_oauth_nonce[32] = '\0';

    // Callback URL uses whatever Host the browser reached us under
    // (answerbot / fritz.box-local-name / raw IP) so phoneblock.net
    // redirects back to the same origin the user came from.
    char host[64] = "answerbot";
    web_http_get_header(req, "Host", host, sizeof(host));

    char callback_plain[128];
    snprintf(callback_plain, sizeof(callback_plain),
             "http://%s/token-callback", host);

    char callback_enc[256];
    url_encode(callback_plain, callback_enc, sizeof(callback_enc));

    // Reuse the existing mobile-login flow on phoneblock.net via its
    // /mobile/login endpoint. `appId=PhoneBlockDongle` switches the
    // /create-token servlet into the dynamic-callback branch, where it
    // echoes our CSRF state back and redirects to our callback URL.
    char url[512];
    snprintf(url, sizeof(url),
             "%s/mobile/login?appId=PhoneBlockDongle&tokenLabel=%s"
             "&callback=%s&state=%s",
             config_phoneblock_base_url(), PB_TOKEN_LABEL,
             callback_enc, s_oauth_nonce);

    pb_log_info(TAG, "register-start → redirect to %s", url);
    web_http_set_status(req, "302 Found");
    web_http_set_header(req, "Location", url);
    web_http_send(req, NULL, 0);
    return WEB_HTTP_OK;
}

// GET /token-callback?token=…&state=<nonce>
// phoneblock.net redirects the user's browser here after successful
// login. We verify the CSRF nonce, commit the token to NVS, and show
// the user a friendly success page that links back to the main UI.
static web_http_error_t handle_token_callback(web_http_request_t *req)
{
    REQUIRE_AUTH_HTML(req);
    char query[512];
    if (web_http_get_query_string(req, query, sizeof(query)) != WEB_HTTP_OK) {
        web_http_set_type(req, "text/html; charset=utf-8");
        web_http_send(req,
            "<p>Missing query parameters. "
            "<a href=\"/\">Back to configuration</a>.</p>",
            WEB_HTTP_RESP_USE_STRLEN);
        return WEB_HTTP_OK;
    }
    char token_raw[128] = "";
    char token[128]     = "";
    char state_raw[64]  = "";
    char state[64]      = "";
    // Server's /create-token uses `loginToken` as the parameter name;
    // accept `token` too for robustness if we ever change the server.
    if (web_http_query_value(query, "loginToken", token_raw, sizeof(token_raw)) != WEB_HTTP_OK) {
        web_http_query_value(query, "token", token_raw, sizeof(token_raw));
    }
    web_http_query_value(query, "state", state_raw, sizeof(state_raw));
    // web_http_query_value does *not* unescape %XX sequences. A token
    // containing e.g. '+' or '/' arrives here as "%2B"/"%2F" and, if
    // stored raw, the server never recognises it — length mismatch
    // (35 vs 37 chars) was the tell. Decode both values.
    url_decode(token_raw, strlen(token_raw), token, sizeof(token));
    url_decode(state_raw, strlen(state_raw), state, sizeof(state));

    if (!s_oauth_nonce[0] || strcmp(state, s_oauth_nonce) != 0) {
        s_oauth_nonce[0] = '\0';
        pb_log_warn(TAG, "token-callback: bad or missing CSRF state");
        web_http_set_status(req, "400 Bad Request");
        web_http_set_type(req, "text/html; charset=utf-8");
        web_http_send(req,
            "<p>Invalid or expired CSRF state. "
            "<a href=\"/\">Please start over</a>.</p>",
            WEB_HTTP_RESP_USE_STRLEN);
        return WEB_HTTP_OK;
    }
    s_oauth_nonce[0] = '\0';  // single-use

    if (!token[0]) {
        web_http_set_status(req, "400 Bad Request");
        web_http_set_type(req, "text/html; charset=utf-8");
        web_http_send(req,
            "<p>No token in the redirect. "
            "<a href=\"/\">Back</a>.</p>",
            WEB_HTTP_RESP_USE_STRLEN);
        return WEB_HTTP_OK;
    }

    // Store, self-test, seed the country — the same steps as the Linux
    // device-code link (link.c), in one shared function.
    if (!phoneblock_adopt_token(token, "token-callback")) {
        web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "nvs");
        return WEB_HTTP_OK;
    }

    // The web UI opens the sign-in in its own tab and waits on the status
    // page, whose pill flips to green on the next 3 s poll — so this tab
    // closes itself. Browsers allow that only for script-opened tabs; a
    // tab opened any other way (popup blocked, old bookmark) falls back to
    // the status landing. "./" rather than "/" so the fallback stays under
    // a reverse proxy's path prefix.
    static const char close_page[] =
        "<!DOCTYPE html><meta charset=\"utf-8\"><title>PhoneBlock</title>"
        "<script>window.close();"
        "setTimeout(function(){location.replace('./');},500);</script>"
        "<noscript><meta http-equiv=\"refresh\" content=\"0;url=./\"></noscript>";
    web_http_set_type(req, "text/html; charset=utf-8");
    web_http_set_header(req, "Cache-Control", "no-store");
    web_http_send(req, close_page, sizeof(close_page) - 1);
    return WEB_HTTP_OK;
}

#ifndef ESP_PLATFORM
// The device-code link (#621, link.h), offered by the web UI when
// /api/status reports token_link. Linux only: the ESP32 has the redirect
// flow above and carries none of this.

static cJSON *link_status_json(const link_status_t *st)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "state",     link_state_name(st->state));
    cJSON_AddStringToObject(root, "userCode",  st->user_code);
    cJSON_AddStringToObject(root, "verifyUrl", st->verify_url);
    cJSON_AddStringToObject(root, "message",   st->message);
    return root;
}

// POST /api/link/start
// Asks phoneblock.net for a code pair and starts the poll task. Answers
// {userCode, verifyUrl, expiresIn}; on failure 502 with {state:"error",
// message}. Never the device code.
static web_http_error_t handle_link_start(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    link_status_t st;
    if (!link_start(&st)) {
        web_http_set_status(req, "502 Bad Gateway");
        send_json(req, link_status_json(&st));
        return WEB_HTTP_OK;
    }
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "userCode",  st.user_code);
    cJSON_AddStringToObject(root, "verifyUrl", st.verify_url);
    cJSON_AddNumberToObject(root, "expiresIn", st.expires_in_s);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// GET /api/link/status
// {state: idle|pending|approved|denied|expired|error, userCode, verifyUrl,
// message}, polled by the web UI while a link runs.
static web_http_error_t handle_link_status(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    link_status_t st;
    link_get_status(&st);
    send_json(req, link_status_json(&st));
    return WEB_HTTP_OK;
}
#endif

// GET /api/fritzbox-2fa-status
// Polled by the web UI while a 2FA handshake is pending. Reports the
// current X_AVM-DE_Auth state. When the box reports "authenticated",
// retries SetClient4 with the stashed credentials + token, stores the
// resulting SIP credentials in NVS, and returns ok=true with the same
// shape as a direct success. On "stopped"/"blocked" or on a timeout
// (2 minutes) the pending state is wiped and an error returned.
static web_http_error_t handle_fritzbox_2fa_status(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    if (!s_2fa.active) {
        send_fail(req, "No 2FA request in progress.");
        return WEB_HTTP_OK;
    }
    // 2-minute hard cap, mirroring the Fritz!Box's own timeout.
    int64_t age_us = pb_monotonic_us() - s_2fa.started_us;
    if (age_us > 120LL * 1000 * 1000) {
        s_2fa.active = false;
        send_fail(req, "Timed out. Please start over.");
        return WEB_HTTP_OK;
    }

    char state[32] = "";
    int err = tr064_auth_get_state(s_2fa.fritz_host, 49000,
        s_2fa.fritz_user, s_2fa.fritz_pass, s_2fa.token,
        state, sizeof(state));
    if (err != PB_OK) {
        send_fail(req, "GetState failed.");
        return WEB_HTTP_OK;
    }

    if (strcmp(state, "authenticated") != 0) {
        // Still waiting / cancelled / blocked — report state, let UI poll on.
        cJSON *root = cJSON_CreateObject();
        bool terminal = (strcmp(state, "stopped") == 0
                      || strcmp(state, "blocked") == 0
                      || strcmp(state, "failure") == 0);
        cJSON_AddBoolToObject  (root, "ok",         false);
        cJSON_AddBoolToObject  (root, "two_factor", true);
        cJSON_AddBoolToObject  (root, "terminal",   terminal);
        cJSON_AddStringToObject(root, "state",      state);
        cJSON_AddStringToObject(root, "message",
            terminal ? "2FA cancelled or blocked."
                     : "Waiting for confirmation on the router…");
        if (terminal) s_2fa.active = false;
        send_json(req, root);
        return WEB_HTTP_OK;
    }

    // 2FA done → retry SetClient4 with the token. The client list is read
    // again and the stashed decision re-applied to it, so the retry writes
    // the entry the first attempt picked.
    tr064_sip_result_t res;
    memset(&res, 0, sizeof(res));
    sip_pick_t *pick = malloc(sizeof(*pick));
    if (pick) {
        err = tr064_provision_sip_client(s_2fa.fritz_host, 49000,
            s_2fa.fritz_user, s_2fa.fritz_pass, s_2fa.phone_name,
            s_2fa.on_conflict, s_2fa.token, &res, pick);
        free(pick);
    } else {
        err = PB_ERR_NO_MEM;
        snprintf(res.error_message, sizeof(res.error_message), "Out of memory");
    }

    if (err != PB_OK) {
        // Wipe the cached admin password before bailing — the round-trip
        // is over either way.
        memset(s_2fa.fritz_pass, 0, sizeof(s_2fa.fritz_pass));
        s_2fa.active = false;
        char msg[200];
        if (res.error_code == TR064_ERR_CONFLICT) {
            // Another dongle registered on the box while the user was
            // confirming: nothing written, the question has to be asked.
            snprintf(msg, sizeof(msg),
                "Another PhoneBlock device was set up on the Fritz!Box in "
                "the meantime. Nothing was changed; please start the setup again.");
        } else if (res.error_code == TR064_ERR_REFUSED) {
            snprintf(msg, sizeof(msg), "%s", res.error_message);
        } else {
            snprintf(msg, sizeof(msg),
                "Still failing after 2FA — error %d: %s",
                res.error_code,
                res.error_message[0] ? res.error_message : "(no details)");
        }
        send_fail(req, msg);
        return WEB_HTTP_OK;
    }

    // Provisioning succeeded — same tail as the direct path, passing the
    // 2FA token so the app instance registers within the auth session.
    web_http_error_t rc = finish_fritzbox_setup(req, s_2fa.fritz_host,
        s_2fa.fritz_user, s_2fa.fritz_pass, s_2fa.token, &res);
    // The 2FA round-trip is over; wipe the cached admin password.
    memset(s_2fa.fritz_pass, 0, sizeof(s_2fa.fritz_pass));
    s_2fa.active = false;
    return rc;
}

static web_http_error_t handle_errors(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    // Streamed one entry at a time, like /api/calls: neither a copy of the
    // whole ring (7.5 KB) nor its JSON (~9 KB) is ever in one block. The page
    // polls this every 3 s, and on a dongle short of memory such a block was
    // what failed first (#770). One entry lives on the stack.
    stats_error_t e;
    uint32_t mark = stats_errors_mark();
    int64_t now_us = pb_monotonic_us();

    web_http_set_type(req, "application/json; charset=utf-8");
    web_http_set_header(req, "Cache-Control", "no-store");
    bool ok = web_http_send_chunk(req, "{\"errors\":[", 11) == WEB_HTTP_OK;
    for (int i = 0; ok && stats_read_errors(mark, i, &e, 1) == 1; i++) {
        cJSON *o = cJSON_CreateObject();
        if (!o) { ok = false; break; }
        cJSON_AddNumberToObject(o, "age_s",   (double)((now_us - e.at_us) / 1000000));
        cJSON_AddStringToObject(o, "level",
            e.level == STATS_LOG_LEVEL_ERROR ? "E" :
            e.level == STATS_LOG_LEVEL_WARN  ? "W" : "I");
        cJSON_AddStringToObject(o, "tag",     e.tag);
        cJSON_AddStringToObject(o, "message", e.message);
        char *json = cJSON_PrintUnformatted(o);
        cJSON_Delete(o);
        if (!json) { ok = false; break; }
        if (i > 0) ok = web_http_send_chunk(req, ",", 1) == WEB_HTTP_OK;
        if (ok) ok = web_http_send_chunk(req, json, strlen(json)) == WEB_HTTP_OK;
        cJSON_free(json);
    }
    if (ok) ok = web_http_send_chunk(req, "]}", 2) == WEB_HTTP_OK;
    // Terminates the chunked answer; after a failure the client sees it cut.
    web_http_send_chunk(req, NULL, 0);
    return ok ? WEB_HTTP_OK : WEB_HTTP_FAIL;
}

#ifdef ESP_PLATFORM
// GET /api/log/stream — follow the full log live (every line that hits
// the serial console, all levels), one subscriber at a time.
//
// esp_http_server dispatches handlers on its single worker task, so a
// handler that blocked in the stream loop would freeze the whole web UI.
// Instead we detach the request (httpd_req_async_handler_begin) and serve
// it from a dedicated task, leaving the worker free; the worker returns
// immediately. The task sends one chunk per log line — each chunk is its
// own TCP write, so lines reach the client the instant they are logged.

// True while the streaming client's socket is still open. During idle
// gaps we must notice a vanished client *without writing*: a heartbeat
// byte would litter the log with blank lines. A non-blocking MSG_PEEK
// returns 0 on an orderly close (FIN) and a hard error on a reset;
// EWOULDBLOCK means "connected, nothing to read" — the normal case for a
// stream the client only reads from.
static bool log_client_connected(int fd)
{
    if (fd < 0) return false;
    char probe;
    int r = recv(fd, &probe, 1, MSG_DONTWAIT | MSG_PEEK);
    if (r == 0) return false;                                   // client closed
    if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
        return false;                                           // reset / error
    return true;
}

static void log_stream_task(void *arg)
{
    web_http_request_t *req = (web_http_request_t *)arg;
    int fd = web_http_request_to_sockfd(req);
    char *buf = malloc(LOG_STREAM_LINE_MAX);
    if (buf) {
        web_http_set_type(req, "text/plain; charset=utf-8");
        web_http_set_header(req, "Cache-Control", "no-store");
        web_http_set_header(req, "X-Accel-Buffering", "no");  // no proxy buffering
        esp_err_t err = web_http_send_chunk(req, "--- live log ---\n",
                                              WEB_HTTP_RESP_USE_STRLEN);
        while (err == ESP_OK) {
            size_t n = log_stream_read(buf, LOG_STREAM_LINE_MAX, 5000);
            if (n > 0) {
                err = web_http_send_chunk(req, buf, n);  // one chunk per line
            } else if (!log_client_connected(fd)) {
                break;            // idle gap and the peer is gone — free the slot
            }
            // else: idle but still connected — emit nothing (no heartbeat noise)
        }
        free(buf);
    }
    web_http_send_chunk(req, NULL, 0);         // best-effort terminate
    httpd_req_async_handler_complete(req);
    log_stream_close();
    vTaskDelete(NULL);
}

static esp_err_t handle_log_stream(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);

    // Single subscriber: reserve the slot before detaching the request.
    if (!log_stream_open()) {
        web_http_set_status(req, "409 Conflict");
        web_http_set_type(req, "text/plain");
        web_http_send_text(req, "log stream already in use\n");
        return WEB_HTTP_OK;
    }

    web_http_request_t *areq = NULL;
    if (httpd_req_async_handler_begin(req, &areq) != ESP_OK) {
        log_stream_close();
        web_http_set_status(req, "500 Internal Server Error");
        web_http_set_type(req, "text/plain");
        web_http_send_text(req, "cannot start log stream\n");
        return WEB_HTTP_OK;
    }
    // 4 KB stack: the read buffer is on the heap, the send path is plain
    // HTTP (no TLS), so the chunk framing is all this task needs.
    if (xTaskCreate(log_stream_task, "logstream", 4096, areq,
                    tskIDLE_PRIORITY + 5, NULL) != pdPASS) {
        httpd_req_async_handler_complete(areq);  // can no longer respond on req
        log_stream_close();
    }
    return ESP_OK;
}
#endif

// What the announcement handlers below need of a slot (announcement.h).
typedef struct {
    const char *name;        // for the log
    size_t      max_bytes;
    int  (*open)(announcement_src_t *src);
    int  (*write_begin)(size_t total_bytes);
    int  (*write_append)(const uint8_t *buf, size_t len);
    int  (*write_commit)(void);
    void (*write_abort)(void);
    int  (*reset)(void);
    const char *saved_msg;
    const char *reset_msg;
} ann_slot_t;

static const ann_slot_t ANN_SPAM = {
    "spam announcement", ANNOUNCEMENT_MAX_BYTES, announcement_open,
    announcement_write_begin, announcement_write_append,
    announcement_write_commit, announcement_write_abort, announcement_reset,
    "Announcement saved.", "Announcement reset to default.",
};
static const ann_slot_t ANN_ANON = {
    "anonymous announcement", ANNOUNCEMENT_ANON_MAX_BYTES, announcement_anon_open,
    announcement_anon_write_begin, announcement_anon_write_append,
    announcement_anon_write_commit, announcement_anon_write_abort,
    announcement_anon_reset,
    "Anonymous announcement saved.", "Anonymous announcement reset.",
};
#if PB_CALL_RECORDING
static const ann_slot_t ANN_REC = {
    "recording notice", ANNOUNCEMENT_REC_MAX_BYTES, announcement_rec_open,
    announcement_rec_write_begin, announcement_rec_write_append,
    announcement_rec_write_commit, announcement_rec_write_abort,
    announcement_rec_reset,
    "Recording notice saved.", "Recording notice reset.",
};
#endif

// GET /api/announcement — streams the currently active A-law audio.
// Content-Type: audio/basic (the IANA-registered type for G.711
// µ-law, close enough to A-law for a "audio payload" hint; browsers
// don't decode either natively, the UI wraps it in a WAV header).
static web_http_error_t handle_announcement_get_for(web_http_request_t *req,
                                                    const ann_slot_t *slot)
{
    REQUIRE_AUTH_API(req);
    announcement_src_t src;
    slot->open(&src);
    if (src.len == 0) {
        announcement_close(&src);
        web_http_send_error(req, WEB_HTTP_STATUS_NOT_FOUND, "no announcement");
        return WEB_HTTP_OK;
    }
    web_http_set_type(req, "audio/basic");
    web_http_set_header(req, "Cache-Control", "no-store");

    // Stream the announcement in chunks straight from its file so we never hold
    // the whole audio file in a heap buffer.
    uint8_t buf[1024];
    size_t n;
    while ((n = announcement_read(&src, buf, sizeof(buf))) > 0) {
        if (web_http_send_chunk(req, (const char *)buf, n) != WEB_HTTP_OK) {
            announcement_close(&src);
            return WEB_HTTP_FAIL;   // socket gone — abort the response
        }
    }
    announcement_close(&src);
    web_http_send_chunk(req, NULL, 0);   // terminate the chunked response
    return WEB_HTTP_OK;
}

static web_http_error_t handle_announcement_get(web_http_request_t *req)
{
    return handle_announcement_get_for(req, &ANN_SPAM);
}

static web_http_error_t handle_announcement_anon_get(web_http_request_t *req)
{
    return handle_announcement_get_for(req, &ANN_ANON);
}

// The ENGLISH web-UI strings, baked into the image from i18n/l10n/ui/ui_en.arb
// (stripped to JSON at build; see main/CMakeLists.txt) — the universal offline
// fallback, served when no downloaded pack for the active locale is present.
// Gzipped like the SPA, its only reader (45 KB → 14 KB, #890).
#ifdef ESP_PLATFORM
extern const char ui_en_json_gz_start[] asm("_binary_ui_en_json_gz_start");
extern const char ui_en_json_gz_end[]   asm("_binary_ui_en_json_gz_end");
#endif

// GET /api/i18n/ui — serves the UI translation pack for the active ui_lang.
// If i18n_sync has downloaded one to the storage partition, serve that (same-origin, so a
// configured dongle needs no CDN at runtime); otherwise serve the baked-in
// English fallback. Never 404s — the browser always gets a usable dict. No
// login: the page needs this to render, possibly before login.
//
// ?fallback=1 always serves the baked-in English pack: the page keeps it as
// the last fallback for keys a downloaded pack lacks, e.g. the previous
// version's pack served right after an update (#721).
static web_http_error_t handle_i18n_ui(web_http_request_t *req)
{
    REQUIRE_LOCAL_API(req);
    web_http_set_type(req, "application/json");
    web_http_set_header(req, "Cache-Control", "no-store");

    char query[24], value[4];
    bool fallback = web_http_get_query_string(req, query, sizeof(query)) == WEB_HTTP_OK
        && web_http_query_value(query, "fallback", value, sizeof(value)) == WEB_HTTP_OK;

    char path[PB_DATA_PATH_CAP];
    FILE *f = !fallback && i18n_sync_ui_path(path, sizeof(path), config_ui_lang())
        ? fopen(path, "rb") : NULL;
    if (f) {
        char buf[1024];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
            if (web_http_send_chunk(req, buf, n) != WEB_HTTP_OK) {
                fclose(f);
                return WEB_HTTP_FAIL;
            }
        }
        fclose(f);
        web_http_send_chunk(req, NULL, 0);
        return WEB_HTTP_OK;
    }
    // No downloaded pack (a locale still downloading, or offline), or the
    // fallback was asked for → the baked-in English pack.
#ifdef ESP_PLATFORM
    web_http_set_header(req, "Content-Encoding", "gzip");
    web_http_send(req, ui_en_json_gz_start,
                    (size_t)(ui_en_json_gz_end - ui_en_json_gz_start));
    return WEB_HTTP_OK;
#else
    return send_web_asset(req, "ui_en.json", NULL);
#endif
}

// Receive timeouts tolerated per upload before giving up. One timeout
// is the httpd recv_wait_timeout (5 s) without a single byte.
#define UPLOAD_RECV_RETRIES 3

// Next piece of a streamed upload body. A receive timeout is retried a
// few times instead of ending the upload. Every timeout and the final
// failure are logged with the offset and the heap state, because the
// client only gets a generic "Upload interrupted.".
static int upload_recv(web_http_request_t *req, char *buf, int want,
                       const char *what, int got, int total)
{
    for (int timeouts = 0; ; timeouts++) {
        int n = web_http_read_body(req, buf, want);
        if (n > 0) return n;
        bool retry = n == WEB_HTTP_RECV_TIMEOUT && timeouts < UPLOAD_RECV_RETRIES;
#ifdef ESP_PLATFORM
        ESP_LOGW(TAG, "%s upload: recv %d at %d of %d bytes, %s "
                 "(heap free %u, largest %u)",
                 what, n, got, total, retry ? "retrying" : "giving up",
                 (unsigned) esp_get_free_heap_size(),
                 (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#else
        pb_log_warn(TAG, "%s upload: recv %d at %d of %d bytes, %s",
                    what, n, got, total, retry ? "retrying" : "giving up");
#endif
        if (!retry) return n;
        pb_watchdog_reset();
    }
}

// POST /api/announcement — replaces the current announcement with the
// request body. Body is raw A-law bytes (8 kHz mono, no header); the
// UI does the WAV/MP3/OGG → A-law conversion via the browser's Web
// Audio API before uploading. Streamed straight into the storage partition via the
// announcement_write_* API so we don't hold the full upload on heap.
static web_http_error_t handle_announcement_post_for(web_http_request_t *req,
                                                     const ann_slot_t *slot)
{
    REQUIRE_AUTH_API(req);
    if (slot == &ANN_ANON && config_ab_dialog() && storage_anon_dialog_exclusive()) {
        pb_log_warn(TAG, "anonymous announcement upload refused: dialog mode "
                         "is active on this storage size");
        send_fail_code(req, "409 Conflict", "storage_conflict",
                       "A suppressed-number announcement cannot be uploaded "
                       "while dialog mode is active on this device's storage.");
        return WEB_HTTP_OK;
    }

    int total = web_http_body_length(req);
    if (total <= 0 || (size_t)total > slot->max_bytes) {
        char msg[64];
        snprintf(msg, sizeof(msg),
            "Audio missing or over %u bytes cap.",
            (unsigned)slot->max_bytes);
        send_fail(req, msg);
        return WEB_HTTP_OK;
    }

    // Dialog mode (#429) and an own recording do not coexist: the switch to
    // dialog deletes it, and a new one is only taken in announcement mode.
    if (slot == &ANN_SPAM && config_ab_dialog()) {
        pb_log_warn(TAG, "announcement upload refused: dialog mode is on "
                         "(switch back to the announcement first)");
        send_fail(req, "Dialog mode is on: an own announcement can only be "
                       "uploaded in announcement mode.");
        return WEB_HTTP_OK;
    }

    int64_t t0 = pb_monotonic_us();
    int err = slot->write_begin((size_t)total);
    if (err != PB_OK) {
        send_fail(req, "Could not open upload target.");
        return WEB_HTTP_OK;
    }

    // 8 KB chunks on the heap: bigger batches keep the filesystem's write
    // calls coarse and the httpd-worker stack uncluttered.
    const int CHUNK = 8192;
    char *chunk = malloc(CHUNK);
    if (!chunk) {
        slot->write_abort();
        send_fail(req, "Out of memory.");
        return WEB_HTTP_OK;
    }
    int64_t recv_us = 0;
    int64_t write_us = 0;
    int got = 0;
    while (got < total) {
        int want = total - got;
        if (want > CHUNK) want = CHUNK;
        int64_t rs = pb_monotonic_us();
        int n = upload_recv(req, chunk, want, slot->name, got, total);
        recv_us += pb_monotonic_us() - rs;
        if (n <= 0) {
            free(chunk);
            slot->write_abort();
            send_fail(req, "Upload interrupted.");
            return WEB_HTTP_OK;
        }
        int64_t ws = pb_monotonic_us();
        int write_err = slot->write_append((const uint8_t *)chunk, n);
        if (write_err != PB_OK) {
            free(chunk);
            slot->write_abort();
            send_fail(req, "Storage write failed.");
            return WEB_HTTP_OK;
        }
        write_us += pb_monotonic_us() - ws;
        got += n;
        // A maximum-size audio blob; flash write latency plus the
        // browser upload can push this past CONFIG_ESP_TASK_WDT_TIMEOUT_S
        // on a slow link. Same rationale as the firmware upload handler.
        pb_watchdog_reset();
    }
    free(chunk);

    int64_t cs = pb_monotonic_us();
    // Commit measured separately from the per-chunk write time.

    int commit_err = slot->write_commit();
    if (commit_err != PB_OK) {
        send_fail(req, "Commit failed.");
        return WEB_HTTP_OK;
    }
    int64_t commit_us = pb_monotonic_us() - cs;
    int64_t total_us  = pb_monotonic_us() - t0;
    pb_log_info(TAG,
        "%s upload: %d bytes in %lld ms "
        "(recv %lld ms, write %lld ms, commit %lld ms)",
        slot->name, got,
        (long long)(total_us / 1000),
        (long long)(recv_us  / 1000),
        (long long)(write_us / 1000),
        (long long)(commit_us / 1000));

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddNumberToObject(root, "bytes", got);
    cJSON_AddStringToObject(root, "message", slot->saved_msg);
    send_json(req, root);
    return WEB_HTTP_OK;
}

static web_http_error_t handle_announcement_post(web_http_request_t *req)
{
    return handle_announcement_post_for(req, &ANN_SPAM);
}

static web_http_error_t handle_announcement_anon_post(web_http_request_t *req)
{
    return handle_announcement_post_for(req, &ANN_ANON);
}

// POST /api/announcement/reset — drop the custom announcement, falling
// back to the localized download or silence.
static web_http_error_t handle_announcement_reset_for(web_http_request_t *req,
                                                      const ann_slot_t *slot)
{
    REQUIRE_AUTH_API(req);
    int err = slot->reset();
    if (err != PB_OK) {
        send_fail(req, "Could not reset the announcement.");
        return WEB_HTTP_OK;
    }
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "message", slot->reset_msg);
    send_json(req, root);
    return WEB_HTTP_OK;
}

static web_http_error_t handle_announcement_reset(web_http_request_t *req)
{
    return handle_announcement_reset_for(req, &ANN_SPAM);
}

static web_http_error_t handle_announcement_anon_reset(web_http_request_t *req)
{
    return handle_announcement_reset_for(req, &ANN_ANON);
}

#if PB_CALL_RECORDING
// GET / POST /api/recording-notice, POST /api/recording-notice/reset: the
// notice played before a recorded dialog (#961), handled like the
// announcements. It belongs to dialog mode, so an own one is taken there too.
static web_http_error_t handle_recording_notice_get(web_http_request_t *req)
{
    return handle_announcement_get_for(req, &ANN_REC);
}

static web_http_error_t handle_recording_notice_post(web_http_request_t *req)
{
    return handle_announcement_post_for(req, &ANN_REC);
}

static web_http_error_t handle_recording_notice_reset(web_http_request_t *req)
{
    return handle_announcement_reset_for(req, &ANN_REC);
}
#endif

#ifdef ESP_PLATFORM
// POST /api/firmware — upload a new firmware binary. Streams the
// request body into the inactive OTA slot (ota_0/ota_1), verifies
// the image, flips the boot partition, and reboots. The new image
// comes up in "pending verify" state; unless the boot path reaches
// esp_ota_mark_app_valid_cancel_rollback() (in app_main after
// web_start), the bootloader rolls back on the next reset.
static esp_err_t handle_firmware_upload(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    int total = web_http_body_length(req);
    if (total <= 0) {
        send_fail(req, "Upload body missing.");
        return WEB_HTTP_OK;
    }

    const esp_partition_t *target = esp_ota_get_next_update_partition(NULL);
    if (!target) {
        send_fail(req, "No OTA slot configured.");
        return WEB_HTTP_OK;
    }
    if ((size_t)total > target->size) {
        char msg[96];
        snprintf(msg, sizeof(msg),
            "Firmware %d bytes exceeds partition size %u.",
            total, (unsigned)target->size);
        send_fail(req, msg);
        return ESP_OK;
    }

    esp_ota_handle_t ota = 0;
    esp_err_t err = esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &ota);
    if (err != ESP_OK) {
        pb_log_err(TAG, "esp_ota_begin: %s", esp_err_to_name(err));
        send_fail(req, "Could not start OTA write.");
        return ESP_OK;
    }

    const int CHUNK = 4096;
    char *buf = malloc(CHUNK);
    if (!buf) {
        esp_ota_abort(ota);
        send_fail(req, "Out of memory.");
        return ESP_OK;
    }
    int64_t t0 = pb_monotonic_us();
    int got = 0;
    while (got < total) {
        int want = total - got;
        if (want > CHUNK) want = CHUNK;
        int n = upload_recv(req, buf, want, "firmware", got, total);
        if (n <= 0) {
            free(buf);
            esp_ota_abort(ota);
            send_fail(req, "Upload interrupted.");
            return ESP_OK;
        }
        err = esp_ota_write(ota, buf, n);
        if (err != ESP_OK) {
            pb_log_err(TAG, "esp_ota_write: %s", esp_err_to_name(err));
            free(buf);
            esp_ota_abort(ota);
            send_fail(req, "Flash write failed.");
            return ESP_OK;
        }
        got += n;
        // Feed the watchdog ourselves: a ~1.4 MB upload in 4 KB
        // chunks easily takes 10–30 s on the HTTPD task, far past
        // CONFIG_ESP_TASK_WDT_TIMEOUT_S. The periodic feeder posted
        // from web_start() runs as a work item between handler
        // invocations, not while we're still inside one.
        esp_task_wdt_reset();
    }
    free(buf);

    err = esp_ota_end(ota);
    if (err != ESP_OK) {
        pb_log_err(TAG, "esp_ota_end: %s", esp_err_to_name(err));
        send_fail(req, "Image verification failed.");
        return ESP_OK;
    }
    err = esp_ota_set_boot_partition(target);
    if (err != ESP_OK) {
        pb_log_err(TAG, "esp_ota_set_boot_partition: %s", esp_err_to_name(err));
        send_fail(req, "Could not activate new partition.");
        return ESP_OK;
    }

    // Manual upload trumps the auto-update toggle: the user just
    // hand-picked this build, so the daily updater must not silently
    // overwrite it on the next nightly poll. The toggle in the web UI
    // surfaces the new state and lets the user re-enable auto-update
    // when ready to follow the released stream again.
    config_update_t off = { .auto_update = "0" };
    if (config_update(&off) != ESP_OK) {
        pb_log_warn(TAG, "firmware upload: auto-update disable failed (continuing)");
    } else {
        pb_log_info(TAG, "firmware upload: auto-update disabled");
    }

    int64_t total_us = pb_monotonic_us() - t0;
    pb_log_info(TAG, "firmware upload: %d bytes to %s in %lld ms",
             got, target->label, (long long)(total_us / 1000));

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddNumberToObject(root, "bytes", got);
    cJSON_AddStringToObject(root, "partition", target->label);
    cJSON_AddStringToObject(root, "message", "Firmware gespeichert — Neustart folgt.");
    send_json(req, root);

    firmware_schedule_reboot();
    return ESP_OK;
}
#else
static web_http_error_t handle_firmware_upload(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    web_http_send_error(req, WEB_HTTP_STATUS_NOT_IMPLEMENTED,
                        "firmware upload is not available on Linux");
    return WEB_HTTP_OK;
}
#endif

// POST /api/firmware/check — read-only manifest check (no download).
// Returns within ~1-2 s. If a newer version is available, the frontend
// shows the version number to the user before posting to /install, so
// the long "Lade Aktualisierung…" wait is no longer the first feedback
// the user sees after clicking "Auf Aktualisierung prüfen".
//
// FW_UPDATE_RETRY_FAILED so the manual flow ignores the last_failed_ota
// guard the auto-update task uses to break a brick→rollback→retry-same-bits
// loop; the user pressing this button means "yes, try again". The
// matching marker is left in NVS until /install actually overwrites
// it, so a check + cancel never silently forgets the prior failure.
//
// An older version on the channel (stable after running a beta, #707)
// comes back as available=false, downgrade=true: the UI asks before it
// calls /install?downgrade=1.
static web_http_error_t handle_firmware_check(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    fw_update_outcome_t out;
    firmware_check_manifest(FW_UPDATE_RETRY_FAILED, &out);

    switch (out.result) {
        case FW_UPDATE_ERR_NETWORK:
        case FW_UPDATE_ERR_PARSE:
        case FW_UPDATE_ERR_SIGNATURE:
            send_fail(req, out.error);
            return WEB_HTTP_OK;
        // SKIPPED_FAILED is unreachable with RETRY_FAILED, but treat it
        // defensively so a future caller change does not silently
        // misreport "ok".
        case FW_UPDATE_SKIPPED_FAILED:
            send_fail(req, "Update skipped — previously rolled back.");
            return WEB_HTTP_OK;
        default:
            break;
    }

    cJSON *ok = cJSON_CreateObject();
    cJSON_AddBoolToObject  (ok, "ok", true);
    cJSON_AddBoolToObject  (ok, "available", out.result == FW_UPDATE_NEW_AVAILABLE);
    cJSON_AddBoolToObject  (ok, "downgrade", out.result == FW_UPDATE_OLDER_AVAILABLE);
    cJSON_AddStringToObject(ok, "current_version", out.current_version);
    cJSON_AddStringToObject(ok, "new_version",     out.new_version);
    send_json(req, ok);
    return WEB_HTTP_OK;
}

// POST /api/firmware/install — download + flash the version the
// preceding /check call advertised. Held synchronously for the full
// ~30 s download; the frontend shows "Neue Version X wird
// installiert…" while it waits. Re-fetches the manifest internally —
// keeps the protocol stateless and tolerates the rare case where the
// CDN flips between check and install. An older version is installed
// only with ?downgrade=1, i.e. after the user confirmed it (#707).
static web_http_error_t handle_firmware_install(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    unsigned flags = FW_UPDATE_RETRY_FAILED;
    char query[32], value[4];
    if (web_http_get_query_string(req, query, sizeof(query)) == WEB_HTTP_OK
            && web_http_query_value(query, "downgrade", value, sizeof(value)) == WEB_HTTP_OK
            && strcmp(value, "1") == 0) {
        flags |= FW_UPDATE_ALLOW_DOWNGRADE;
    }
    fw_update_outcome_t out;
    firmware_try_update(flags, &out);

    switch (out.result) {
        case FW_UPDATE_ERR_NETWORK:
        case FW_UPDATE_ERR_PARSE:
        case FW_UPDATE_ERR_SIGNATURE:
        case FW_UPDATE_ERR_OTA:
            send_fail(req, out.error);
            return WEB_HTTP_OK;
        case FW_UPDATE_SKIPPED_FAILED:
            send_fail(req, "Update skipped — previously rolled back.");
            return WEB_HTTP_OK;
        case FW_UPDATE_OLDER_AVAILABLE:
            // Only without ?downgrade=1: the channel went back between
            // /check and /install. Say so instead of reporting "nothing".
            send_fail(req, "The channel now has an older version; check again.");
            return WEB_HTTP_OK;
        default:
            break;
    }

    cJSON *ok = cJSON_CreateObject();
    cJSON_AddBoolToObject  (ok, "ok", true);
    cJSON_AddBoolToObject  (ok, "installed", out.result == FW_UPDATE_INSTALLED);
    cJSON_AddStringToObject(ok, "current_version", out.current_version);
    cJSON_AddStringToObject(ok, "new_version",     out.new_version);
    send_json(req, ok);
    return WEB_HTTP_OK;
}

#ifdef ESP_PLATFORM
// POST /api/factory-reset — erases our NVS namespace, the stored
// WiFi credentials and the uploaded announcement, then reboots.
// On the next boot wifi_connect sees an empty nvs.net80211 and
// falls through to WPS-PBC, so the dongle can be re-paired from
// scratch without a re-flash.
//
// The destructive work happens on a background task after a grace
// period so the HTTP response has time to reach the browser before
// esp_wifi_restore() tears down the TCP socket. Previously all of
// config_erase / esp_wifi_restore / announcement_reset ran in the
// URI handler and produced "httpd_sock_err: error in send : 113"
// because WiFi was already down by the time send_json() returned.
static void factory_reset_task(void *arg)
{
    (void)arg;
    // Let the HTTP response drain and the client close its socket.
    vTaskDelay(pdMS_TO_TICKS(1000));

    int err = config_erase();
    if (err != PB_KV_OK) {
        pb_log_err(TAG, "config_erase failed: %s", pb_kv_err_name(err));
    }
    esp_err_t wifi_err = esp_wifi_restore();
    if (wifi_err != ESP_OK) {
        pb_log_warn(TAG, "esp_wifi_restore: %s", esp_err_to_name(wifi_err));
    }
    announcement_reset();
    announcement_anon_reset();
    // The address book's list goes with its settings (#765).
    carddav_sync_clear();
#if PB_CALL_RECORDING
    // The recorded conversations go with the configuration.
    call_rec_delete_all();
    announcement_rec_reset();
#endif

    vTaskDelay(pdMS_TO_TICKS(200));
    pb_log_warn(TAG, "factory-reset: restarting now");
    esp_restart();
}

static esp_err_t handle_factory_reset(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    // Users have reported surprise factory resets without pressing the
    // red button. Log the caller so a recurrence is diagnosable — the
    // UI is behind a confirm() dialog, so any call reaching us is
    // either a deliberate click or an unexpected client (stale tab,
    // extension, scanner, ...).
    char peer_ip[INET6_ADDRSTRLEN] = "?";
    int fd = web_http_request_to_sockfd(req);
    if (fd >= 0) {
        struct sockaddr_in6 sa;
        socklen_t sa_len = sizeof(sa);
        if (getpeername(fd, (struct sockaddr *)&sa, &sa_len) == 0) {
            if (sa.sin6_family == AF_INET6) {
                inet_ntop(AF_INET6, &sa.sin6_addr, peer_ip, sizeof(peer_ip));
            }
        }
    }
    char ua[128] = "";
    if (web_http_get_header(req, "User-Agent", ua, sizeof(ua)) != ESP_OK) {
        ua[0] = '\0';
    }
    pb_log_warn(TAG, "factory-reset request from %s, UA=\"%s\"", peer_ip, ua);

    // Require an explicit confirmation token in the POST body. A naked
    // fetch('/api/factory-reset', {method:'POST'}) — stale tab, browser
    // replay, scanner — will have no body and is rejected. The UI
    // sends the token only after the user confirmed the dialog.
    char body[32] = "";
    int want = web_http_body_length(req);
    if (want > 0 && want < (int)sizeof(body)) {
        int have = 0;
        while (have < want) {
            int r = web_http_read_body(req, body + have, want - have);
            if (r <= 0) break;
            have += r;
        }
        body[have] = '\0';
    }
    char expected[48];
    snprintf(expected, sizeof(expected), "confirm=%s", s_reset_nonce);
    if (s_reset_nonce[0] == '\0' || strcmp(body, expected) != 0) {
        pb_log_warn(TAG, "factory-reset: stale/missing nonce — rejected");
        web_http_set_status(req, "400 Bad Request");
        cJSON *err_root = cJSON_CreateObject();
        cJSON_AddBoolToObject  (err_root, "ok", false);
        cJSON_AddStringToObject(err_root, "message",
            "Stale or missing confirmation nonce.");
        send_json(req, err_root);
        return ESP_OK;
    }

    // Acknowledge first. The actual erase + reboot runs on the
    // background task after a 1 s grace period so the TCP socket
    // can flush cleanly before esp_wifi_restore tears it down.
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "message",
        "Configuration will be erased — rebooting.");
    send_json(req, root);
    // Make sure the next firefox replay after reboot carries a stale
    // nonce: invalidating the server-side value now is belt-and-braces
    // on top of the fresh nonce that will be generated next boot.
    s_reset_nonce[0] = '\0';
    xTaskCreate(factory_reset_task, "factory_reset", 3072, NULL, 5, NULL);
    return ESP_OK;
}
#else
static web_http_error_t handle_factory_reset(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    web_http_send_error(req, WEB_HTTP_STATUS_NOT_IMPLEMENTED,
                        "factory reset is not available on Linux");
    return WEB_HTTP_OK;
}
#endif

#ifdef CONFIG_CRASH_TEST_ENABLE
// Background task: short grace period to flush the HTTP response, then
// abort() — panics through the standard ESP32 path so the panic
// handler writes a core dump to the dedicated partition. On the next
// boot, crashreport.c uploads it. Used to exercise the full pipeline
// end-to-end without waiting for a real bug.
static void crash_test_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_system_abort("crash-test requested via /api/dev/crash");
}

// POST /api/dev/crash — deliberately panic the dongle so the next
// boot ships a real core dump to the backend. Only compiled in when
// CONFIG_CRASH_TEST_ENABLE=y; production firmware has no handler at
// this URI and replies 404. Auth + per-boot nonce are mandatory: a
// stale Firefox replay after the post-panic reboot must not retrigger
// the panic, which would otherwise lock the device into a crash loop.
static esp_err_t handle_crash_test(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);

    char peer_ip[INET6_ADDRSTRLEN] = "?";
    int fd = web_http_request_to_sockfd(req);
    if (fd >= 0) {
        struct sockaddr_in6 sa;
        socklen_t sa_len = sizeof(sa);
        if (getpeername(fd, (struct sockaddr *)&sa, &sa_len) == 0
                && sa.sin6_family == AF_INET6) {
            inet_ntop(AF_INET6, &sa.sin6_addr, peer_ip, sizeof(peer_ip));
        }
    }
    pb_log_warn(TAG, "crash-test request from %s", peer_ip);

    char body[32] = "";
    int want = web_http_body_length(req);
    if (want > 0 && want < (int)sizeof(body)) {
        int have = 0;
        while (have < want) {
            int r = web_http_read_body(req, body + have, want - have);
            if (r <= 0) break;
            have += r;
        }
        body[have] = '\0';
    }
    char expected[48];
    snprintf(expected, sizeof(expected), "confirm=%s", s_reset_nonce);
    if (s_reset_nonce[0] == '\0' || strcmp(body, expected) != 0) {
        pb_log_warn(TAG, "crash-test: stale/missing nonce — rejected");
        web_http_set_status(req, "400 Bad Request");
        cJSON *err_root = cJSON_CreateObject();
        cJSON_AddBoolToObject  (err_root, "ok", false);
        cJSON_AddStringToObject(err_root, "message",
            "Stale or missing confirmation nonce.");
        send_json(req, err_root);
        return ESP_OK;
    }

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "message",
        "Coredump test triggered — the dongle will panic and reboot.");
    send_json(req, root);

    // Same belt-and-braces as factory-reset: invalidate the in-memory
    // nonce now so an in-flight Firefox replay during the half-second
    // grace window before abort() cannot fire a second crash.
    s_reset_nonce[0] = '\0';
    xTaskCreate(crash_test_task, "crash_test", 2048, NULL, 5, NULL);
    return ESP_OK;
}

// POST /api/dev/heap-smash — corrupt the heap for real and let the sentinel take
// it from there: it detects, captures the evidence and panics, and the next boot
// uploads the core dump. Exercises the whole pipeline the way a genuine
// corruption would. Only compiled in when CONFIG_CRASH_TEST_ENABLE=y.
static esp_err_t handle_heap_smash(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);

    char detail[160] = "";
    bool ok = heap_guard_smash(detail, sizeof(detail));

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", ok);
    cJSON_AddStringToObject(root, "message", detail);
    send_json(req, root);
    return ESP_OK;
}
#endif // CONFIG_CRASH_TEST_ENABLE

// POST /api/sync/run — trigger an immediate blocklist sync.
static web_http_error_t handle_sync_run(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    bool triggered = sync_trigger_now();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", triggered);
    cJSON_AddStringToObject(root, "message",
        triggered ? "Sync triggered." : "Sync is already running.");
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/blocklist-sync/run — trigger an immediate download of the
// community + personal binary blocklist files.
// POST /api/carddav/book — url=<one of the address books the discovery
// found> (#765): stored as the one to fetch, which starts right away.
static web_http_error_t handle_carddav_book(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    // Form-encoded, an URL may triple.
    enum { CAP = 3 * CONFIG_CARDDAV_URL_CAP + 8 };
    char *body = malloc(CAP + CONFIG_CARDDAV_URL_CAP + 1);
    if (!body) {
        web_http_send_error(req, WEB_HTTP_STATUS_INTERNAL_SERVER_ERROR, "oom");
        return WEB_HTTP_OK;
    }
    char *url = body + CAP;
    if (recv_body(req, body, CAP) < 0
            || !form_get(body, "url", url, CONFIG_CARDDAV_URL_CAP + 1)
            || !carddav_sync_choose(url)) {
        free(body);
        send_fail(req, "Not one of the address books found.");
        return WEB_HTTP_OK;
    }
    free(body);
    blocklist_sync_trigger_now();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    send_json(req, root);
    return WEB_HTTP_OK;
}

static web_http_error_t handle_blocklist_sync_run(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    bool triggered = blocklist_sync_trigger_now();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", triggered);
    cJSON_AddStringToObject(root, "message",
        triggered ? "Download triggered." : "Download already running.");
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/mail/test — send a test status mail using the saved SMTP
// settings, so the user can verify credentials right after entering them.
// Hands the send to the scheduler task and returns immediately: the
// SMTP/TLS conversation blocks for seconds, and this httpd worker is wired
// into the task watchdog (a wedged handler panics — see the WDT feeder
// below), so it must not run the send here. Fire-and-forget; the outcome
// lands in the log panel. Not destructive, so no replay nonce.
static web_http_error_t handle_mail_test(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
#ifndef ESP_PLATFORM
    web_http_send_error(req, WEB_HTTP_STATUS_NOT_IMPLEMENTED,
                        "mail sending is not available on Linux");
    return WEB_HTTP_OK;
#else
    if (!mail_configured()) {
        send_fail(req, "Bitte zuerst Server, Benutzer, Passwort und "
                       "Empfänger speichern.");
        return WEB_HTTP_OK;
    }
    bool ok = scheduler_request_mail_test();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", ok);
    cJSON_AddStringToObject(root, "message",
        ok ? "Test-E-Mail wird gesendet — das Ergebnis steht im Protokoll."
           : "Versand konnte nicht gestartet werden — bitte Protokoll prüfen.");
    send_json(req, root);
    return WEB_HTTP_OK;
#endif
}

// POST /api/webhook/test, form "index=N" (#843) — sends a test event to the
// saved webhook URL with this 0-based index and answers what the receiver
// made of it: {ok, url, result: "accepted"|"http"|"unreachable"|"not_local",
// status}. Only a saved URL, never one from the request, so the endpoint
// cannot be used to post elsewhere. The web UI calls it once per URL, so a
// request blocks this worker for one receiver's timeout at most.
static web_http_error_t handle_webhook_test(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    char body[32] = "", index_s[8] = "";
    if (recv_body(req, body, sizeof(body)) < 0) body[0] = '\0';
    char url[WEBHOOK_URL_CAP];
    webhook_result_t result;
    int status;
    if (!form_get(body, "index", index_s, sizeof(index_s)) || !index_s[0]
            || !webhook_test(atoi(index_s), url, &result, &status)) {
        send_fail_code(req, "400 Bad Request", "no_url",
                       "No webhook URL saved with this index.");
        return WEB_HTTP_OK;
    }
    static const char *const names[] = {
        [WEBHOOK_ACCEPTED]    = "accepted",
        [WEBHOOK_HTTP_ERROR]  = "http",
        [WEBHOOK_UNREACHABLE] = "unreachable",
        [WEBHOOK_NOT_LOCAL]   = "not_local",
    };
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok",     result == WEBHOOK_ACCEPTED);
    cJSON_AddStringToObject(root, "url",    url);
    cJSON_AddStringToObject(root, "result", names[result]);
    cJSON_AddNumberToObject(root, "status", status);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/errors/clear — drops all buffered error entries.
static web_http_error_t handle_errors_clear(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    stats_clear_errors();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/counters/reset — sets the call counters back to zero (#557).
static web_http_error_t handle_counters_reset(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    stats_reset_counters();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/calls/clear — drops all buffered call entries.
static web_http_error_t handle_calls_clear(web_http_request_t *req)
{
    REQUIRE_START_ACTION(req);
    stats_clear_calls();
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    send_json(req, root);
    return WEB_HTTP_OK;
}

#if DISPLAY_PRESENT
// POST /api/display/wake — the display on for the dim timeout, showing the
// newest call like a button press (#773).
static web_http_error_t handle_display_wake(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    if (!display_wake()) {
        send_fail(req, "Display is not running or could not be drawn.");
        return WEB_HTTP_OK;
    }
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// GET /display.js — the display's part of the web UI (the backlight timeout
// and the wake button, #773). Static like "/", so not behind the login;
// loaded by index.html when /api/status carries "display".
static web_http_error_t handle_display_js(web_http_request_t *req)
{
    REQUIRE_LOCAL_HTML(req);
    web_http_set_type(req, "text/javascript; charset=utf-8");
    // Revalidated, so a firmware update never runs an old copy.
    web_http_set_header(req, "Cache-Control", "no-cache");
    web_http_set_header(req, "Content-Encoding", "gzip");
    return web_http_send(req, display_js_gz_start, display_js_gz_end - display_js_gz_start) == 0
        ? WEB_HTTP_OK : WEB_HTTP_FAIL;
}
#endif

// --- Fritz!Box phonebook (personal allowlist) ----------------------

// Reply {ok:false, code, message}. `code` is a stable discriminator the
// UI localises; `message` carries whatever detail the box gave us and is
// only shown when the code is unknown to the UI.
static void send_fail_code(web_http_request_t *req, const char *status,
                           const char *code, const char *message)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", false);
    cJSON_AddStringToObject(root, "code", code);
    cJSON_AddStringToObject(root, "message", message);
    web_http_set_status(req, status);
    send_json(req, root);
}

#if PB_CALL_RECORDING
// --- Call recordings (#663) ------------------------------------------

// The call's sequence number from ?seq=N; 0 if missing or malformed.
static uint32_t query_seq(web_http_request_t *req)
{
    char query[48], value[16];
    if (web_http_get_query_string(req, query, sizeof(query)) != WEB_HTTP_OK
            || web_http_query_value(query, "seq", value, sizeof(value)) != WEB_HTTP_OK) {
        return 0;
    }
    char *end = NULL;
    unsigned long v = strtoul(value, &end, 10);
    return (end == value || *end || v > UINT32_MAX) ? 0 : (uint32_t)v;
}

// GET /api/recording?seq=N — the recording of call N as stored: raw G.711
// A-law, 8 kHz mono, no header (the web UI decodes it, rec.js). Streamed from
// the file, never held whole. 404 if the call has no recording.
static web_http_error_t handle_recording_get(web_http_request_t *req)
{
    REQUIRE_START_VIEW(req);
    uint32_t seq = query_seq(req);
    size_t size = 0;
    int fd = seq ? call_rec_open(seq, &size) : -1;
    if (fd < 0) {
        web_http_send_error(req, WEB_HTTP_STATUS_NOT_FOUND, "no recording of this call");
        return WEB_HTTP_OK;
    }
    char disposition[48];
    snprintf(disposition, sizeof(disposition), "attachment; filename=\"call-%u.al\"",
             (unsigned)seq);
    web_http_set_type(req, "audio/x-alaw-basic");
    web_http_set_header(req, "Cache-Control", "no-store");
    web_http_set_header(req, "Content-Disposition", disposition);
    return web_http_send_fd(req, fd, size) == 0 ? WEB_HTTP_OK : WEB_HTTP_FAIL;
}

// POST /api/recording/delete?seq=N — deletes the recording of call N (the
// call stays listed). {ok:true}, or 404 {ok:false, code:"not_found"}.
static web_http_error_t handle_recording_delete(web_http_request_t *req)
{
    REQUIRE_START_ACTION(req);
    uint32_t seq = query_seq(req);
    if (!seq || !call_rec_delete(seq)) {
        send_fail_code(req, "404 Not Found", "not_found", "no recording of this call");
        return WEB_HTTP_OK;
    }
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// GET /rec.js — the recordings' part of the web UI (play, download, delete;
// the settings switch). Static like "/", so not behind the login; loaded by
// index.html only when /api/status reports recordings as available.
static web_http_error_t handle_rec_js(web_http_request_t *req)
{
    REQUIRE_LOCAL_HTML(req);
    web_http_set_type(req, "text/javascript; charset=utf-8");
    // Revalidated, so a firmware update never runs an old copy.
    web_http_set_header(req, "Cache-Control", "no-cache");
#ifdef ESP_PLATFORM
    web_http_set_header(req, "Content-Encoding", "gzip");
    return web_http_send(req, rec_js_gz_start, rec_js_gz_end - rec_js_gz_start) == 0
        ? WEB_HTTP_OK : WEB_HTTP_FAIL;
#else
    return send_web_asset(req, "rec.js.gz", "gzip");
#endif
}
#endif  // PB_CALL_RECORDING

// True when the dongle holds Fritz!Box app credentials and knows a host to
// reach the box at — i.e. it was set up by the wizard. Without them no
// TR-064 call can be made at all.
static bool fritzbox_reachable(void)
{
    return config_sip_host()[0] != '\0'
        && config_fritzbox_app_user()[0] != '\0'
        && config_fritzbox_app_pass()[0] != '\0';
}

// Answers a failed TR-064 call with the `code` and `msg` it reported. A box
// that rejects our app login gets a code of its own: it did answer, and only
// running the Fritz!Box setup again helps.
static void send_box_error(web_http_request_t *req, int code, const char *msg)
{
    if (code == TR064_ERR_AUTH) {
        send_fail_code(req, "502 Bad Gateway", "box_login",
                       "The Fritz!Box rejected the dongle's login — run the Fritz!Box setup again.");
    } else {
        send_fail_code(req, "502 Bad Gateway", "tr064",
                       msg[0] ? msg : "Fritz!Box did not answer.");
    }
}

// GET /api/phonebooks
// Enumerates the box's phonebooks so the UI can offer a target for new
// contacts. Costs a handful of SOAP calls, so it is only fetched when the
// user actually opens the picker — never from the status poll.
static web_http_error_t handle_phonebooks(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    if (!fritzbox_reachable()) {
        send_fail_code(req, "409 Conflict", "no_fritzbox",
                       "No Fritz!Box app credentials — run the Fritz!Box setup.");
        return WEB_HTTP_OK;
    }

    tr064_phonebook_t *books =
        malloc(sizeof(tr064_phonebook_t) * TR064_MAX_PHONEBOOKS);
    if (!books) {
        send_fail_code(req, "500 Internal Server Error", "oom", "Out of memory.");
        return WEB_HTTP_OK;
    }

    int  count = 0;
    int  code  = 0;
    char msg[128] = "";
    int err = tr064_phonebook_list(config_sip_host(), 49000,
                                         config_fritzbox_app_user(),
                                         config_fritzbox_app_pass(),
                                         books, TR064_MAX_PHONEBOOKS, &count,
                                         &code, msg, sizeof(msg));
    if (err != PB_OK) {
        free(books);
        send_box_error(req, code, msg);
        return WEB_HTTP_OK;
    }

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "selected", config_fritzbox_phonebook());
    cJSON_AddStringToObject(root, "selected_name",
                            config_fritzbox_phonebook_name());
    cJSON *arr = cJSON_AddArrayToObject(root, "phonebooks");
    for (int i = 0; i < count; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id",       books[i].id);
        cJSON_AddStringToObject(o, "name",     books[i].name);
        cJSON_AddBoolToObject  (o, "writable", books[i].writable);
        cJSON_AddItemToArray(arr, o);
    }
    free(books);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// The phonebook a request is about: the one picked in the dialog (`pick`, ""
// if none; *have_pick tells whether it was usable), else the stored selection.
// Writes its ID to `out`; *moved: the stored book was found under that new
// ID. On false the answer is sent.
static bool phonebook_target(web_http_request_t *req, const char *pick,
                             char *out, size_t cap, bool *have_pick, bool *moved)
{
    *moved = false;
    *have_pick = pick[0] != '\0' && pick[strspn(pick, "0123456789")] == '\0';
    snprintf(out, cap, "%s", *have_pick ? pick : config_fritzbox_phonebook());
    if (!out[0]) {
        // No target yet: the UI reacts to this by fetching /api/phonebooks
        // and asking which phonebook to use.
        send_fail_code(req, "409 Conflict", "no_phonebook",
                       "No phone book selected yet.");
        return false;
    }

    // A stored ID needs re-checking before use: NewPhonebookID is positional,
    // so creating a phonebook shifts every later ID down by one and the
    // stored number can end up denoting a different book than the user chose
    // — including a writable one, where the contact would land silently in
    // the wrong place. The cached name is what makes that detectable.
    // A freshly picked ID comes from a list the user just saw, so it needs
    // no check.
    const char *want = config_fritzbox_phonebook_name();
    if (*have_pick || !want[0]) return true;

    char actual[TR064_PB_NAME_CAP] = "";
    int  code = 0;
    char msg[128] = "";
    int nerr = tr064_phonebook_name(config_sip_host(), 49000,
                                    config_fritzbox_app_user(),
                                    config_fritzbox_app_pass(),
                                    (int)strtol(out, NULL, 10),
                                    actual, sizeof(actual),
                                    &code, msg, sizeof(msg));
    if (nerr != PB_OK) {
        send_box_error(req, code, msg);
        return false;
    }
    if (strcmp(actual, want) == 0) return true;

    // Shifted. Look for the chosen name again and follow it; only when it is
    // gone entirely does the user have to decide anew.
    pb_log_warn(TAG, "phonebook %s is now '%s', not '%s' — re-resolving",
                out, actual, want);
    tr064_phonebook_t *books =
        malloc(sizeof(tr064_phonebook_t) * TR064_MAX_PHONEBOOKS);
    int count = 0;
    if (books && tr064_phonebook_list(config_sip_host(), 49000,
                                      config_fritzbox_app_user(),
                                      config_fritzbox_app_pass(),
                                      books, TR064_MAX_PHONEBOOKS,
                                      &count, NULL, NULL, 0) == PB_OK) {
        for (int i = 0; i < count && !*moved; i++) {
            if (books[i].writable && strcmp(books[i].name, want) == 0) {
                snprintf(out, cap, "%d", books[i].id);
                *moved = true;
            }
        }
    }
    free(books);
    if (!*moved) {
        send_fail_code(req, "409 Conflict", "phonebook_moved",
                       "The selected phone book no longer exists.");
        return false;
    }
    pb_log_info(TAG, "phonebook '%s' moved to ID %s", want, out);
    return true;
}

// fb_contact_match_fn: appends {uid, name} to the cJSON array `ctx`.
static void add_match(const char *uid, const char *name, void *ctx)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "uid", uid);
    cJSON_AddStringToObject(o, "name", name);
    cJSON_AddItemToArray(ctx, o);
}

// GET /api/phonebook/search?q=…[&phonebook_id=0]
// Contacts whose name contains `q`, from the phonebook new contacts go into:
// {ok, contacts: [{uid, name}, …], more}. At most FB_CONTACT_MAX_MATCHES;
// `more` tells that there are others. The first step of adding a number to an
// existing contact, so it is open to the same clients as /api/phonebook/add.
// `phonebook_id` is not stored here, but still a choice that needs the login.
static web_http_error_t handle_phonebook_search(web_http_request_t *req)
{
    REQUIRE_START_ACTION(req);
    // Every byte of the text may arrive as %XX.
    char raw[FB_CONTACT_QUERY_CAP * 3 + 32] = "";
    char query[FB_CONTACT_QUERY_CAP + 1] = "";
    char pb_id_s[8] = "";
    if (web_http_get_query_string(req, raw, sizeof(raw)) == WEB_HTTP_OK) {
        form_get(raw, "q", query, sizeof(query));
        if (form_get(raw, "phonebook_id", pb_id_s, sizeof(pb_id_s))
                && web_auth_is_guest(req)) {
            web_auth_send_login_required(req);
            return WEB_HTTP_OK;
        }
    }
    if (!fritzbox_reachable()) {
        send_fail_code(req, "409 Conflict", "no_fritzbox",
                       "No Fritz!Box app credentials — run the Fritz!Box setup.");
        return WEB_HTTP_OK;
    }
    if (!query[strspn(query, " \t\r\n")] || strlen(query) >= FB_CONTACT_QUERY_CAP) {
        send_fail_code(req, "400 Bad Request", "invalid_query",
                       "Search text missing or too long.");
        return WEB_HTTP_OK;
    }

    char target[8];
    bool have_pick, moved;
    if (!phonebook_target(req, pb_id_s, target, sizeof(target), &have_pick, &moved)) {
        return WEB_HTTP_OK;
    }

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "ok", true);
    cJSON *arr = cJSON_AddArrayToObject(root, "contacts");
    bool more = false;
    int  code = 0;
    char msg[128] = "";
    int err = tr064_phonebook_search(config_sip_host(), 49000,
                                     config_fritzbox_app_user(),
                                     config_fritzbox_app_pass(),
                                     (int)strtol(target, NULL, 10), query,
                                     add_match, arr, &more,
                                     &code, msg, sizeof(msg));
    if (err != PB_OK) {
        cJSON_Delete(root);
        send_box_error(req, code, msg);
        return WEB_HTTP_OK;
    }
    cJSON_AddBoolToObject(root, "more", more);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/phonebook/add
// Body (URL-encoded): number=…&name=…&type=home&vip=0[&phonebook_id=0&phonebook_name=…]
//
// Writes one contact into the box's phonebook. `phonebook_id` is only sent
// when the user picked a target in the dialog; it is then remembered — but
// only after the write succeeded, so a pick that turns out to be
// unwritable is not persisted. Without it the stored selection is used,
// and if there is none the UI is told to ask (code "no_phonebook").
// The pick is a setting: without a login (#890) it is refused.
//
// With `uid` (from /api/phonebook/search) the number is added to that contact
// instead (#918); `name` and `vip` are ignored then, the contact keeps its
// own. Nothing is written if it has the number already ("has_number") or does
// not fit our buffer ("contact_too_large").
static web_http_error_t handle_phonebook_add(web_http_request_t *req)
{
    REQUIRE_START_ACTION(req);
    if (!fritzbox_reachable()) {
        send_fail_code(req, "409 Conflict", "no_fritzbox",
                       "No Fritz!Box app credentials — run the Fritz!Box setup.");
        return WEB_HTTP_OK;
    }

    int total = web_http_body_length(req);
    if (total <= 0 || total > 1024) {
        send_fail_code(req, "400 Bad Request", "invalid",
                       "Body missing or too large.");
        return WEB_HTTP_OK;
    }
    char *body = malloc(total + 1);
    if (!body) {
        send_fail_code(req, "500 Internal Server Error", "oom", "Out of memory.");
        return WEB_HTTP_OK;
    }
    int got = 0;
    while (got < total) {
        int n = web_http_read_body(req, body + got, total - got);
        if (n <= 0) { free(body); return WEB_HTTP_FAIL; }
        got += n;
    }
    body[got] = '\0';

    char number[48] = "";
    char name[TR064_CONTACT_NAME_CAP + 1] = "";
    char type[16]   = "";
    char vip_s[4]   = "";
    char uid[32]    = "";
    char pb_id_s[8] = "";
    char pb_name[TR064_PB_NAME_CAP] = "";
    form_get(body, "number", number, sizeof(number));
    form_get(body, "name",   name,   sizeof(name));
    form_get(body, "type",   type,   sizeof(type));
    form_get(body, "vip",    vip_s,  sizeof(vip_s));
    bool existing = form_get(body, "uid", uid, sizeof(uid));
    bool have_pick = form_get(body, "phonebook_id", pb_id_s, sizeof(pb_id_s));
    form_get(body, "phonebook_name", pb_name, sizeof(pb_name));
    free(body);

    // Before anything is written: an explicit target would be stored as the
    // new selection.
    if (have_pick && web_auth_is_guest(req)) {
        web_auth_send_login_required(req);
        return WEB_HTTP_OK;
    }

    if (!type[0]) {
        strncpy(type, "home", sizeof(type) - 1);
        type[sizeof(type) - 1] = '\0';
    }

    // Validated here as well as in tr064_build_contact_arg so the caller
    // gets a specific reason instead of a generic "invalid argument".
    if (existing) {
        if (!uid[0] || uid[strspn(uid, "0123456789")] || strlen(uid) >= FB_CONTACT_UID_CAP) {
            send_fail_code(req, "400 Bad Request", "invalid_uid", "Not a contact ID.");
            return WEB_HTTP_OK;
        }
    } else if (!name[0] || strlen(name) >= TR064_CONTACT_NAME_CAP) {
        send_fail_code(req, "400 Bad Request", "invalid_name",
                       "Name missing or too long.");
        return WEB_HTTP_OK;
    }
    if (!tr064_number_plausible(number)) {
        send_fail_code(req, "400 Bad Request", "invalid_number",
                       "Not a number that can be stored in a phone book.");
        return WEB_HTTP_OK;
    }
    if (!tr064_number_type_valid(type)) {
        send_fail_code(req, "400 Bad Request", "invalid_type",
                       "Unknown number type.");
        return WEB_HTTP_OK;
    }

    char target[8];
    bool moved = false;
    if (!phonebook_target(req, pb_id_s, target, sizeof(target), &have_pick, &moved)) {
        return WEB_HTTP_OK;
    }

    int  code = 0;
    char msg[128] = "";
    int err;
    if (existing) {
        tr064_contact_result_t result = tr064_phonebook_add_number(
            config_sip_host(), 49000, config_fritzbox_app_user(),
            config_fritzbox_app_pass(), (int)strtol(target, NULL, 10),
            uid, number, type, config_dial_prefix(),
            name, TR064_CONTACT_NAME_CAP, &code, msg, sizeof(msg));
        if (result == TR064_CONTACT_HAS_NUMBER) {
            send_fail_code(req, "409 Conflict", "has_number",
                           "The contact already has this number.");
            return WEB_HTTP_OK;
        }
        if (result == TR064_CONTACT_GONE) {
            send_fail_code(req, "409 Conflict", "no_contact",
                           "The contact no longer exists.");
            return WEB_HTTP_OK;
        }
        if (result == TR064_CONTACT_TOO_LARGE) {
            send_fail_code(req, "409 Conflict", "contact_too_large",
                           "The contact is too large to be changed here.");
            return WEB_HTTP_OK;
        }
        err = result == TR064_CONTACT_OK ? PB_OK : PB_FAIL;
    } else {
        err = tr064_phonebook_add(config_sip_host(), 49000,
                                        config_fritzbox_app_user(),
                                        config_fritzbox_app_pass(),
                                        (int)strtol(target, NULL, 10),
                                        name, number, type,
                                        vip_s[0] == '1',
                                        uid, sizeof(uid),
                                        &code, msg, sizeof(msg));
    }
    if (err != PB_OK) {
        // 713 is the box's answer for a phonebook that mirrors an online
        // address book (CardDAV / Google): those are read-only for
        // TR-064, so tell the user to pick a different one instead of
        // reporting a SOAP failure they can do nothing about.
        if (code == 713) {
            send_fail_code(req, "409 Conflict", "not_writable",
                           "This phone book cannot be written to.");
        } else {
            send_box_error(req, code, msg);
        }
        return WEB_HTTP_OK;
    }

    // Remember the target only now that a write to it has actually worked.
    // Also persists a re-resolved ID, so the shift is corrected once instead
    // of being chased again on every add.
    if (have_pick || moved) {
        config_update_t u = {
            .fritzbox_phonebook      = target,
            .fritzbox_phonebook_name = have_pick ? pb_name : NULL,
        };
        if (config_update(&u) != PB_KV_OK) {
            pb_log_warn(TAG, "contact stored but phonebook selection not saved");
        }
    }

    // A caller listed as SPAM also goes onto the user's PhoneBlock whitelist:
    // the contact only wins on this box, while the whitelist entry also
    // reaches the user's other devices and lifts their own blacklist entry.
    // Best effort — the contact is stored either way, so a failed rating is
    // only reported back, not turned into an error.
    pb_assessment_t before;
    bool whitelisted = false;
    if (stats_assessment_for_number(number, &before) && assessment_is_spam(before)
        && config_phoneblock_token()[0] != '\0') {
        whitelisted = phoneblock_rate(number, "A_LEGITIMATE", "");
        if (whitelisted) {
            blocklist_sync_trigger_now();
        } else {
            pb_log_warn(TAG, "contact %s stored, but whitelisting it failed", number);
        }
    }

    // The Fritz!Box resolves this caller from now on; show the listed calls
    // in that new state: with the name, as legitimate.
    int touched = stats_set_display(number, name);
    stats_set_assessment(number, PB_ASSESS_LEGITIMATE);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "uid", uid);
    cJSON_AddStringToObject(root, "name", name);
    cJSON_AddStringToObject(root, "phonebook_id", target);
    cJSON_AddBoolToObject  (root, "whitelisted", whitelisted);
    cJSON_AddNumberToObject(root, "calls_updated", touched);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/rate
// Body (URL-encoded): number=…&rating=B_MISSED
//
// Submits a spam rating for a number straight from the call list, so a
// caller the community has not flagged yet can be reported without going
// to phoneblock.net. The vote is attributed to the account behind the
// stored API token, exactly like a rating made on the website.
//
// Only the negative ratings are accepted: this backs a "report as spam"
// action, and A_LEGITIMATE from here would be indistinguishable from a
// mis-click on a button labelled "Spam".
static web_http_error_t handle_rate(web_http_request_t *req)
{
    REQUIRE_START_ACTION(req);
    if (strlen(config_phoneblock_token()) == 0) {
        send_fail_code(req, "409 Conflict", "no_token",
                       "No PhoneBlock token — ratings need an account.");
        return WEB_HTTP_OK;
    }

    int total = web_http_body_length(req);
    if (total <= 0 || total > 512) {
        send_fail_code(req, "400 Bad Request", "invalid",
                       "Body missing or too large.");
        return WEB_HTTP_OK;
    }
    char *body = malloc(total + 1);
    if (!body) {
        send_fail_code(req, "500 Internal Server Error", "oom", "Out of memory.");
        return WEB_HTTP_OK;
    }
    int got = 0;
    while (got < total) {
        int n = web_http_read_body(req, body + got, total - got);
        if (n <= 0) { free(body); return WEB_HTTP_FAIL; }
        got += n;
    }
    body[got] = '\0';

    char number[48] = "";
    char rating[16] = "";
    char comment[PB_RATE_COMMENT_CAP + 1] = "";
    form_get(body, "number", number, sizeof(number));
    form_get(body, "rating", rating, sizeof(rating));
    form_get(body, "comment", comment, sizeof(comment));
    free(body);

    // Flatten control characters the textarea may have carried (newlines
    // above all) to spaces: the comment is shown as one line wherever it is
    // read, and this keeps the JSON escaping to the printable cases.
    for (char *p = comment; *p; p++) {
        if ((unsigned char)*p < 0x20) *p = ' ';
    }

    if (!tr064_number_plausible(number)) {
        send_fail_code(req, "400 Bad Request", "invalid_number",
                       "Not a number that can be rated.");
        return WEB_HTTP_OK;
    }
    // Whitelisted rather than forwarded: the server would reject an unknown
    // code anyway, but a typo should fail here with a clear reason instead
    // of costing a TLS round-trip to find out.
    static const char *const RATINGS[] = {
        "B_MISSED", "C_PING", "D_POLL", "E_ADVERTISING", "F_GAMBLE",
        "G_FRAUD", NULL
    };
    bool rating_ok = false;
    for (int i = 0; RATINGS[i] && !rating_ok; i++) {
        rating_ok = strcmp(rating, RATINGS[i]) == 0;
    }
    if (!rating_ok) {
        send_fail_code(req, "400 Bad Request", "invalid_rating",
                       "Unknown rating code.");
        return WEB_HTTP_OK;
    }

    // A caller the box resolves from a phonebook must not be ratable: the
    // phonebook entry already wins over every blocklist and API verdict in
    // check_invite_caller(), so the vote would be one this very device
    // ignores. The reverse direction stays open on purpose — a number rated
    // SPAM may still be turned into a contact, which is how a user rescues
    // a false positive.
    //
    // The recent-calls ring is the evidence, which makes this a backstop for
    // a stale page rather than an authoritative check: the ring is RAM-only,
    // so after a reboot a number that IS a contact is no longer known here
    // and a hand-crafted POST would get through. That is acceptable because
    // the rule's real home is the UI (a row with a name is rendered without
    // the vote button) and there is nothing left to click on for a call the
    // ring has forgotten. Making it authoritative would mean asking the box
    // per rating — OnTel has no by-number phonebook lookup, so it would cost
    // a full phonebook download.
    char known[STATS_DISPLAY_LEN] = "";
    if (stats_display_for_number(number, known, sizeof(known))
        && is_known_contact(known)) {
        send_fail_code(req, "409 Conflict", "is_contact",
                       "This caller is a phone-book contact and cannot be "
                       "rated as spam.");
        return WEB_HTTP_OK;
    }

    if (!phoneblock_rate(number, rating, comment)) {
        send_fail_code(req, "502 Bad Gateway", "rate_failed",
                       "PhoneBlock did not accept the rating.");
        return WEB_HTTP_OK;
    }
    pb_log_info(TAG, "rated %s as %s", number, rating);
    // The server put the number on the user's personal blacklist. Show the
    // listed calls in that state, and pull the list now so the next call from
    // this number is already blocked instead of after the daily sync.
    int touched = stats_set_assessment(number, PB_ASSESS_BLACKLIST);
    blocklist_sync_trigger_now();

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "rating", rating);
    cJSON_AddBoolToObject  (root, "with_comment", comment[0] != '\0');
    cJSON_AddNumberToObject(root, "calls_updated", touched);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/whitelist
// Body (URL-encoded): number=…
//
// Rates a number as legitimate, which puts it on the user's PhoneBlock
// whitelist. Offered on SPAM rows of the call list as the way to rescue a
// false positive when no Fritz!Box contact can be written. Its own route
// rather than a rating code on /api/rate, so a click on "Spam" can never
// turn into a whitelist entry. A personal whitelist entry also overrides
// the user's caller-name patterns (check_invite_caller).
static web_http_error_t handle_whitelist(web_http_request_t *req)
{
    REQUIRE_START_ACTION(req);
    if (strlen(config_phoneblock_token()) == 0) {
        send_fail_code(req, "409 Conflict", "no_token",
                       "No PhoneBlock token — the whitelist needs an account.");
        return WEB_HTTP_OK;
    }
    char body[160];
    if (recv_body(req, body, sizeof(body)) < 0) {
        send_fail_code(req, "400 Bad Request", "invalid",
                       "Body missing or too large.");
        return WEB_HTTP_OK;
    }
    char number[48] = "";
    form_get(body, "number", number, sizeof(number));
    if (!tr064_number_plausible(number)) {
        send_fail_code(req, "400 Bad Request", "invalid_number",
                       "Not a number that can be rated.");
        return WEB_HTTP_OK;
    }
    if (!phoneblock_rate(number, "A_LEGITIMATE", "")) {
        send_fail_code(req, "502 Bad Gateway", "rate_failed",
                       "PhoneBlock did not accept the rating.");
        return WEB_HTTP_OK;
    }
    pb_log_info(TAG, "whitelisted %s", number);
    int touched = stats_set_assessment(number, PB_ASSESS_LEGITIMATE);
    blocklist_sync_trigger_now();

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddNumberToObject(root, "calls_updated", touched);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/device-name  name=<text>
//
// Renames the dongle in the PhoneBlock account, "" = back to the default. The
// answer carries the name as the server stored it.
static web_http_error_t handle_device_name(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    if (strlen(config_phoneblock_token()) == 0) {
        send_fail_code(req, "409 Conflict", "no_token",
                       "No PhoneBlock token — the name is kept in the account.");
        return WEB_HTTP_OK;
    }
    // Every byte of the name percent-encoded. On the heap: the stack also has
    // to carry the TLS handshake below.
    enum { BODY_CAP = 3 * DEVICE_NAME_CAP + 16 };
    char *body = malloc(BODY_CAP);
    char name[DEVICE_NAME_CAP] = "";
    bool given = body && recv_body(req, body, BODY_CAP) >= 0
              && form_get(body, "name", name, sizeof(name));
    free(body);
    if (!given) {
        send_fail_code(req, "400 Bad Request", "invalid",
                       "Body missing or too large, or no name given.");
        return WEB_HTTP_OK;
    }
    if (!phoneblock_set_device_name(name)) {
        send_fail_code(req, "502 Bad Gateway", "failed",
                       "PhoneBlock did not accept the name.");
        return WEB_HTTP_OK;
    }
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "name", config_device_name());
    send_json(req, root);
    return WEB_HTTP_OK;
}

// --- dev resource-bundle upload --------------------------------------

// POST /api/dev/i18n?kind=ui|mail|dialog&lang=<locale>[&speaker=<id>]
//
// Stores a localized resource bundle straight on the device, replacing what
// i18n_sync would otherwise have downloaded. This exists for the firmware
// development loop: a dev build's new UI strings are not in any published
// CDN bundle (i18n_sync keys the bundle path on the *release tag*, so a
// dev build gets the previous release's copy — missing exactly the keys
// under test). Uploading the freshly translated bundle takes the CDN out
// of that loop.
//
// Not user-facing (no UI control), but behind the normal API auth gate. An
// uploaded bundle stays until the next i18n sync — after a reboot, OTA or UI
// language switch — so it survives a test session without any pinning.
//
//   ui, mail      the bundle JSON verbatim — the same stripped shape the CDN
//                 serves (no "@key" description entries). It replaces the
//                 file for the given locale, so it takes effect on the next
//                 page load.
//   dialog        the dialog clip set (#429): one size tier's file exactly as
//                 audio-assets.sh stages it (audio/v<N>/dialog-<lang>-<tier>-
//                 <sha8>.bin), clip table in its header. The index is dropped
//                 first; once the file is in place and its header valid
//                 (dialog_header_parse(), the call path's own check), it is
//                 marked complete — from then on calls get the dialog.
//                 `speaker` (optional) is recorded as whose set it is; any
//                 other set on the device (an own one included) goes.
//
// The dialog kind needs ab_mode=dialog (409 otherwise): a set pushed onto an
// announcement-mode device would only be removed by the next sync.

// --- dialog speakers and the own dialog set (#429) --------------------------

#ifndef CONFIG_PHONEBLOCK_OTA_BASE_URL
#define CONFIG_PHONEBLOCK_OTA_BASE_URL "https://cdn.phoneblock.net/dongle/firmware"
#endif

// Largest dialog set the device takes, own or pushed: its dialog budget
// (the tier this partition downloads; STORAGE_DIALOG_PLAIN_FS_MAX on Linux,
// whose HTTP layer buffers a set whole — the routes taking one name it as
// their max_body, and GET /api/dialog must fit the response buffer).
#ifndef ESP_PLATFORM
_Static_assert(STORAGE_DIALOG_PLAIN_FS_MAX <= WEB_HTTP_MAX_RESPONSE,
               "GET /api/dialog must fit the Linux response buffer");
#endif
static uint64_t dialog_set_cap(void)
{
    return storage_dialog_budget();
}

// GET /api/dialog/speakers — the speakers of the locale's dialog index kept
// on the device (dialog-speakers.json, i18n_sync.c), without a CDN round
// trip:
//   { "selected": "<config dialog_speaker, '' until the first pick>",
//     "max_bytes": <largest set this device takes (own set upload)>,
//     "effective": "<speaker of the CDN set on the device, '' = none / own>",
//     "own": <an own set is on the device>,
//     "speakers": [ { "id", "name", "gender", "preview_url" }, ... ] }
// The first speaker is the locale's default; preview_url is absolute (a
// master on the CDN, played by the browser) or "" when the index has none.
static web_http_error_t handle_dialog_speakers(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "selected", config_dialog_speaker());
    cJSON_AddNumberToObject(root, "max_bytes", (double)dialog_set_cap());
    dialog_set_t *set = malloc(sizeof(*set));
    bool have = set && dialog_store_load(set);
    bool own = have && strcmp(set->lang, DIALOG_OWN_LANG) == 0;
    cJSON_AddStringToObject(root, "effective", have && !own ? set->speaker : "");
    free(set);
    cJSON_AddBoolToObject(root, "own", own || dialog_store_has_own());
    cJSON *list = cJSON_AddArrayToObject(root, "speakers");
    char *text = dialog_store_read_speakers();
    cJSON *index = text ? cJSON_Parse(text) : NULL;
    free(text);
    dialog_speaker_t sp;
    for (int i = 0; dialog_index_speaker(index, i, &sp); i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", sp.id);
        cJSON_AddStringToObject(o, "name", sp.name);
        cJSON_AddStringToObject(o, "gender", sp.gender);
        char url[256] = "";
        if (sp.preview[0]) {
            snprintf(url, sizeof(url), "%s/audio/%s", CONFIG_PHONEBLOCK_OTA_BASE_URL,
                     sp.preview);
        }
        cJSON_AddStringToObject(o, "preview_url", url);
        cJSON_AddItemToArray(list, o);
    }
    cJSON_Delete(index);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// GET /api/dialog — the set on the device (own or downloaded) as one file,
// exactly as stored (PBDS header + clips, dialog.h), for the editor in the
// web UI and for "Download set".
static web_http_error_t handle_dialog_get(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    dialog_set_t *set = malloc(sizeof(*set));
    bool have = set && dialog_store_load(set);
    char path[DIALOG_STORE_PATH_CAP];
    char name[64] = "dialog.bin";
    if (have) {
        dialog_store_file_path(path, sizeof(path), set->lang);
        if (set->speaker[0]) {
            snprintf(name, sizeof(name), "dialog-%s-%s.bin", set->lang, set->speaker);
        } else {
            snprintf(name, sizeof(name), "dialog-%s.bin", set->lang);
        }
    }
    free(set);
    FILE *f = have ? fopen(path, "rb") : NULL;
    if (!f) {
        send_fail_code(req, "404 Not Found", "no_set", "No dialog set on the device.");
        return WEB_HTTP_OK;
    }
    char disp[96];
    snprintf(disp, sizeof(disp), "attachment; filename=\"%s\"", name);
    web_http_set_type(req, "application/octet-stream");
    web_http_set_header(req, "Cache-Control", "no-store");
    web_http_set_header(req, "Content-Disposition", disp);
    char *buf = malloc(2048);
    size_t n;
    bool sent = buf != NULL;
    while (sent && (n = fread(buf, 1, 2048, f)) > 0) {
        if (web_http_send_chunk(req, buf, n) != WEB_HTTP_OK) sent = false;
        pb_watchdog_reset();
    }
    free(buf);
    fclose(f);
    if (!sent) return WEB_HTTP_FAIL;   // socket gone (or no memory): abort
    web_http_send_chunk(req, NULL, 0);
    return WEB_HTTP_OK;
}

// Refusals shared by the own set's POSTs: dialog mode only, and never while
// an i18n pass may be replacing the set. Sets the upload flag first and then
// looks at the sync (which sets its running flag first and then looks at the
// upload flag), so the two never run at once. True: go ahead, the caller
// clears the flag with dialog_store_set_upload_active(false).
static bool own_set_begin(web_http_request_t *req, const char *what)
{
    if (!config_ab_dialog()) {
        pb_log_warn(TAG, "%s refused: ab_mode is not 'dialog'", what);
        send_fail_code(req, "409 Conflict", "wrong_mode",
                       "An own dialog set needs the dialog mode.");
        return false;
    }
    if (dialog_store_upload_active()) {
        send_fail_code(req, "409 Conflict", "busy",
                       "Another dialog set upload is running.");
        return false;
    }
    dialog_store_set_upload_active(true);
    i18n_sync_status_t st;
    i18n_sync_snapshot(&st);
    if (st.running) {
        dialog_store_set_upload_active(false);
        send_fail_code(req, "409 Conflict", "busy",
                       "The device is syncing its language and audio files — "
                       "try again in a minute.");
        return false;
    }
    return true;
}

// POST /api/dialog — body: a complete dialog set file (dialog.h), the
// user's own set (built by the editor in the web UI). Refused, with the
// reason, unless dialog_header_parse() accepts it (every phase 1..
// DIALOG_MAX_CLIPS clips, all within the file) and it fits the device's
// dialog budget. The header is checked before anything on flash changes;
// then the current set goes (one set fits) and the file is streamed in. It
// is stored as the set of DIALOG_OWN_LANG, which the daily sync never
// replaces and a ui_lang change keeps; leaving dialog mode deletes it.
static web_http_error_t handle_dialog_post(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    int total = web_http_body_length(req);
    uint64_t cap = dialog_set_cap();
    if (total <= DIALOG_HEADER_MIN) {
        char msg[96];
        snprintf(msg, sizeof(msg), "Not a dialog set: %d bytes, less than "
                 "a set header.", total < 0 ? 0 : total);
        pb_log_warn(TAG, "own dialog set refused: %s", msg);
        send_fail_code(req, "400 Bad Request", "not_a_set", msg);
        return WEB_HTTP_OK;
    }
    if ((uint64_t)total > cap) {
        char msg[96];
        snprintf(msg, sizeof(msg), "The set has %d bytes; this device takes "
                 "at most %llu.", total, (unsigned long long)cap);
        pb_log_warn(TAG, "own dialog set refused: %s", msg);
        send_fail_code(req, "413 Payload Too Large", "too_large", msg);
        return WEB_HTTP_OK;
    }
    if (!own_set_begin(req, "own dialog set upload")) return WEB_HTTP_OK;

    const char *fail = NULL;   // message on failure
    const char *fail_status = "400 Bad Request";
    const char *fail_code = "failed";
    bool touched = false;      // the previous set is gone
    size_t hn = (size_t)total < DIALOG_HEADER_MAX ? (size_t)total : DIALOG_HEADER_MAX;
    uint8_t *hdr = malloc(hn);
    dialog_set_t *set = malloc(sizeof(*set));
    char *buf = malloc(4096);
    char path[DIALOG_STORE_PATH_CAP], tmp[DIALOG_STORE_PATH_CAP + 8];
    dialog_store_file_path(path, sizeof(path), DIALOG_OWN_LANG);
    snprintf(tmp, sizeof(tmp), "%s.part", path);
    storage_file_t f;
    bool open = false;
    int got = 0;
    if (!hdr || !set || !buf) {
        fail = "Out of memory.";
        fail_status = "500 Internal Server Error";
        goto out;
    }
    while ((size_t)got < hn) {
        int n = upload_recv(req, (char *)hdr + got, (int)hn - got, "dialog set", got, total);
        if (n <= 0) { fail = "Upload interrupted."; goto out; }
        got += n;
    }
    if (dialog_header_parse(hdr, hn, (uint64_t)total, set) != DIALOG_HEADER_OK) {
        fail = "Not a valid dialog set: every phase needs 1 to 32 clips and "
               "the clip table must match the file.";
        fail_code = "not_a_set";
        goto out;
    }

    // One set fits on flash: the current one goes before the new one is
    // written.
    touched = true;
    dialog_store_drop_index();
    dialog_store_remove_others(NULL);
    storage_make_room((size_t)total, path);
    if (!storage_file_open(&f, tmp)) {
        fail = "Could not open the set file for writing.";
        fail_status = "500 Internal Server Error";
        goto out;
    }
    open = true;
    if (!storage_file_write(&f, hdr, hn)) {
        fail = "Storage write failed (full?).";
        fail_status = "500 Internal Server Error";
        goto out;
    }
    while (got < total) {
        int want = total - got;
        if (want > 4096) want = 4096;
        int n = upload_recv(req, buf, want, "dialog set", got, total);
        if (n <= 0) { fail = "Upload interrupted."; goto out; }
        if (!storage_file_write(&f, buf, (size_t)n)) {
            fail = "Storage write failed (full?).";
            fail_status = "500 Internal Server Error";
            goto out;
        }
        got += n;
        pb_watchdog_reset();
    }
    open = false;
    if (!storage_file_close(&f)) {
        fail = "Storage write failed (full?).";
        fail_status = "500 Internal Server Error";
        goto out;
    }
    unlink(path);
    if (rename(tmp, path) != 0) {
        fail = "Could not activate the set.";
        fail_status = "500 Internal Server Error";
        goto out;
    }
    if (!dialog_store_read_file(DIALOG_OWN_LANG, set) ||
        dialog_store_write_index(DIALOG_OWN_LANG, NULL) != PB_OK) {
        unlink(path);
        fail = "The stored set does not read back.";
        fail_status = "500 Internal Server Error";
        goto out;
    }
out:
    if (open) storage_file_close(&f);
    free(hdr);
    free(set);
    free(buf);
    if (fail) unlink(tmp);
    dialog_store_set_upload_active(false);
    if (fail) {
        pb_log_warn(TAG, "own dialog set upload failed after %d of %d bytes: %s",
                    got, total, fail);
        // The previous set is gone: the sync brings the speaker's set back.
        if (touched) i18n_sync_trigger_now();
        send_fail_code(req, fail_status, fail_code, fail);
        return WEB_HTTP_OK;
    }
    pb_log_info(TAG, "own dialog set stored: %d bytes", total);
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddNumberToObject(root, "bytes", total);
    cJSON_AddStringToObject(root, "message", "Own dialog set saved.");
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/dialog/reset — drops the own set; the sync triggered at once
// fetches the chosen speaker's set.
static web_http_error_t handle_dialog_reset(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    if (!dialog_store_has_own()) {
        cJSON *root = cJSON_CreateObject();
        cJSON_AddBoolToObject  (root, "ok", true);
        cJSON_AddStringToObject(root, "message", "No own dialog set on the device.");
        send_json(req, root);
        return WEB_HTTP_OK;
    }
    if (!own_set_begin(req, "own dialog set reset")) return WEB_HTTP_OK;
    dialog_store_drop_index();
    dialog_store_remove_others(NULL);
    dialog_store_set_upload_active(false);
    i18n_sync_trigger_now();
    pb_log_info(TAG, "own dialog set deleted — fetching the speaker's set");
    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "message", "Own dialog set deleted.");
    send_json(req, root);
    return WEB_HTTP_OK;
}

static web_http_error_t handle_dev_i18n_upload(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);

    char query[96] = "";
    char kind[16]  = "";
    char lang[12]  = "";
    char speaker[DIALOG_SPEAKER_CAP + 8] = "";
    if (web_http_get_query_string(req, query, sizeof(query)) == WEB_HTTP_OK) {
        web_http_query_value(query, "kind", kind, sizeof(kind));
        web_http_query_value(query, "lang", lang, sizeof(lang));
        web_http_query_value(query, "speaker", speaker, sizeof(speaker));
    }
    bool is_ui     = strcmp(kind, "ui") == 0;
    bool is_dialog = strcmp(kind, "dialog") == 0;
    if (!is_ui && !is_dialog && strcmp(kind, "mail") != 0) {
        send_fail_code(req, "400 Bad Request", "invalid_kind",
                       "kind must be 'ui', 'mail' or 'dialog'.");
        return WEB_HTTP_OK;
    }
    // The locale becomes part of a file name, so accept only what a locale
    // code may contain — no '.', no '/', nothing that could escape the
    // directory or collide with another asset's name. The dialog kind takes
    // exactly what a stored set's locale may be (dialog_lang_valid()), since
    // the index must name it.
    size_t lang_len = strlen(lang);
    bool lang_ok = lang_len >= 2 && lang_len < sizeof(lang) - 1;
    for (size_t i = 0; lang_ok && i < lang_len; i++) {
        char c = lang[i];
        lang_ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
               || (c >= '0' && c <= '9') || c == '-';
    }
    if (is_dialog && !dialog_lang_valid(lang)) lang_ok = false;
    if (!lang_ok) {
        send_fail_code(req, "400 Bad Request", "invalid_lang",
                       "lang must be a locale code like 'de' or 'zh-Hans' "
                       "(lower case for the dialog kind).");
        return WEB_HTTP_OK;
    }
    if (is_dialog && speaker[0] && !dialog_speaker_valid(speaker)) {
        send_fail_code(req, "400 Bad Request", "invalid_speaker",
                       "speaker must be a speaker id like 'leonie' ([a-z][a-z0-9-]{0,15}).");
        return WEB_HTTP_OK;
    }
    if (is_dialog && !config_ab_dialog()) {
        pb_log_warn(TAG, "dev upload: %s refused — ab_mode is not 'dialog'", kind);
        send_fail_code(req, "409 Conflict", "wrong_mode",
                       "The dialog set can only be pushed in dialog mode "
                       "(ab_mode=dialog); the next sync would remove it otherwise.");
        return WEB_HTTP_OK;
    }

    int total = web_http_body_length(req);

    // Cap well above a real bundle (~30 KB for the UI pack) but far below
    // the shared 640 KB storage of the 4 MB boards, so a runaway upload cannot fill storage
    // that the announcement audio and the blocklist also live in. The
    // dialog set gets the device's dialog budget, as the CDN download it
    // stands in for (dialog_set_cap()).
    const int MAX_BYTES = is_dialog ? (int)dialog_set_cap() : 128 * 1024;
    if (total <= 2 || total > MAX_BYTES) {
        char msg[80];
        snprintf(msg, sizeof(msg), "Bundle missing or over %d bytes.", MAX_BYTES);
        pb_log_warn(TAG, "dev upload: %s refused — %d bytes, at most %d", kind,
                    total, MAX_BYTES);
        if (total > MAX_BYTES) send_fail_code(req, "413 Payload Too Large", "too_large", msg);
        else send_fail_code(req, "400 Bad Request", "invalid", msg);
        return WEB_HTTP_OK;
    }

    char path[DIALOG_STORE_PATH_CAP], tmp[DIALOG_STORE_PATH_CAP + 8];
    if (is_dialog) {
        dialog_store_file_path(path, sizeof(path), lang);
        // Never a half-replaced set that still counts as complete: without
        // the index the call path ignores the file until it is checked below.
        dialog_store_drop_index();
    } else if (!(is_ui ? i18n_sync_ui_path(path, sizeof(path), lang)
                       : i18n_sync_mail_path(path, sizeof(path), lang))) {
        pb_log_warn(TAG, "dev upload: %s refused — data directory path too long", kind);
        send_fail_code(req, "500 Internal Server Error", "path",
                       "The data directory path is too long.");
        return WEB_HTTP_OK;
    }
    snprintf(tmp, sizeof(tmp), "%s.part", path);

    // Streamed through a temp file and renamed, like i18n_sync's own
    // downloads: an interrupted upload then leaves the previous bundle
    // intact instead of a half-written one the parser would choke on. Same
    // write discipline as those downloads, too: precedence over the
    // community cache and the shared write buffer (storage.h).
    storage_make_room((size_t)total, path);
    storage_file_t f;
    if (!storage_file_open(&f, tmp)) {
        send_fail_code(req, "500 Internal Server Error", "storage",
                       "Could not open the bundle file for writing.");
        return WEB_HTTP_OK;
    }
    char *buf = malloc(1024);
    if (!buf) {
        storage_file_close(&f);
        remove(tmp);
        send_fail_code(req, "500 Internal Server Error", "oom", "Out of memory.");
        return WEB_HTTP_OK;
    }
    int  got   = 0;
    bool wrote = true;
    char first = '\0';
    while (got < total && wrote) {
        int want = total - got;
        if (want > 1024) want = 1024;
        int n = upload_recv(req, buf, want, "i18n bundle", got, total);
        if (n <= 0) { wrote = false; break; }
        if (got == 0) first = buf[0];
        if (!storage_file_write(&f, buf, (size_t)n)) wrote = false;
        got += n;
        pb_watchdog_reset();
    }
    free(buf);
    if (!storage_file_close(&f)) wrote = false;

    // Only the cheapest sanity check: a bundle that does not even start as
    // a JSON object is a mistake worth catching here (a wrong file, or an
    // error page), while full validation belongs to the consumer. The
    // dialog set's check is its header, once the file is in place.
    if (wrote && !is_dialog && first != '{') wrote = false;
    if (!wrote) {
        remove(tmp);
        send_fail_code(req, "400 Bad Request", "invalid",
                       is_dialog ? "Upload interrupted."
                                 : "Upload interrupted or not a JSON object.");
        return WEB_HTTP_OK;
    }
    remove(path);
    if (rename(tmp, path) != 0) {
        remove(tmp);
        send_fail_code(req, "500 Internal Server Error", "storage",
                       "Could not activate the uploaded bundle.");
        return WEB_HTTP_OK;
    }
    if (is_dialog) {
        // The call path's own check of the clip table, then the index that
        // makes the set usable. A bad file stays unused (no index); the next
        // sync replaces it.
        dialog_set_t *set = malloc(sizeof(*set));
        bool valid = set && dialog_store_read_file(lang, set);
        free(set);
        if (!valid) {
            send_fail_code(req, "400 Bad Request", "invalid",
                           "Not a dialog clip set: missing or malformed clip "
                           "table header (push a staged dialog-<lang>-<tier>-<sha8>.bin).");
            return WEB_HTTP_OK;
        }
        // One set on the device: an own set or another locale's goes.
        dialog_store_remove_others(lang);
        if (dialog_store_write_index(lang, speaker) != PB_OK) {
            send_fail_code(req, "500 Internal Server Error", "storage",
                           "Could not write the dialog index.");
            return WEB_HTTP_OK;
        }
    }
    pb_log_warn(TAG, "dev upload: %s bundle for '%s' replaced by upload (%d bytes)",
             kind, lang, got);

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject  (root, "ok", true);
    cJSON_AddStringToObject(root, "path", path);
    cJSON_AddNumberToObject(root, "bytes", got);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// POST /api/token-test
// Runs phoneblock_selftest() against GET /test and reports whether the
// currently stored token is still accepted by the server. Always
// returns HTTP 200; `ok` in the JSON body tells the UI the outcome.
static web_http_error_t handle_token_test(web_http_request_t *req)
{
    REQUIRE_AUTH_API(req);
    // Response shape: { ok: bool, code: "ok"|"fail"|"unreachable"|"server"|"none",
    // message: ... } — "fail" means the server rejected the token.
    // `code` is a stable discriminator the UI localises via i18n; the
    // `message` is the English default, only shown if the UI cannot
    // map the code.
    cJSON *root = cJSON_CreateObject();
    if (strlen(config_phoneblock_token()) == 0) {
        cJSON_AddBoolToObject  (root, "ok", false);
        cJSON_AddStringToObject(root, "code", "none");
        cJSON_AddStringToObject(root, "message", "No token configured.");
        send_json(req, root);
        return WEB_HTTP_OK;
    }
    // Only a 401/403 blames the token; a network or server failure must
    // not send the user off to request a new one.
    const char *code, *message;
    switch (phoneblock_selftest(NULL, false)) {
    case PB_SELFTEST_OK:
        code = "ok";
        message = "Token valid — PhoneBlock reachable.";
        break;
    case PB_SELFTEST_REJECTED:
        code = "fail";
        message = "Token was rejected. Please request a new one.";
        break;
    case PB_SELFTEST_SERVER:
        code = "server";
        message = "PhoneBlock reported an error. Please try again later.";
        break;
    case PB_SELFTEST_UNREACHABLE:
    default:
        code = "unreachable";
        message = "PhoneBlock is not reachable. Please check the internet connection.";
        break;
    }
    cJSON_AddBoolToObject  (root, "ok", strcmp(code, "ok") == 0);
    cJSON_AddStringToObject(root, "code", code);
    cJSON_AddStringToObject(root, "message", message);
    send_json(req, root);
    return WEB_HTTP_OK;
}

// --- Server lifecycle -----------------------------------------------

// The Linux HTTP layer refused a request body for its size before reading
// it (web_http.h); the client got a JSON 413, this puts it on the log panel.
static void log_body_refused(const char *uri, unsigned long long length, size_t max)
{
    pb_log_warn(TAG, "%s: request body of %llu bytes refused (at most %zu)",
                uri, length, max);
}

static const web_http_route_t URIS[] = {
    { .uri = "/health",               .method = WEB_HTTP_GET,     .handler = handle_health },
    { .uri = "/",                    .method = WEB_HTTP_GET,     .handler = handle_root },
    { .uri = "/favicon.ico",         .method = WEB_HTTP_GET,     .handler = handle_favicon },
    { .uri = "/ab-logo-bot.svg",     .method = WEB_HTTP_GET,     .handler = handle_favicon },
    { .uri = "/api/status",          .method = WEB_HTTP_GET,     .handler = handle_status },
    { .uri = "/api/calls",           .method = WEB_HTTP_GET,     .handler = handle_calls },
    { .uri = "/api/errors",          .method = WEB_HTTP_GET,     .handler = handle_errors },
#ifdef ESP_PLATFORM
    { .uri = "/api/log/stream",      .method = WEB_HTTP_GET,     .handler = handle_log_stream },
#endif
    { .uri = "/api/errors/clear",    .method = WEB_HTTP_POST,    .handler = handle_errors_clear },
    { .uri = "/api/calls/clear",     .method = WEB_HTTP_POST,    .handler = handle_calls_clear },
    { .uri = "/api/counters/reset",  .method = WEB_HTTP_POST,    .handler = handle_counters_reset },
#if DISPLAY_PRESENT
    { .uri = "/api/display/wake",     .method = WEB_HTTP_POST,    .handler = handle_display_wake },
    { .uri = "/display.js",           .method = WEB_HTTP_GET,     .handler = handle_display_js },
#endif
#if PB_CALL_RECORDING
    { .uri = "/api/recording",        .method = WEB_HTTP_GET,     .handler = handle_recording_get },
    { .uri = "/api/recording/delete", .method = WEB_HTTP_POST,    .handler = handle_recording_delete },
    { .uri = "/api/recording-notice", .method = WEB_HTTP_GET,
      .handler = handle_recording_notice_get },
    { .uri = "/api/recording-notice", .method = WEB_HTTP_POST,
      .handler = handle_recording_notice_post },
    { .uri = "/api/recording-notice/reset", .method = WEB_HTTP_POST,
      .handler = handle_recording_notice_reset },
    { .uri = "/rec.js",               .method = WEB_HTTP_GET,     .handler = handle_rec_js },
#endif
    { .uri = "/api/factory-reset",   .method = WEB_HTTP_POST,    .handler = handle_factory_reset },
#ifdef CONFIG_CRASH_TEST_ENABLE
    { .uri = "/api/dev/crash",       .method = WEB_HTTP_POST,    .handler = handle_crash_test },
    { .uri = "/api/dev/heap-smash",  .method = WEB_HTTP_POST,    .handler = handle_heap_smash },
#endif
    { .uri = "/api/firmware",           .method = WEB_HTTP_POST, .handler = handle_firmware_upload },
    { .uri = "/api/firmware/check",     .method = WEB_HTTP_POST, .handler = handle_firmware_check },
    { .uri = "/api/firmware/install",   .method = WEB_HTTP_POST, .handler = handle_firmware_install },
    { .uri = "/api/i18n/ui",            .method = WEB_HTTP_GET,  .handler = handle_i18n_ui },
    { .uri = "/api/announcement",       .method = WEB_HTTP_GET,  .handler = handle_announcement_get },
    { .uri = "/api/announcement",       .method = WEB_HTTP_POST, .handler = handle_announcement_post },
    { .uri = "/api/announcement/reset", .method = WEB_HTTP_POST, .handler = handle_announcement_reset },
    { .uri = "/api/announcement-anon", .method = WEB_HTTP_GET,
      .handler = handle_announcement_anon_get },
    { .uri = "/api/announcement-anon", .method = WEB_HTTP_POST,
      .handler = handle_announcement_anon_post },
    { .uri = "/api/announcement-anon/reset", .method = WEB_HTTP_POST,
      .handler = handle_announcement_anon_reset },
    { .uri = "/api/dialog",             .method = WEB_HTTP_GET,  .handler = handle_dialog_get },
    // The routes taking a whole dialog set (Linux: buffered up to max_body;
    // the handlers hold it to dialog_set_cap(), the ESP32 streams).
    { .uri = "/api/dialog",             .method = WEB_HTTP_POST, .handler = handle_dialog_post,
      .max_body = STORAGE_DIALOG_PLAIN_FS_MAX },
    { .uri = "/api/dialog/reset",       .method = WEB_HTTP_POST, .handler = handle_dialog_reset },
    { .uri = "/api/dialog/speakers",    .method = WEB_HTTP_GET,  .handler = handle_dialog_speakers },
    { .uri = "/api/sync/run",           .method = WEB_HTTP_POST, .handler = handle_sync_run },
    { .uri = "/api/phonebooks",         .method = WEB_HTTP_GET,  .handler = handle_phonebooks },
    { .uri = "/api/dev/i18n",           .method = WEB_HTTP_POST, .handler = handle_dev_i18n_upload,
      .max_body = STORAGE_DIALOG_PLAIN_FS_MAX },
    { .uri = "/api/phonebook/search",   .method = WEB_HTTP_GET,  .handler = handle_phonebook_search },
    { .uri = "/api/phonebook/add",      .method = WEB_HTTP_POST, .handler = handle_phonebook_add },
    { .uri = "/api/rate",               .method = WEB_HTTP_POST, .handler = handle_rate },
    { .uri = "/api/whitelist",          .method = WEB_HTTP_POST, .handler = handle_whitelist },
    { .uri = "/api/device-name",        .method = WEB_HTTP_POST, .handler = handle_device_name },
    { .uri = "/api/blocklist-sync/run", .method = WEB_HTTP_POST, .handler = handle_blocklist_sync_run },
    { .uri = "/api/carddav/book",       .method = WEB_HTTP_POST, .handler = handle_carddav_book },
    { .uri = "/api/mail/test",          .method = WEB_HTTP_POST, .handler = handle_mail_test },
    { .uri = "/api/webhook/test",       .method = WEB_HTTP_POST, .handler = handle_webhook_test },
    { .uri = "/api/config",             .method = WEB_HTTP_POST, .handler = handle_config_post },
    { .uri = "/api/fritzbox-setup",     .method = WEB_HTTP_POST, .handler = handle_fritzbox_setup },
    { .uri = "/api/fritzbox-2fa-status",.method = WEB_HTTP_GET,  .handler = handle_fritzbox_2fa_status },
    { .uri = "/api/token-test",         .method = WEB_HTTP_POST, .handler = handle_token_test },
    { .uri = "/register-start",         .method = WEB_HTTP_GET,  .handler = handle_register_start },
    { .uri = "/token-callback",         .method = WEB_HTTP_GET,  .handler = handle_token_callback },
#ifndef ESP_PLATFORM
    { .uri = "/api/link/start",         .method = WEB_HTTP_POST, .handler = handle_link_start },
    { .uri = "/api/link/status",        .method = WEB_HTTP_GET,  .handler = handle_link_status },
#endif
    { .uri = "/auth/start",             .method = WEB_HTTP_GET,  .handler = web_auth_handle_start },
    { .uri = "/auth/login-link",        .method = WEB_HTTP_GET,  .handler = web_auth_handle_login_link },
    { .uri = "/auth/callback",          .method = WEB_HTTP_GET,  .handler = web_auth_handle_callback },
    { .uri = "/auth/logout",            .method = WEB_HTTP_POST, .handler = web_auth_handle_logout },
    { .uri = "/auth/disable",           .method = WEB_HTTP_POST, .handler = web_auth_handle_disable },
    // Catch-all OPTIONS handler for the PNA preflight Chrome/Edge sends
    // before navigating from https://phoneblock.net to this dongle's
    // LAN IP. Method-scoped to OPTIONS so it doesn't shadow any of the
    // GET/POST routes above.
    { .uri = "/*",                       .method = WEB_HTTP_OPTIONS, .handler = handle_pna_preflight },
};

#ifdef ESP_PLATFORM
// Task-watchdog feeder for the HTTPD worker. ESP-IDF's esp_http_server
// hides its internal task handle, so we can't call esp_task_wdt_add()
// on it directly from outside. Instead we inject a work item through
// httpd_queue_work() — those callbacks run on the HTTPD task itself,
// which is exactly where we need the subscribe and the periodic reset
// to happen. A handler that wedges (long TR-064 call, blocked TLS
// read, infinite loop) stalls the work queue → reset stops happening
// → CONFIG_ESP_TASK_WDT_TIMEOUT_S elapses → panic + coredump,
// instead of a silently dead web UI.

static esp_timer_handle_t s_httpd_wdt_feeder;

static void httpd_wdt_subscribe_work(void *arg)
{
    (void)arg;
    if (esp_task_wdt_add(NULL) == ESP_OK) {
        pb_log_info(TAG, "HTTPD worker subscribed to task watchdog");
    } else {
        pb_log_warn(TAG, "HTTPD worker task-watchdog subscribe failed");
    }
}

static void httpd_wdt_reset_work(void *arg)
{
    (void)arg;
    esp_task_wdt_reset();
}

static void httpd_wdt_feeder_cb(void *arg)
{
    (void)arg;
    if (s_server) {
        // Best effort. If the queue is full because a handler is
        // already wedged, that's exactly the case where we *want*
        // the watchdog to fire — so a failed enqueue is harmless.
        web_http_server_queue_work(s_server, httpd_wdt_reset_work, NULL);
    }
}
#endif

void web_start(void)
{
    if (s_server) {
        pb_log_warn(TAG, "web_start() called twice — ignoring");
        return;
    }
    generate_reset_nonce();
    web_auth_setup();
#ifndef ESP_PLATFORM
    link_init();
#endif
    web_http_server_config_t cfg = {
        .port = s_web_port,
        .bind_address = s_web_bind_address[0] ? s_web_bind_address : NULL,
        .max_uri_handlers = sizeof(URIS) / sizeof(URIS[0]) + 2,
        // Enables glob matching so the catch-all "/*" OPTIONS preflight
        // entry covers every URI. All other routes use literal paths, so
        // wildcard matching has no effect on them.
        .wildcard_uri_match = true,
        .lru_purge = true,
        .on_body_refused = log_body_refused,
    };
#ifdef ESP_PLATFORM
    // The default 4 KB is too tight once /api/fritzbox-setup → tr064_*
    // nests through call_action → post_soap → esp_http_client. 8 KB
    // gives us headroom for the deep call chain without overflows.
    // ESP32-S3: after the SIP setup through TR-064 only 488 B were left
    // (ESP32-C3: 948 B), the Xtensa register windows make the same calls
    // deeper. The S3 has the heap to spare (~150 KB free), so +2 KB there.
#if CONFIG_IDF_TARGET_ESP32S3
    cfg.worker_stack_size = 10240;
#else
    cfg.worker_stack_size = 8192;
#endif
    // Reclaim the least-recently-used connection when every socket slot
    // is taken, instead of refusing the new one. Browsers keep HTTP/1.1
    // keep-alive sockets open, and a device that simply went away (laptop
    // lid closed, phone left the WLAN) never sends a FIN — its socket
    // lingers. Once max_open_sockets (7) is exhausted by such stale
    // connections the server stops accepting new ones: the UI becomes
    // unreachable from fresh devices while a device that already holds a
    // keep-alive socket keeps polling fine. With LRU purge the oldest
    // idle socket is closed to admit each new client, so the UI stays
    // reachable; an evicted browser transparently reconnects on its next
    // 3 s poll. See issue #328.
    if (web_http_server_start(&s_server, &cfg, URIS,
                              sizeof(URIS) / sizeof(URIS[0])) != WEB_HTTP_OK) {
        pb_log_err(TAG, "httpd_start failed");
        return;
    }
    pb_log_info(TAG, "HTTP server listening on :80");

    // Subscribe the HTTPD worker to the watchdog (runs on its task)
    // and start the periodic reset feeder. Period = TIMEOUT/4 so a
    // single missed feed still leaves three quarters of the budget
    // before the panic fires.
    web_http_server_queue_work(s_server, httpd_wdt_subscribe_work, NULL);
    const esp_timer_create_args_t timer_args = {
        .callback = httpd_wdt_feeder_cb,
        .name     = "httpd_wdt",
    };
    if (esp_timer_create(&timer_args, &s_httpd_wdt_feeder) == ESP_OK) {
        uint64_t period_us =
            (uint64_t)CONFIG_ESP_TASK_WDT_TIMEOUT_S * 1000000ULL / 4ULL;
        esp_timer_start_periodic(s_httpd_wdt_feeder, period_us);
    } else {
        pb_log_warn(TAG, "HTTPD WDT feeder timer create failed");
    }
#else
    if (web_http_server_start(&s_server, &cfg, URIS,
                              sizeof(URIS) / sizeof(URIS[0])) != WEB_HTTP_OK) {
        pb_log_err(TAG, "HTTP server start failed");
        return;
    }
    pb_log_info(TAG, "HTTP server listening on :%u", cfg.port);
#endif
}

void web_configure_listener(uint16_t port, const char *bind_address)
{
    if (s_server) return;
    s_web_port = port;
    if (!bind_address) {
        s_web_bind_address[0] = '\0';
        return;
    }
    snprintf(s_web_bind_address, sizeof(s_web_bind_address), "%s", bind_address);
}

uint16_t web_listening_port(void)
{
    return web_http_server_port(s_server);
}

void web_stop(void)
{
    if (!s_server) return;
    web_http_server_stop(s_server);
    s_server = NULL;
}
