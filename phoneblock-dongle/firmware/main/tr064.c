#include "tr064.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "fb_contact.h"
#include "http_util.h"
#include "platform.h"
#include "sip_client_pick.h"
#include "strbuf.h"
#include "tr064_parse.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

// Short aliases for the parser helpers — keeps call sites compact.
#define xml_find_text(...)       tr064_xml_find_text(__VA_ARGS__)
#define xml_unescape_inplace(...) tr064_xml_unescape_inplace(__VA_ARGS__)
#define xml_escape(...)          tr064_xml_escape(__VA_ARGS__)
#define pick_default_user(...)   tr064_pick_default_user(__VA_ARGS__)

static const char *TAG = "tr064";

#define X_VOIP_SERVICE   "urn:dslforum-org:service:X_VoIP:1"
#define X_VOIP_CONTROL   "/upnp/control/x_voip"
#define X_AUTH_SERVICE   "urn:dslforum-org:service:X_AVM-DE_Auth:1"
#define X_AUTH_CONTROL   "/upnp/control/x_auth"
#define LANSEC_SERVICE   "urn:dslforum-org:service:LANConfigSecurity:1"
#define LANSEC_CONTROL   "/upnp/control/lanconfigsecurity"
#define APPSETUP_SERVICE "urn:dslforum-org:service:X_AVM-DE_AppSetup:1"
#define APPSETUP_CONTROL "/upnp/control/x_appsetup"
#define ONTEL_SERVICE    "urn:dslforum-org:service:X_AVM-DE_OnTel:1"
#define ONTEL_CONTROL    "/upnp/control/x_contact"

#define SOAP_ENVELOPE_CAP 2048
#define SOAP_RESPONSE_CAP 4096
// What an envelope holds besides the arguments: ~550 bytes of XML, the user
// name, the challenge and a 2FA token.
#define SOAP_ENVELOPE_ROOM 1024
// Answer buffer for one phone book entry. Entries with a handful of numbers
// are about 1 KB in their escaped form; one that does not fit is refused.
#define PB_ENTRY_RESPONSE_CAP 6144

// ---------------------------------------------------------------------------
// MD5 → lowercase hex (mbedtls wrapper)
// ---------------------------------------------------------------------------

static void md5_hex(const char *input, char out_hex[33])
{
    unsigned char digest[16];
    pb_md5(input, strlen(input), digest);
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        out_hex[i * 2]     = hex[digest[i] >> 4];
        out_hex[i * 2 + 1] = hex[digest[i] & 0x0f];
    }
    out_hex[32] = '\0';
}

// response = MD5( MD5(user:realm:pass) : nonce ) — per AVM's
// soap-authentication.org/digest/2001/10 scheme. MD5, not SHA.
static void compute_auth_response(const char *user, const char *realm,
                                  const char *pass, const char *nonce,
                                  char out_hex[33])
{
    char secret_input[256];
    char secret_hex[33];
    snprintf(secret_input, sizeof(secret_input), "%s:%s:%s", user, realm, pass);
    md5_hex(secret_input, secret_hex);

    char final_input[128];
    snprintf(final_input, sizeof(final_input), "%s:%s", secret_hex, nonce);
    md5_hex(final_input, out_hex);
}

// Parser helpers (tr064_xml_find_text, tr064_xml_unescape_inplace,
// tr064_xml_escape, tr064_pick_default_user) live in tr064_parse.c so
// the host test harness can exercise them — see tr064_parse.h for the
// interface and the macro aliases at the top of this file.

// ---------------------------------------------------------------------------
// HTTP POST of a SOAP envelope; accumulates response body in a heap buffer.
// ---------------------------------------------------------------------------

// Returns PB_HTTP_OK or the pb_http_request() transport error; callers
// name it with pb_http_err_name().
static int post_soap(const char *url, const char *soap_action,
                     const char *body, char *resp, int resp_cap,
                     int *out_status)
{
    const pb_http_header_t headers[] = {
        { "User-Agent", http_util_user_agent() },
        { "Content-Type", "text/xml; charset=\"utf-8\"" },
        { "SoapAction", soap_action },
    };
    size_t response_len = 0;
    int status = 0;

    // Provisioning issues one SOAP call per existing telephony client
    // (scan_clients loops X_AVM-DE_GetClient3), all synchronously on
    // the httpd worker. A slow Fritz!Box can stretch that chain past the
    // task-watchdog window, and the httpd WDT feeder (web.c) can't run
    // while the worker is busy here — so the worker would trip the
    // watchdog. Feed it once per SOAP call: each post_soap is bounded by
    // the 5 s HTTP timeout, so a genuinely wedged single call is still
    // caught, while a legitimately long multi-call sequence completes.
    // No-op (guarded) on tasks that aren't watchdog-subscribed.
    if (pb_watchdog_is_subscribed()) pb_watchdog_reset();

    // A connect error (ESP_ERR_HTTP_CONNECT) here often means lwip's
    // socket pool is momentarily exhausted (browser polling /api/status in
    // parallel hogs several slots). Give it up to three attempts with a
    // short back-off; a real network failure still surfaces after that.
    int result = PB_HTTP_ERROR;
    for (int attempt = 0; attempt < 3; attempt++) {
        result = pb_http_request("POST", url, headers,
                                 sizeof(headers) / sizeof(headers[0]),
                                 body, strlen(body), 5000,
                                 resp, (size_t)resp_cap, &response_len, &status,
                                 NULL, NULL, NULL);
        if (result == PB_HTTP_OK) break;
        if (!pb_http_is_connect_error(result) || attempt == 2) {
            pb_log_err(TAG, "POST %s: %s", url, pb_http_err_name(result));
            break;
        }
        pb_log_warn(TAG, "POST %s: %s, retry %d/2", url,
                    pb_http_err_name(result), attempt + 1);
        pb_task_sleep_ms(250);
    }

    if (out_status) *out_status = status;
    return result;
}

// ---------------------------------------------------------------------------
// SOAP envelope builders
// ---------------------------------------------------------------------------

// Optional <avm:token> SOAP header, needed for 2FA-protected calls
// after the user completed the second factor.
static int append_token_header(char *buf, size_t cap, const char *token)
{
    if (!token || !*token) return 0;
    return snprintf(buf, cap,
        "<avm:token xmlns:avm=\"avm.de\" s:mustUnderstand=\"1\">%s</avm:token>",
        token);
}

static void build_init_challenge(char *out, size_t cap,
                                 const char *service,
                                 const char *action,
                                 const char *user,
                                 const char *args_xml,
                                 const char *token_2fa)
{
    char token_hdr[160] = "";
    append_token_header(token_hdr, sizeof(token_hdr), token_2fa);
    snprintf(out, cap,
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\""
        " s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Header>"
        "<h:InitChallenge xmlns:h=\"http://soap-authentication.org/digest/2001/10/\""
        " s:mustUnderstand=\"1\"><UserID>%s</UserID></h:InitChallenge>"
        "%s"
        "</s:Header>"
        "<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body>"
        "</s:Envelope>",
        user, token_hdr, action, service, args_xml ? args_xml : "", action);
}

static void build_client_auth(char *out, size_t cap,
                              const char *service,
                              const char *action,
                              const char *user, const char *realm,
                              const char *nonce, const char *auth_hex,
                              const char *args_xml,
                              const char *token_2fa)
{
    char token_hdr[160] = "";
    append_token_header(token_hdr, sizeof(token_hdr), token_2fa);
    snprintf(out, cap,
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\""
        " s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Header>"
        "<h:ClientAuth xmlns:h=\"http://soap-authentication.org/digest/2001/10/\""
        " s:mustUnderstand=\"1\">"
        "<Nonce>%s</Nonce><Auth>%s</Auth><UserID>%s</UserID><Realm>%s</Realm>"
        "</h:ClientAuth>"
        "%s"
        "</s:Header>"
        "<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body>"
        "</s:Envelope>",
        nonce, auth_hex, user, realm, token_hdr,
        action, service, args_xml ? args_xml : "", action);
}

// ---------------------------------------------------------------------------
// Two-step authenticated call:
//   1) POST InitChallenge → expect 503 + nonce + realm in header.
//   2) Compute response, POST ClientAuth → expect 200 + action result.
// ---------------------------------------------------------------------------

static int call_action(const char *url,
                             const char *service,
                             const char *admin_user, const char *admin_pass,
                             const char *action, const char *args_xml,
                             const char *token_2fa,
                             char *resp, int resp_cap,
                             int *out_err_code,
                             char *out_err_msg, size_t err_msg_cap)
{
    // A whole phone book entry as the argument is longer than any other.
    size_t env_cap = (args_xml ? strlen(args_xml) : 0) + SOAP_ENVELOPE_ROOM;
    if (env_cap < SOAP_ENVELOPE_CAP) env_cap = SOAP_ENVELOPE_CAP;
    char *env = malloc(env_cap);
    if (!env) return PB_ERR_NO_MEM;

    char soap_action[160];
    snprintf(soap_action, sizeof(soap_action), "%s#%s", service, action);

    // Sentinel setter for the non-UPnPError failure paths, so the web
    // layer can show a specific hint instead of a generic "check
    // address, user, password" catch-all.
    #define SET_SENTINEL(code, msg) do {                                   \
        if (out_err_code) *out_err_code = (code);                          \
        if (out_err_msg && err_msg_cap) {                                  \
            strncpy(out_err_msg, (msg), err_msg_cap - 1);                  \
            out_err_msg[err_msg_cap - 1] = '\0';                           \
        }                                                                  \
    } while (0)

    // --- Step 1: InitChallenge ---
    build_init_challenge(env, env_cap, service, action,
                         admin_user, args_xml, token_2fa);
    int status = 0;
    int err = post_soap(url, soap_action, env, resp, resp_cap, &status);
    if (err != PB_HTTP_OK) {
        SET_SENTINEL(TR064_ERR_TRANSPORT, pb_http_err_name(err));
        free(env);
        return err;
    }
    pb_log_info(TAG, "InitChallenge %s → HTTP %d, %d bytes", action, status, (int)strlen(resp));

    char nonce[64] = "";
    char realm[64] = "";
    if (xml_find_text(resp, "Nonce", nonce, sizeof(nonce)) < 0
        || xml_find_text(resp, "Realm", realm, sizeof(realm)) < 0) {
        // Some Fritz!Box services (observed on LANConfigSecurity's
        // X_AVM-DE_GetUserList) answer the InitChallenge directly with
        // the action result — no challenge at all. Treat that as
        // success when the expected <actionResponse> body is present.
        char resp_tag[64];
        snprintf(resp_tag, sizeof(resp_tag), "%sResponse", action);
        if (status == 200 && strstr(resp, resp_tag)) {
            pb_log_info(TAG, "%s: answered without challenge", action);
            free(env);
            return PB_OK;
        }
        pb_log_err(TAG, "%s: no Nonce/Realm in InitChallenge response (HTTP %d):\n%s",
                 action, status, resp);
        if (tr064_is_app_access_disabled(status, resp)) {
            // The box refuses TR-064 for apps altogether (#651).
            SET_SENTINEL(TR064_ERR_APP_ACCESS,
                         "InitChallenge refused: UPnPError 401 Invalid Action");
        } else {
            SET_SENTINEL(TR064_ERR_PARSE,
                         "InitChallenge response without Nonce/Realm");
        }
        free(env);
        return PB_FAIL;
    }
    pb_log_info(TAG, "%s challenge: realm=\"%s\" nonce=\"%s\"", action, realm, nonce);

    // --- Step 2: ClientAuth with computed response ---
    char auth_hex[33];
    compute_auth_response(admin_user, realm, admin_pass, nonce, auth_hex);

    build_client_auth(env, env_cap, service, action,
                      admin_user, realm, nonce, auth_hex, args_xml, token_2fa);
    resp[0] = '\0';
    err = post_soap(url, soap_action, env, resp, resp_cap, &status);
    free(env);
    if (err != PB_HTTP_OK) {
        SET_SENTINEL(TR064_ERR_TRANSPORT, pb_http_err_name(err));
        return err;
    }
    pb_log_info(TAG, "ClientAuth %s → HTTP %d, %d bytes", action, status, (int)strlen(resp));

    // AVM's digest scheme returns HTTP 200 *even on auth failure* — it
    // embeds <Status>Unauthenticated</Status> plus a <s:Fault> with
    // errorCode 503 "Auth. failed" in the body and a fresh Nonce for
    // the next attempt. So we have to inspect the body regardless of
    // the HTTP status to tell success from failure.
    char fault[128]     = "";
    char err_code_s[16] = "";
    char err_desc[128]  = "";
    xml_find_text(resp, "faultstring",       fault,      sizeof(fault));
    xml_find_text(resp, "errorCode",         err_code_s, sizeof(err_code_s));
    xml_find_text(resp, "errorDescription",  err_desc,   sizeof(err_desc));
    bool has_fault = fault[0] || err_code_s[0];
    // Match only inside the h:Challenge header to avoid false positives
    // on any <Status> element a future SOAP action body might contain.
    bool auth_rejected = strstr(resp, "<Status>Unauthenticated</Status>") != NULL;

    if (status == 200 && !has_fault && !auth_rejected) {
        return PB_OK;
    }

    int code = atoi(err_code_s);
    pb_log_err(TAG, "%s rejected: HTTP %d, auth=%s fault='%s' code=%d desc='%s'\n%s",
             action, status, auth_rejected ? "Unauthenticated" : "(ok)",
             fault, code, err_desc, resp);

    // AVM signals a bad admin password two ways:
    //   - HTTP 503 + faultstring "Unauthenticated"         (old behaviour)
    //   - HTTP 200 + <Status>Unauthenticated</Status>
    //     + UPnPError code 503 "Auth. failed"              (seen in the wild)
    // Both map to the same user-facing hint.
    bool auth_failure =
        auth_rejected
        || (status == 503 && strstr(fault, "nauthenticated"))
        || (code == 503 && strstr(err_desc, "Auth"));
    if (auth_failure) {
        SET_SENTINEL(TR064_ERR_AUTH,
                     err_desc[0] ? err_desc :
                     fault[0]    ? fault    : "Unauthenticated");
    } else if (code > 0) {
        if (out_err_code) *out_err_code = code;
        if (out_err_msg && err_msg_cap) {
            strncpy(out_err_msg, err_desc[0] ? err_desc : fault, err_msg_cap - 1);
            out_err_msg[err_msg_cap - 1] = '\0';
        }
    } else {
        char detail[160];
        snprintf(detail, sizeof(detail), "HTTP %d%s%s", status,
                 fault[0] ? " " : "", fault);
        SET_SENTINEL(TR064_ERR_HTTP, detail);
    }
    return PB_FAIL;

    #undef SET_SENTINEL
}

// ---------------------------------------------------------------------------
// Higher-level helpers
// ---------------------------------------------------------------------------

static int get_num_clients(const char *url,
                                 const char *admin_user, const char *admin_pass,
                                 int *out_count,
                                 int *out_err_code,
                                 char *out_err_msg, size_t err_msg_cap)
{
    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, X_VOIP_SERVICE,
                                admin_user, admin_pass,
                                "X_AVM-DE_GetNumberOfClients", NULL,
                                NULL,
                                resp, SOAP_RESPONSE_CAP,
                                out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) { free(resp); return err; }

    char count_str[16] = "";
    if (xml_find_text(resp, "NewX_AVM-DE_NumberOfClients",
                      count_str, sizeof(count_str)) < 0) {
        pb_log_err(TAG, "GetNumberOfClients: no count in response:\n%s", resp);
        free(resp);
        return PB_FAIL;
    }
    *out_count = atoi(count_str);
    free(resp);
    return PB_OK;
}

// Read every SIP client of the box (X_AVM-DE_GetNumberOfClients, then
// X_AVM-DE_GetClient3 per index) into `clients`, for sip_pick_decide().
// GetClient3 answers with the client's username, its display name
// (NewX_AVM-DE_PhoneName) and its internal number
// (NewX_AVM-DE_InternalNumber, "620".."629"); see AVM's TR-064 X_VoIP
// spec, action X_AVM-DE_GetClient3. Read-only: needs no 2FA, so a
// conflict is found before SetClient4 can demand the second factor.
static int scan_clients(const char *url,
                        const char *admin_user, const char *admin_pass,
                        sip_client_t *clients, int *out_count,
                        int *out_err_code,
                        char *out_err_msg, size_t err_msg_cap)
{
    int num = 0;
    int err = get_num_clients(url, admin_user, admin_pass, &num,
                              out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) return err;
    if (num < 0 || num > SIP_PICK_MAX_CLIENTS) {
        // Deciding on a truncated list could overwrite or duplicate an
        // entry we never saw, so refuse instead.
        pb_log_err(TAG, "GetNumberOfClients: %d clients, more than %d",
                   num, SIP_PICK_MAX_CLIENTS);
        if (out_err_code) *out_err_code = TR064_ERR_REFUSED;
        if (out_err_msg && err_msg_cap) {
            snprintf(out_err_msg, err_msg_cap,
                     "The Fritz!Box reports %d IP phones, more than the "
                     "dongle can check (%d).", num, SIP_PICK_MAX_CLIENTS);
        }
        return PB_FAIL;
    }

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    for (int i = 0; i < num; i++) {
        char args[64];
        snprintf(args, sizeof(args),
                 "<NewX_AVM-DE_ClientIndex>%d</NewX_AVM-DE_ClientIndex>", i);
        err = call_action(url, X_VOIP_SERVICE,
                          admin_user, admin_pass,
                          "X_AVM-DE_GetClient3", args, NULL,
                          resp, SOAP_RESPONSE_CAP,
                          out_err_code, out_err_msg, err_msg_cap);
        if (err != PB_OK) { free(resp); return err; }

        sip_client_t *c = &clients[i];
        memset(c, 0, sizeof(*c));
        // Read the username wider than it is kept: one that does not fit
        // SIP_PICK_USER_CAP is not one of ours and must not be truncated
        // into something that matches.
        char user[64] = "";
        xml_find_text(resp, "NewX_AVM-DE_ClientUsername", user, sizeof(user));
        xml_unescape_inplace(user);
        if (strlen(user) < sizeof(c->username)) {
            memcpy(c->username, user, strlen(user) + 1);
        }
        xml_find_text(resp, "NewX_AVM-DE_PhoneName", c->name, sizeof(c->name));
        xml_unescape_inplace(c->name);
        xml_find_text(resp, "NewX_AVM-DE_InternalNumber",
                      c->number, sizeof(c->number));
        xml_unescape_inplace(c->number);
        pb_log_info(TAG, "SIP client %d: user='%s' number='%s'",
                    i, c->username, c->number);
    }
    free(resp);
    *out_count = num;
    return PB_OK;
}

static void gen_random_password(char *out, size_t len)
{
    // Alphanumeric only — Fritz!Box's SIP-client password validator
    // rejects punctuation (errorCode 803 "Argument contains invalid
    // characters"). Matches the Dart reference library's _generatePassword.
    static const char alpha[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    size_t n = strlen(alpha);
    for (size_t i = 0; i < len - 1; i++) {
        out[i] = alpha[pb_random_u32() % n];
    }
    out[len - 1] = '\0';
}

// ---------------------------------------------------------------------------
// Public entry point
// ---------------------------------------------------------------------------

int tr064_get_default_username(const char *host, int port,
                                     const char *admin_user, const char *admin_pass,
                                     char *out, size_t cap,
                                     int *out_err_code,
                                     char *out_err_msg, size_t err_msg_cap)
{
    if (out && cap) out[0] = '\0';
    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" LANSEC_CONTROL, host, port);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, LANSEC_SERVICE,
                                admin_user, admin_pass,
                                "X_AVM-DE_GetUserList", NULL, NULL,
                                resp, SOAP_RESPONSE_CAP,
                                out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) { free(resp); return err; }

    // The <NewX_AVM-DE_UserList> value is a serialised <List>…</List>
    // XML payload with its angle brackets entity-escaped.
    char *list = malloc(SOAP_RESPONSE_CAP);
    if (!list) { free(resp); return PB_ERR_NO_MEM; }
    list[0] = '\0';
    xml_find_text(resp, "NewX_AVM-DE_UserList", list, SOAP_RESPONSE_CAP);
    free(resp);

    xml_unescape_inplace(list);
    bool ok = pick_default_user(list, out, cap);
    free(list);
    if (!ok) {
        pb_log_err(TAG, "GetUserList: no Username found");
        return PB_FAIL;
    }
    pb_log_info(TAG, "Fritz!Box default user: %s", out);
    return PB_OK;
}

// Generate an app password that satisfies AVM's RegisterApp strength
// rules: ≥8 ASCII-printable chars with at least one digit, one upper,
// one lower, one special. We go 20 chars long for comfort. Special
// is fixed to '!' to avoid XML-escape surprises in the SOAP body.
static void gen_app_password(char *out, size_t cap)
{
    static const char alnum[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const size_t alnum_n = sizeof(alnum) - 1;
    size_t want = 20;
    if (want + 1 > cap) want = cap - 1;
    if (want < 8) want = 8;

    // Seed the four mandatory classes.
    out[0] = '0' + (pb_random_u32() % 10);
    out[1] = 'A' + (pb_random_u32() % 26);
    out[2] = 'a' + (pb_random_u32() % 26);
    out[3] = '!';
    for (size_t i = 4; i < want; i++) out[i] = alnum[pb_random_u32() % alnum_n];

    // Fisher-Yates shuffle so the required chars aren't predictable.
    for (size_t i = want - 1; i > 0; i--) {
        size_t j = pb_random_u32() % (i + 1);
        char tmp = out[i]; out[i] = out[j]; out[j] = tmp;
    }
    out[want] = '\0';
}

int tr064_register_dongle_app(const char *host, int port,
                                    const char *admin_user, const char *admin_pass,
                                    const char *token_2fa,
                                    char *out_user, size_t user_cap,
                                    char *out_pass, size_t pass_cap,
                                    int  *out_err_code,
                                    char *out_err_msg, size_t err_msg_cap)
{
    if (!out_user || user_cap < 20 || !out_pass || pass_cap < 16) {
        return PB_ERR_INVALID_ARG;
    }

    // Fixed username — AppId is unique-per-box and re-registering
    // overwrites the previous entry. "phoneblockdongle" is 16 chars,
    // starts with a letter (required), only [a-z].
    strncpy(out_user, "phoneblockdongle", user_cap - 1);
    out_user[user_cap - 1] = '\0';
    gen_app_password(out_pass, pass_cap);

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" APPSETUP_CONTROL, host, port);

    // Read-write Phone rights, everything else NO, no internet access.
    // PhoneBlock sync only needs OnTel's CallBarring API, which lives
    // under the Phone right.
    char *args = malloc(512);
    if (!args) return PB_ERR_NO_MEM;
    snprintf(args, 512,
        // No dashes: the Fritz!Box rejects "phoneblock-dongle" with
        // errorCode 823 "AppID contains invalid characters". AppID
        // allowed charset is the alphanumeric subset, same as the
        // username. Display name keeps the dash/space for the admin
        // UI.
        "<NewAppId>phoneblockdongle</NewAppId>"
        "<NewAppDisplayName>PhoneBlock Dongle</NewAppDisplayName>"
        "<NewAppDeviceMAC></NewAppDeviceMAC>"
        "<NewAppUsername>%s</NewAppUsername>"
        "<NewAppPassword>%s</NewAppPassword>"
        "<NewAppRight>NO</NewAppRight>"
        "<NewNasRight>NO</NewNasRight>"
        "<NewPhoneRight>RW</NewPhoneRight>"
        "<NewHomeautoRight>NO</NewHomeautoRight>"
        "<NewAppInternetRights>0</NewAppInternetRights>",
        out_user, out_pass);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) { free(args); return PB_ERR_NO_MEM; }
    int err = call_action(url, APPSETUP_SERVICE,
                                admin_user, admin_pass,
                                "RegisterApp", args, token_2fa,
                                resp, SOAP_RESPONSE_CAP,
                                out_err_code, out_err_msg, err_msg_cap);
    free(args);
    free(resp);
    if (err != PB_OK) {
        pb_log_err(TAG, "RegisterApp failed");
        return err;
    }
    pb_log_info(TAG, "dongle app registered (user='%s', %zu-char password)",
             out_user, strlen(out_pass));
    return PB_OK;
}

// --- Call-barring (X_AVM-DE_OnTel) ---------------------------------

int tr064_call_barring_list_url(const char *host, int port,
                                      const char *user, const char *pass,
                                      char *out_url, size_t url_cap,
                                      int *out_err_code,
                                      char *out_err_msg, size_t err_msg_cap)
{
    if (!out_url || url_cap == 0) return PB_ERR_INVALID_ARG;
    out_url[0] = '\0';

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, ONTEL_SERVICE,
                                user, pass,
                                "GetCallBarringList", NULL, NULL,
                                resp, SOAP_RESPONSE_CAP,
                                out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) { free(resp); return err; }

    xml_find_text(resp, "NewPhonebookURL", out_url, url_cap);
    free(resp);
    if (!out_url[0]) {
        pb_log_err(TAG, "GetCallBarringList: no PhonebookURL in response");
        return PB_FAIL;
    }
    return PB_OK;
}

int tr064_call_barring_delete(const char *host, int port,
                                    const char *user, const char *pass,
                                    const char *uid,
                                    int *out_err_code,
                                    char *out_err_msg, size_t err_msg_cap)
{
    if (!uid || !*uid) return PB_ERR_INVALID_ARG;

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);

    char args[128];
    char uid_esc[32];
    xml_escape(uid, uid_esc, sizeof(uid_esc));
    snprintf(args, sizeof(args),
        "<NewPhonebookEntryUniqueID>%s</NewPhonebookEntryUniqueID>", uid_esc);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, ONTEL_SERVICE,
                                user, pass,
                                "DeleteCallBarringEntryUID", args, NULL,
                                resp, SOAP_RESPONSE_CAP,
                                out_err_code, out_err_msg, err_msg_cap);
    free(resp);
    return err;
}

// --- Phonebooks ("Telefonbuch") ------------------------------------

int tr064_phonebook_list(const char *host, int port,
                               const char *user, const char *pass,
                               tr064_phonebook_t *out, int max,
                               int *out_count,
                               int *out_err_code,
                               char *out_err_msg, size_t err_msg_cap)
{
    if (!out || max <= 0) return PB_ERR_INVALID_ARG;
    if (out_count) *out_count = 0;

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;

    // 1. Which phonebooks exist? A comma-separated list of IDs ("0,1,2").
    int err = call_action(url, ONTEL_SERVICE, user, pass,
                               "GetPhonebookList", NULL, NULL,
                               resp, SOAP_RESPONSE_CAP,
                               out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) { free(resp); return err; }

    char ids[64] = "";
    xml_find_text(resp, "NewPhonebookList", ids, sizeof(ids));

    int count = 0;
    for (const char *p = ids; *p && count < max; ) {
        while (*p == ',' || *p == ' ') p++;
        if (*p < '0' || *p > '9') break;
        out[count].id       = (int)strtol(p, NULL, 10);
        out[count].name[0]  = '\0';
        out[count].writable = false;   // until the name comparison says so
        count++;
        while (*p && *p != ',') p++;
    }
    if (count == 0) {
        pb_log_warn(TAG, "GetPhonebookList returned no usable IDs: '%s'", ids);
        free(resp);
        return PB_FAIL;
    }

    // 2. Their names — the only handle we have for the online-address-book
    //    comparison in step 4.
    for (int i = 0; i < count; i++) {
        char args[48];
        snprintf(args, sizeof(args),
                 "<NewPhonebookID>%d</NewPhonebookID>", out[i].id);
        if (call_action(url, ONTEL_SERVICE, user, pass,
                        "GetPhonebook", args, NULL,
                        resp, SOAP_RESPONSE_CAP, NULL, NULL, 0) != PB_OK) {
            // Leave name empty / writable false: reported to the caller as
            // "exists but do not write here".
            pb_log_warn(TAG, "GetPhonebook(%d) failed", out[i].id);
            continue;
        }
        xml_find_text(resp, "NewPhonebookName", out[i].name,
                      sizeof(out[i].name));
        xml_unescape_inplace(out[i].name);
        out[i].writable = out[i].name[0] != '\0';
    }

    // 3. How many online address books are configured? These are indexed
    //    separately from phonebook IDs, 1-based.
    err = call_action(url, ONTEL_SERVICE, user, pass,
                     "GetNumberOfEntries", NULL, NULL,
                     resp, SOAP_RESPONSE_CAP,
                     out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) {
        // Deliberately fatal: without this list every phonebook would look
        // writable, including the CardDAV blocklist. Better no picker than
        // a picker that offers the wrong book.
        pb_log_err(TAG, "GetNumberOfEntries failed — cannot tell synced "
                      "phonebooks apart");
        free(resp);
        return err;
    }
    char n_online_s[16] = "";
    xml_find_text(resp, "NewOnTelNumberOfEntries", n_online_s,
                  sizeof(n_online_s));
    int n_online = (int)strtol(n_online_s, NULL, 10);
    if (n_online > 16) n_online = 16;    // sanity bound on the loop

    // 4. Mark every phonebook that mirrors one of them as not writable.
    for (int idx = 1; idx <= n_online; idx++) {
        char args[32];
        snprintf(args, sizeof(args), "<NewIndex>%d</NewIndex>", idx);
        if (call_action(url, ONTEL_SERVICE, user, pass,
                        "GetInfoByIndex", args, NULL,
                        resp, SOAP_RESPONSE_CAP, NULL, NULL, 0) != PB_OK) {
            // An online book we cannot read might be any of the phonebooks
            // — fail rather than guess, same reasoning as step 3.
            pb_log_err(TAG, "GetInfoByIndex(%d) failed", idx);
            free(resp);
            return PB_FAIL;
        }
        char name[TR064_PB_NAME_CAP] = "";
        xml_find_text(resp, "NewName", name, sizeof(name));
        xml_unescape_inplace(name);
        if (!name[0]) continue;
        for (int i = 0; i < count; i++) {
            if (strcmp(out[i].name, name) == 0) {
                pb_log_info(TAG, "phonebook %d ('%s') is synced → read-only",
                         out[i].id, out[i].name);
                out[i].writable = false;
            }
        }
    }

    free(resp);
    if (out_count) *out_count = count;
    return PB_OK;
}

int tr064_phonebook_name(const char *host, int port,
                               const char *user, const char *pass,
                               int phonebook_id, char *out, size_t cap,
                               int *out_err_code,
                               char *out_err_msg, size_t err_msg_cap)
{
    if (!out || cap == 0) return PB_ERR_INVALID_ARG;
    out[0] = '\0';

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);

    char args[48];
    snprintf(args, sizeof(args),
             "<NewPhonebookID>%d</NewPhonebookID>", phonebook_id);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, ONTEL_SERVICE, user, pass,
                               "GetPhonebook", args, NULL,
                               resp, SOAP_RESPONSE_CAP,
                               out_err_code, out_err_msg, err_msg_cap);
    if (err == PB_OK) {
        xml_find_text(resp, "NewPhonebookName", out, cap);
        xml_unescape_inplace(out);
    }
    free(resp);
    return err;
}

int tr064_phonebook_add(const char *host, int port,
                              const char *user, const char *pass,
                              int phonebook_id,
                              const char *name, const char *number,
                              const char *type, bool vip,
                              char *out_uid, size_t uid_cap,
                              int *out_err_code,
                              char *out_err_msg, size_t err_msg_cap)
{
    if (out_uid && uid_cap) out_uid[0] = '\0';

    char *contact = malloc(TR064_CONTACT_ARG_CAP);
    if (!contact) return PB_ERR_NO_MEM;
    if (!tr064_build_contact_arg(contact, TR064_CONTACT_ARG_CAP,
                                 name, number, type, vip)) {
        pb_log_err(TAG, "refusing to write contact: invalid name/number/type");
        free(contact);
        return PB_ERR_INVALID_ARG;
    }

    // One bounded builder for the whole argument list — a clipped
    // <NewPhonebookEntryData> would be malformed XML, so it is
    // all-or-nothing (see strbuf.h).
    const int args_cap = TR064_CONTACT_ARG_CAP + 128;
    char *args = malloc(args_cap);
    if (!args) { free(contact); return PB_ERR_NO_MEM; }
    strbuf_t sb = sb_init(args, args_cap);
    sb_appendf(&sb, "<NewPhonebookID>%d</NewPhonebookID>", phonebook_id);
    sb_appendf(&sb, "<NewPhonebookEntryData>%s</NewPhonebookEntryData>",
               contact);
    free(contact);
    if (sb.truncated) {
        pb_log_err(TAG, "SetPhonebookEntryUID args truncated");
        free(args);
        return PB_ERR_INVALID_SIZE;
    }

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) { free(args); return PB_ERR_NO_MEM; }
    int err = call_action(url, ONTEL_SERVICE, user, pass,
                               "SetPhonebookEntryUID", args, NULL,
                               resp, SOAP_RESPONSE_CAP,
                               out_err_code, out_err_msg, err_msg_cap);
    free(args);
    if (err != PB_OK) {
        // 713 means "that phonebook mirrors an online address book" — a
        // choice the user can correct in the dialog, not a fault. Keep it
        // out of the log panel's WARN/ERROR ring (see firmware CLAUDE.md);
        // anything else is a real failure worth surfacing there.
        if (out_err_code && *out_err_code == 713) {
            pb_log_info(TAG, "phonebook %d is read-only (synced) — not written",
                     phonebook_id);
        } else {
            pb_log_err(TAG, "SetPhonebookEntryUID(%d) failed", phonebook_id);
        }
        free(resp);
        return err;
    }
    if (out_uid && uid_cap) {
        xml_find_text(resp, "NewPhonebookEntryUniqueID", out_uid, uid_cap);
    }
    pb_log_info(TAG, "contact added to phonebook %d (uid '%s')",
             phonebook_id, out_uid ? out_uid : "?");
    free(resp);
    return PB_OK;
}

// The download address of a phone book (GetPhonebook).
static int phonebook_url(const char *host, int port,
                         const char *user, const char *pass,
                         int phonebook_id, char *out, size_t cap,
                         int *out_err_code, char *out_err_msg, size_t err_msg_cap)
{
    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);
    char args[48];
    snprintf(args, sizeof(args),
             "<NewPhonebookID>%d</NewPhonebookID>", phonebook_id);

    out[0] = '\0';
    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, ONTEL_SERVICE, user, pass,
                          "GetPhonebook", args, NULL, resp, SOAP_RESPONSE_CAP,
                          out_err_code, out_err_msg, err_msg_cap);
    if (err == PB_OK) {
        xml_find_text(resp, "NewPhonebookURL", out, cap);
        xml_unescape_inplace(out);
        if (!out[0]) {
            pb_log_err(TAG, "GetPhonebook(%d): no phone book URL", phonebook_id);
            err = PB_FAIL;
        }
    }
    free(resp);
    return err;
}

int tr064_phonebook_search(const char *host, int port,
                           const char *user, const char *pass,
                           int phonebook_id, const char *query,
                           fb_contact_match_fn on_match, void *ctx,
                           bool *out_more,
                           int *out_err_code,
                           char *out_err_msg, size_t err_msg_cap)
{
    // On the heap: the httpd stack is small.
    struct search_work {
        fb_contact_search_t search;
        char url[256];
        char buf[512];
    } *w = malloc(sizeof(*w));
    if (!w) return PB_ERR_NO_MEM;

    int err = PB_ERR_INVALID_ARG;
    pb_http_stream_t *stream = NULL;
    if (!fb_contact_search_init(&w->search, query, on_match, ctx)) goto done;
    err = phonebook_url(host, port, user, pass, phonebook_id, w->url, sizeof(w->url),
                        out_err_code, out_err_msg, err_msg_cap);
    if (err != PB_OK) goto done;

    // The URL carries a session ID, so it is not logged.
    const pb_http_header_t headers[] = {
        { "User-Agent", http_util_user_agent() },
        { "Accept", "application/xml" },
    };
    int status = 0;
    int64_t length = 0;
    err = PB_FAIL;
    int rc = pb_http_stream_open(w->url, headers, sizeof(headers) / sizeof(headers[0]),
                                 5000, &stream, &status, &length);
    if (rc != PB_HTTP_OK || status != 200) {
        pb_log_err(TAG, "phone book %d download: %s, HTTP %d", phonebook_id,
                   pb_http_err_name(rc), status);
        goto done;
    }
    bool wanted = true;
    int n = 0;
    while (wanted && (n = pb_http_stream_read(stream, w->buf, sizeof(w->buf))) > 0) {
        if (pb_watchdog_is_subscribed()) pb_watchdog_reset();
        wanted = fb_contact_search_feed(&w->search, w->buf, (size_t)n);
    }
    if (wanted) {
        // Without its end some contacts may be missing from the matches.
        pb_log_err(TAG, "phone book %d download cut short", phonebook_id);
        goto done;
    }
    if (out_more) *out_more = w->search.more;
    err = PB_OK;
done:
    pb_http_stream_close(stream);
    free(w);
    return err;
}

// Fetches entry `uid` and builds the arguments that write it back with the
// new number, in *out_args (to be freed). The answer buffer is freed again
// before the write.
static tr064_contact_result_t entry_with_number(
    const char *url, const char *user, const char *pass,
    int phonebook_id, const char *uid,
    const char *number, const char *type, const char *dial_prefix,
    char **out_args, char *out_name, size_t name_cap,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap)
{
    char args[128];
    snprintf(args, sizeof(args),
             "<NewPhonebookID>%d</NewPhonebookID>"
             "<NewPhonebookEntryUniqueID>%s</NewPhonebookEntryUniqueID>",
             phonebook_id, uid);
    tr064_contact_result_t result = TR064_CONTACT_FAILED;
    fb_contact_edit_t *edit = malloc(sizeof(*edit));
    char *resp = malloc(PB_ENTRY_RESPONSE_CAP);
    if (!edit || !resp) goto done;
    resp[0] = '\0';

    int code = 0;
    int err = call_action(url, ONTEL_SERVICE, user, pass,
                          "GetPhonebookEntryUID", args, NULL,
                          resp, PB_ENTRY_RESPONSE_CAP,
                          &code, out_err_msg, err_msg_cap);
    if (out_err_code) *out_err_code = code;
    if (err != PB_OK) {
        // 713: no such entry, i.e. deleted since the search (which leaves out
        // the box's internal contacts, the other case of a 713).
        if (code == 713) result = TR064_CONTACT_GONE;
        goto done;
    }

    // In place: a copy would cost another 6 KB block.
    static const char OPEN[]  = "<NewPhonebookEntryData>";
    static const char CLOSE[] = "</NewPhonebookEntryData>";
    char *entry = strstr(resp, OPEN);
    char *end = entry ? strstr(entry, CLOSE) : NULL;
    if (!end) {
        if (strlen(resp) >= PB_ENTRY_RESPONSE_CAP - 1) {
            pb_log_warn(TAG, "contact %s is too large to edit", uid);
            result = TR064_CONTACT_TOO_LARGE;
        } else {
            pb_log_err(TAG, "GetPhonebookEntryUID: no entry in the answer");
        }
        goto done;
    }
    entry += sizeof(OPEN) - 1;
    size_t len = (size_t)(end - entry);

    fb_contact_result_t found = fb_contact_add_number(entry, len, uid, number, type,
                                                      dial_prefix, edit);
    if (out_name && name_cap) fb_contact_copy_name(out_name, name_cap, edit->name);
    if (found == FB_CONTACT_HAS_NUMBER) {
        result = TR064_CONTACT_HAS_NUMBER;
        goto done;
    }
    if (found != FB_CONTACT_EDIT) {
        pb_log_err(TAG, "contact %s: unexpected entry, not changed", uid);
        goto done;
    }

    size_t cap = len + strlen(edit->insert) + strlen(edit->nid) + 128;
    char *out = malloc(cap);
    if (!out) goto done;
    strbuf_t sb = sb_init(out, (int)cap);
    sb_appendf(&sb, "<NewPhonebookID>%d</NewPhonebookID><NewPhonebookEntryData>",
               phonebook_id);
    sb_appendf(&sb, "%.*s%s", (int)edit->nid_from, entry, edit->nid);
    sb_appendf(&sb, "%.*s%s", (int)(edit->from - edit->nid_to),
               entry + edit->nid_to, edit->insert);
    sb_appendf(&sb, "%.*s</NewPhonebookEntryData>", (int)(len - edit->to),
               entry + edit->to);
    if (sb.truncated) {
        free(out);
        goto done;
    }
    *out_args = out;
    result = TR064_CONTACT_OK;
done:
    free(resp);
    free(edit);
    return result;
}

tr064_contact_result_t tr064_phonebook_add_number(
    const char *host, int port, const char *user, const char *pass,
    int phonebook_id, const char *uid,
    const char *number, const char *type, const char *dial_prefix,
    char *out_name, size_t name_cap,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap)
{
    if (out_name && name_cap) out_name[0] = '\0';
    size_t digits = strspn(uid, "0123456789");
    if (digits == 0 || digits >= FB_CONTACT_UID_CAP || uid[digits]
            || !tr064_number_plausible(number) || !tr064_number_type_valid(type)) {
        return TR064_CONTACT_FAILED;
    }

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" ONTEL_CONTROL, host, port);
    char *args = NULL;
    tr064_contact_result_t result = entry_with_number(
        url, user, pass, phonebook_id, uid, number, type, dial_prefix,
        &args, out_name, name_cap, out_err_code, out_err_msg, err_msg_cap);
    if (result != TR064_CONTACT_OK) return result;

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) { free(args); return TR064_CONTACT_FAILED; }
    int code = 0;
    int err = call_action(url, ONTEL_SERVICE, user, pass,
                          "SetPhonebookEntryUID", args, NULL,
                          resp, SOAP_RESPONSE_CAP,
                          &code, out_err_msg, err_msg_cap);
    free(args);
    if (out_err_code) *out_err_code = code;
    if (err != PB_OK) {
        if (code == 713) {
            pb_log_info(TAG, "phonebook %d is read-only (synced) - not written",
                        phonebook_id);
            result = TR064_CONTACT_READ_ONLY;
        } else {
            pb_log_err(TAG, "SetPhonebookEntryUID(%d) failed", phonebook_id);
            result = TR064_CONTACT_FAILED;
        }
    } else {
        char stored[FB_CONTACT_UID_CAP] = "";
        xml_find_text(resp, "NewPhonebookEntryUniqueID", stored, sizeof(stored));
        if (stored[0] && strcmp(stored, uid) != 0) {
            pb_log_warn(TAG, "contact %s was stored as %s", uid, stored);
        }
        pb_log_info(TAG, "number added to contact %s in phonebook %d", uid, phonebook_id);
    }
    free(resp);
    return result;
}

// --- 2FA (X_AVM-DE_Auth) -------------------------------------------

// Best-effort: cancel any stale 2FA session before starting a fresh
// one. A previous failed SetClient4 attempt leaves the Fritz!Box in a
// "busy" state (errorCode 868) that blocks the next SetConfig(start)
// until either the user responds or the server-side timeout expires.
// Ignore any errors — this is housekeeping.
static void auth_cancel_pending(const char *url,
                                const char *admin_user, const char *admin_pass)
{
    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return;
    (void)call_action(url, X_AUTH_SERVICE,
                      admin_user, admin_pass,
                      "SetConfig", "<NewAction>stop</NewAction>", NULL,
                      resp, SOAP_RESPONSE_CAP,
                      NULL, NULL, 0);
    free(resp);
}

int tr064_auth_start(const char *host, int port,
                           const char *admin_user, const char *admin_pass,
                           char *out_token, size_t token_cap,
                           char *out_state, size_t state_cap,
                           char *out_methods, size_t methods_cap)
{
    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" X_AUTH_CONTROL, host, port);

    auth_cancel_pending(url, admin_user, admin_pass);

    const char *args = "<NewAction>start</NewAction>";

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, X_AUTH_SERVICE,
                                admin_user, admin_pass,
                                "SetConfig", args, NULL,
                                resp, SOAP_RESPONSE_CAP,
                                NULL, NULL, 0);
    if (err != PB_OK) { free(resp); return err; }

    if (out_token   && token_cap)   xml_find_text(resp, "NewToken",   out_token,   token_cap);
    if (out_state   && state_cap)   xml_find_text(resp, "NewState",   out_state,   state_cap);
    if (out_methods && methods_cap) xml_find_text(resp, "NewMethods", out_methods, methods_cap);

    pb_log_info(TAG, "2FA start → token=%.16s… state=%s methods=%s",
             out_token ? out_token : "", out_state ? out_state : "",
             out_methods ? out_methods : "");
    free(resp);
    return PB_OK;
}

int tr064_auth_get_state(const char *host, int port,
                               const char *admin_user, const char *admin_pass,
                               const char *token_2fa,
                               char *out_state, size_t state_cap)
{
    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" X_AUTH_CONTROL, host, port);

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) return PB_ERR_NO_MEM;
    int err = call_action(url, X_AUTH_SERVICE,
                                admin_user, admin_pass,
                                "GetState", NULL, token_2fa,
                                resp, SOAP_RESPONSE_CAP,
                                NULL, NULL, 0);
    if (err != PB_OK) { free(resp); return err; }

    char state_local[32] = "";
    xml_find_text(resp, "NewState", state_local, sizeof(state_local));
    pb_log_info(TAG, "2FA state → %s", state_local);
    if (out_state && state_cap) {
        strncpy(out_state, state_local, state_cap - 1);
        out_state[state_cap - 1] = '\0';
    }
    free(resp);
    return PB_OK;
}

int tr064_provision_sip_client(const char *host, int port,
                                     const char *admin_user, const char *admin_pass,
                                     const char *phone_name,
                                     const char *on_conflict,
                                     const char *token_2fa,
                                     tr064_sip_result_t *out,
                                     sip_pick_t *pick)
{
    if (!host || !admin_user || !admin_pass || !out || !pick) return PB_ERR_INVALID_ARG;
    out->error_code = 0;
    out->error_message[0] = '\0';

    char url[96];
    snprintf(url, sizeof(url), "http://%s:%d" X_VOIP_CONTROL, host, port);
    pb_log_info(TAG, "provisioning SIP client on %s (user=%s)", url, admin_user);

    // 1) Read the box's SIP clients (read-only, no 2FA needed).
    sip_client_t *clients = calloc(SIP_PICK_MAX_CLIENTS, sizeof(*clients));
    if (!clients) return PB_ERR_NO_MEM;
    int count = 0;
    int err = scan_clients(url, admin_user, admin_pass, clients, &count,
                           &out->error_code,
                           out->error_message, sizeof(out->error_message));
    if (err != PB_OK) {
        pb_log_err(TAG, "reading the SIP clients failed");
        free(clients);
        return err;
    }

    // 2) Decide which entry to write (sip_client_pick.c): our own entry
    //    from an earlier setup, a new "phoneblock-dongle", or — when other
    //    PhoneBlock entries exist — what the user chose. A conflict or a
    //    refused choice writes nothing.
    sip_pick_decide(clients, count, config_sip_user(), config_sip_host(),
                    host, on_conflict,
                    phone_name && phone_name[0] ? phone_name : "PhoneBlock",
                    pick);
    free(clients);
    switch (pick->action) {
        case SIP_PICK_CONFLICT:
            pb_log_info(TAG, "%d PhoneBlock entries on the box, asking the user",
                        pick->entry_count);
            out->error_code = TR064_ERR_CONFLICT;
            snprintf(out->error_message, sizeof(out->error_message),
                     "A PhoneBlock device is already set up on this Fritz!Box.");
            return PB_FAIL;
        case SIP_PICK_REFUSE:
            pb_log_warn(TAG, "on_conflict '%s' refused: %s",
                        on_conflict ? on_conflict : "", pick->reason);
            out->error_code = TR064_ERR_REFUSED;
            snprintf(out->error_message, sizeof(out->error_message), "%s",
                     pick->reason);
            return PB_FAIL;
        case SIP_PICK_OVERWRITE:
            pb_log_info(TAG, "overwriting SIP client '%s' at index %d",
                        pick->username, pick->index);
            break;
        case SIP_PICK_CREATE:
            pb_log_info(TAG, "creating SIP client '%s' at free slot %d",
                        pick->username, pick->index);
            break;
    }

    // 3) SetClient4 at the chosen index (creates or overwrites) with a
    //    fresh random password. All string-shaped values get XML-escaped
    //    on the way in; username and password are alphanumeric plus '-',
    //    so this is defensive there, but the display name may come from
    //    the box or from user input. The name buffer holds the worst case
    //    (every character an entity of up to 6 bytes), so the escape
    //    never cuts an entity in half.
    char pass_buf[24];   // 23 chars + NUL
    gen_random_password(pass_buf, sizeof(pass_buf));
    char phone_name_esc[SIP_PICK_NAME_CAP * 6];
    char user_esc[SIP_PICK_USER_CAP * 6];
    char pass_esc[96];
    xml_escape(pick->username, user_esc,       sizeof(user_esc));
    xml_escape(pass_buf,       pass_esc,       sizeof(pass_esc));
    xml_escape(pick->name,     phone_name_esc, sizeof(phone_name_esc));

    // Sized for the worst case of the escaped fields (~1.1 KB); checked
    // anyway, since a cut-off argument list would be malformed XML.
    enum { ARGS_CAP = 1280 };
    char *args = malloc(ARGS_CAP);
    if (!args) return PB_ERR_NO_MEM;
    strbuf_t sb = sb_init(args, ARGS_CAP);
    sb_appendf(&sb,
        "<NewX_AVM-DE_ClientIndex>%d</NewX_AVM-DE_ClientIndex>"
        "<NewX_AVM-DE_ClientPassword>%s</NewX_AVM-DE_ClientPassword>"
        "<NewX_AVM-DE_ClientUsername>%s</NewX_AVM-DE_ClientUsername>"
        "<NewX_AVM-DE_PhoneName>%s</NewX_AVM-DE_PhoneName>"
        "<NewX_AVM-DE_ClientId></NewX_AVM-DE_ClientId>"
        "<NewX_AVM-DE_OutGoingNumber></NewX_AVM-DE_OutGoingNumber>"
        "<NewX_AVM-DE_InComingNumbers></NewX_AVM-DE_InComingNumbers>",
        pick->index, pass_esc, user_esc, phone_name_esc);
    if (sb.truncated) {
        pb_log_err(TAG, "SetClient4 arguments do not fit %d bytes", ARGS_CAP);
        free(args);
        out->error_code = TR064_ERR_REFUSED;
        snprintf(out->error_message, sizeof(out->error_message),
                 "The device name is too long for the Fritz!Box request.");
        return PB_FAIL;
    }

    char *resp = malloc(SOAP_RESPONSE_CAP);
    if (!resp) { free(args); return PB_ERR_NO_MEM; }
    err = call_action(url, X_VOIP_SERVICE,
                      admin_user, admin_pass,
                      "X_AVM-DE_SetClient4", args,
                      token_2fa,
                      resp, SOAP_RESPONSE_CAP,
                      &out->error_code,
                      out->error_message, sizeof(out->error_message));
    free(args);
    if (err != PB_OK) { free(resp); return err; }

    char internal_num[16] = "";
    xml_find_text(resp, "NewX_AVM-DE_InternalNumber",
                  internal_num, sizeof(internal_num));
    free(resp);

    strncpy(out->sip_user, pick->username, sizeof(out->sip_user) - 1);
    out->sip_user[sizeof(out->sip_user) - 1] = '\0';
    strncpy(out->sip_pass, pass_buf,     sizeof(out->sip_pass) - 1);
    out->sip_pass[sizeof(out->sip_pass) - 1] = '\0';
    strncpy(out->internal_number, internal_num,
            sizeof(out->internal_number) - 1);
    out->internal_number[sizeof(out->internal_number) - 1] = '\0';

    pb_log_info(TAG, "provisioned user='%s' internal='%s'",
             out->sip_user, out->internal_number);
    return PB_OK;
}
