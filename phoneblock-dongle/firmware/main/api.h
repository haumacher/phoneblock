#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

#include "blocklist_lookup.h"   // blocklist_source_t

typedef enum {
    VERDICT_LEGITIMATE,
    VERDICT_SPAM,
    VERDICT_ERROR,
} verdict_t;

// Per-call latency breakdown of one HTTPS API request, derived from the
// esp_http_client event timeline (see http_event_shared in api.c).
// Investigation aid for issue #329 — splits the single round-trip time
// into the four phases that can each be a latency culprit:
//
//   connect_us  perform start -> TCP+TLS connected. DNS lookup, TCP
//               3-way handshake, and the (resumed or full) TLS
//               handshake. This is the phase TLS session resumption
//               shrinks.
//   request_us  connected -> request headers sent.
//   wait_us     request sent -> first response header (time to first
//               byte). Server-side processing plus one network RTT;
//               comparing wait_us of /api/check-prefix against
//               /api/test isolates the server-side processing delta.
//   download_us first response header -> transfer finished. Response
//               streaming and transfer time.
//
// total_us is the full esp_http_client_perform() wall time. A phase
// whose boundary event never fired is left at 0. `valid` is true once
// a measurement has completed.
typedef struct {
    int64_t connect_us;
    int64_t request_us;
    int64_t wait_us;
    int64_t download_us;
    int64_t total_us;
    bool    valid;
} api_phases_t;

// Why the last API call failed (issue #551). A call whose connection never
// came up used to surface its timeout as "API latency 10033 ms", which reads
// like a slow server; the dashboard now names the cause instead. Values are
// reported as api_fail_kind_name() strings in /api/status.
typedef enum {
    API_FAIL_NONE = 0,   // success: 2xx response
    API_FAIL_DNS,        // phoneblock.net could not be resolved
    API_FAIL_CONNECT,    // no TCP connection (refused, unreachable, no route)
    API_FAIL_TLS,        // TLS handshake / certificate check failed
    API_FAIL_TIMEOUT,    // no connection or no answer within the timeout
    API_FAIL_HTTP,       // the server answered, but with a non-2xx status
    API_FAIL_OTHER,      // any other transport error
} api_fail_kind_t;

#define API_FAIL_DETAIL_LEN 48
#define API_FAIL_CALL_LEN   16

// One failed API call: what failed, why, and when.
typedef struct {
    api_fail_kind_t kind;
    int     http_status;                   // API_FAIL_HTTP only, else 0
    char    detail[API_FAIL_DETAIL_LEN];   // native error name, e.g. "ESP_ERR_HTTP_CONNECT"
    char    call[API_FAIL_CALL_LEN];       // the request: "test", "check-prefix", ...
    int64_t at_us;                         // pb_monotonic_us() when it was recorded
    int64_t elapsed_us;                    // how long the failed attempt took
} api_failure_t;

// Classifies one finished request. `transport_ok` is false when no response
// arrived at all; `fail_class` (a pb_http_fail_t, see platform.h) then says
// why. With a response, every non-2xx status counts as API_FAIL_HTTP.
api_fail_kind_t api_fail_kind(bool transport_ok, int fail_class, int http_status);

// Stable lower-case name of a kind for /api/status ("dns", "connect", "tls",
// "timeout", "http", "other"; "" for API_FAIL_NONE).
const char *api_fail_kind_name(api_fail_kind_t kind);

// Display + count info lifted from the /api/check-prefix response.
// Populated by phoneblock_check() when called with a non-NULL `out`.
//
// `label` and `location` are non-empty only if the queried number had
// an active row in the NUMBERS table. Archived rows are filtered out
// by the server (`AND s.ACTIVE`) and produce empty strings here.

// How the dongle characterises a call for the user's log, independent of
// the action-driving verdict_t. Both display surfaces — the web UI
// (verdictLabel in index.html) and the e-mail report (verdict_label in
// mail.c) — render this same enum, so the wording stays identical across
// both. Absence of any negative signal is deliberately *not* "legitimate":
// only a phone-book match or a whitelist entry earns PB_ASSESS_LEGITIMATE;
// a number the community simply hasn't rated is PB_ASSESS_UNKNOWN.
typedef enum {
    PB_ASSESS_UNKNOWN = 0,   // checked against the community, no signal → "unbekannt"
    PB_ASSESS_LEGITIMATE,    // phone book or whitelist (personal/community) → "legitim"
    PB_ASSESS_SUSPECT,       // votes present but below threshold → "SPAM-VERDACHT (…)"
    PB_ASSESS_SPAM,          // community spam from the live API → "SPAM (n direkt, m Range)"
    PB_ASSESS_SPAM_LIST,     // community spam from the local cache → "SPAM (Blockliste, …)"
    PB_ASSESS_BLACKLIST,     // personal blacklist override → "Blacklist (…)"
    PB_ASSESS_ERROR,         // lookup failed → "Fehler"
    // Blocked by one of the user's own caller-name patterns (issue #502) —
    // the Fritz!Box announced a name matching config_spam_names(), so no
    // number lookup happened at all. Appended, never renumbered: the value
    // is stored in the recent-calls ring.
    PB_ASSESS_NAME_PATTERN,  // → "SPAM (Namensmuster)"
    // A '*'-prefixed internal dial code forced to SPAM to exercise the answer
    // path (config_accept_test_calls). Labelled "Test", never counted as spam.
    PB_ASSESS_TEST,          // → "Test"
    // Anonymous/withheld caller answered with the dedicated announcement.
    PB_ASSESS_ANONYMOUS,     // → "Unterdrückte Rufnummer"
} pb_assessment_t;

// `assessment` drives the log label (see pb_assessment_t). It is derived
// from the community signal plus any personal override / list source.
//
// `direct_votes` / `range_votes` are the community tallies against the
// number, surfaced for the SPAM and SPAM-VERDACHT labels: direct votes
// cast against the exact number, and the raw neighbourhood (10-/100-block)
// signal respectively. Both are 0 for list-cache hits, which carry no
// per-number counts (the binary blocklist stores only a black/white bit).
//
// `wildcard` is true when a local-cache hit matched a range/prefix entry
// rather than the exact number — it selects the "(Bereich)" vs "(Nummer)"
// qualifier on the Blacklist / SPAM-(Blockliste) labels.
typedef struct {
    verdict_t       verdict;        // action-driving decision (ring vs. take call)
    pb_assessment_t assessment;     // how to characterise it in the call log
    int             direct_votes;   // direct community votes against the number
    int             range_votes;    // raw neighbourhood (range) votes
    bool            wildcard;        // local-cache hit was a range/prefix, not exact
    // The local list that answered (BL_SRC_NONE for the live API): tells an
    // address-book hit ("Zusätzliche Blockliste", #765) from a community one,
    // both PB_ASSESS_SPAM_LIST.
    blocklist_source_t source;
    char            label[32];
    char            location[80];
} pb_check_result_t;

// Initialise the API layer. Must be called exactly once from app_main,
// before any task that can call phoneblock_check() is started: it
// creates the mutex that serialises the shared, session-resuming HTTP
// client used for spam lookups. Cheap; does no network I/O.
void phoneblock_api_init(void);

// Query the PhoneBlock API for the given phone number.
// The number is passed through unmodified — the server normalizes.
// Returns VERDICT_SPAM, VERDICT_LEGITIMATE, or VERDICT_ERROR on
// transport/parse problems.
//
// If `out` is non-NULL it is populated with display fields and vote
// counts (see pb_check_result_t). Pass NULL when the caller only
// needs the verdict.
//
// If `phases_opt` is non-NULL it receives the latency breakdown of the
// underlying /api/check-prefix call (see api_phases_t). Pass NULL when
// the caller does not measure latency.
verdict_t phoneblock_check(const char *phone_number, pb_check_result_t *out,
                           api_phases_t *phases_opt);

// Outcome of phoneblock_selftest(). Only PB_SELFTEST_REJECTED says
// anything about the token; the other failures are about the network or
// the server and must not send the user off to request a new token.
typedef enum {
    PB_SELFTEST_OK = 0,      // HTTP 200: reachable, token accepted
    PB_SELFTEST_UNREACHABLE, // transport failure: DNS, connect, TLS, timeout
    PB_SELFTEST_REJECTED,    // HTTP 401/403: the server refused the token
    PB_SELFTEST_SERVER,      // any other HTTP status (5xx, proxy page, ...)
} pb_selftest_t;

// Verify API reachability + token validity via GET /test (expects
// HTTP 200). Returns PB_SELFTEST_OK on success, otherwise the kind of
// failure. Logs the outcome and records a stats error on failure. The
// answer carries the name the user gave this dongle in the account, which
// is stored (config_device_name()). An older server answers "ok" instead:
// the stored name stays.
//
// `will_retry` says that the caller tries again after
// PB_SELFTEST_UNREACHABLE: a failed request is then recorded as a warning
// instead of an error, including the lines of the ESP-IDF libraries. A
// failure with an HTTP answer is recorded as an error either way.
//
// If `phases_opt` is non-NULL it receives the latency breakdown of the
// /api/test call (see api_phases_t). Pass NULL when latency is not
// measured.
pb_selftest_t phoneblock_selftest(api_phases_t *phases_opt, bool will_retry);

// Reads the country dial prefix ("+49", "+44", …) of the PhoneBlock
// account this dongle's token belongs to, via GET /api/account. On
// success writes it to `out` (NUL-terminated, truncated to `cap`) and
// returns true; returns false on any transport, status or parse failure,
// leaving `out` empty.
//
// Called once, when a token is activated, to seed config_dial_prefix()
// with the country the user already configured on phoneblock.net — from
// then on the country is a device setting owned by the web UI, so this is
// deliberately not on any refresh schedule.
//
// The response also carries the account's login, display name and e-mail.
// Only dialPrefix is read; nothing else is stored, and the failure path
// logs the status code rather than the body.
bool phoneblock_fetch_dial_prefix(char *out, size_t cap);

// Label of the dongle's API token on phoneblock.net, shown in the account's
// API key list. Both sign-in flows pass it: the redirect flow as tokenLabel
// of /mobile/login, the device-code link (Linux, link.c) as its label.
#define PB_TOKEN_LABEL "PhoneBlock-Dongle"

// Changes the name of this dongle in the PhoneBlock account (PUT /api/device)
// and stores the name the server reports back, which it may have trimmed.
// "" resets it. Returns false, with nothing stored, if the server did not
// take it.
bool phoneblock_set_device_name(const char *name);

// Activates a freshly obtained API token — the end of every sign-in, the
// redirect flow's /token-callback and the device-code link alike: stores the
// token, runs the self-test at once (so the dashboard has an API latency on
// its first poll and the token-health flag is fresh), and seeds the country
// from the account once, while the device still has the "+49" default (from
// then on the country belongs to the web UI; re-pairing must not overwrite
// a user's choice). The country is best-effort: on failure the default
// stands. `origin` prefixes the log lines ("token-callback", "link").
//
// Returns false only when the token could not be stored; nothing else is
// done then. Never logs the token itself.
bool phoneblock_adopt_token(const char *token, const char *origin);

// Ships a diagnostic log body (newline-separated WARN/ERROR lines) via
// POST /api/dongle/log. Runs on the shared session-resuming client so
// the daily upload resumes the TLS ticket the selftest just primed
// instead of paying a second full handshake (and its stack-hungry P-384
// certificate-chain verification). Serialised with phoneblock_check()/
// phoneblock_selftest() via the internal mutex; safe to call right after
// phoneblock_selftest() on the same task. Returns the HTTP status code,
// or -1 on a transport/setup failure.
int phoneblock_post_log(const char *body, size_t len);

// Longest comment accepted with a rating. The server's column holds far
// more (8192); this is the device's own frugality — it bounds the JSON body
// built on the stack in phoneblock_rate() and matches what is reasonable to
// type into the dongle's web UI.
#define PB_RATE_COMMENT_CAP 240

// Submit a spam rating for `phone` with the given rating code (e.g.
// "B_MISSED", "E_ADVERTISING"). `comment` is optional free text (NULL or
// "" for none), at most PB_RATE_COMMENT_CAP bytes — it is JSON-escaped
// here, so callers pass it through verbatim and must NOT pre-escape.
// Returns true when the server accepts the rating (HTTP 200).
bool phoneblock_rate(const char *phone, const char *rating, const char *comment);

// Reports a confirmed SPAM call to the server (POST /api/report-call/{phone}).
// Called after phoneblock_check() returns VERDICT_SPAM via the privacy-
// preserving k-anonymity endpoint, so the server can keep its space-
// constrained blocklists tailored. Phone is in international form
// ("+49..."); we send it in the legacy "00"-prefix form to avoid
// URL-encoding the leading "+". Returns true on HTTP 204.
bool phoneblock_report_call(const char *phone);

// Verifies an identity-assertion JWT against the public
// /auth/verify-code endpoint. On success, returns true and writes
// the JWT subject (PhoneBlock user-name) into `user_out` (NUL-
// terminated, truncated to user_cap). Returns false on any failure.
//
// Intentionally NOT bearer-authenticated: the auth gate must keep
// working even if the user later deletes the dongle's API token on
// phoneblock.net. Lockout protection lives on the dongle, which
// pins the owner name at first activation and refuses any
// subsequent JWT whose subject does not match.
bool phoneblock_verify_auth_code(const char *code, const char *state,
                                 char *user_out, size_t user_cap);

// Exchanges the dongle's API token for a short-lived one-shot login
// ticket bound to `next` (a server-relative path on phoneblock.net).
// On success, writes the full redemption URL
// "<base-url>/auth/login-ticket?t=<jwt>" to `url_out` and returns
// true. Caller hands `url_out` to the browser via a 302; the long-
// lived API token never leaves the dongle.
bool phoneblock_mint_login_ticket(const char *next, char *url_out, size_t url_cap);

// Live token-health flag, fed from every Bearer-authenticated API
// call: 401/403 flips it to false, any 2xx flips it back. Transport
// errors and 5xx responses leave it untouched, since they say nothing
// about the token. Used by the web-UI status panel and the LED's
// DEGRADED state to surface a server-side token revocation without
// waiting for the next daily self-test.
//
// Boot default is true so a freshly powered dongle does not announce
// "rejected" before the first call has even run.
bool api_token_is_valid(void);
