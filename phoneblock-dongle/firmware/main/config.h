#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "call_rec_cfg.h"   // PB_CALL_RECORDING
#include "display_cfg.h"    // DISPLAY_PRESENT


// Runtime configuration with a two-stage source of truth:
//
//   1. NVS (namespace "phoneblock") — what the user configured via the
//      web UI; lives across reboots and firmware updates.
//   2. Kconfig — compile-time defaults, used whenever the corresponding
//      NVS key is unset. Keeps `sdkconfig.defaults.local` useful for
//      development.
//
// On boot, config_load() populates an in-RAM cache from NVS or the
// Kconfig fallback. Getters return pointers into that cache; treat
// them as read-only and valid until the next config_update() call.

void config_load(void);

// SIP
const char *config_sip_host(void);
int         config_sip_port(void);
const char *config_sip_user(void);
const char *config_sip_pass(void);
int         config_sip_expires(void);
// Internal extension number assigned by the Fritz!Box TR-064 flow,
// for display in the dashboard. Empty when SIP is configured manually
// or via a provider preset (the server does not hand it back).
const char *config_sip_internal_number(void);
// Extended SIP parameters persisted for provider setups that need
// more than the Fritz!Box happy path. The current sip_register.c
// only implements UDP + single-user digest; these fields are still
// captured so the UI can round-trip them and so later backend
// extensions (TLS, separate auth-user, outbound proxy, realm, SRTP)
// do not need another NVS migration.
//   transport: "udp" (default) | "tcp" | "tls"
//   auth_user: empty = use sip_user
//   outbound:  outbound proxy "host[:port]", empty = go via registrar
//   realm:     override the realm from the server's challenge
//   srtp:      "off" (default) | "optional" | "mandatory"
const char *config_sip_transport(void);
const char *config_sip_auth_user(void);
const char *config_sip_outbound(void);
const char *config_sip_realm(void);
const char *config_sip_srtp(void);
const char *config_contact_host_override(void);
int         config_contact_port_override(void);

// Local UDP/TCP port the dongle binds and advertises for SIP, and the
// UDP port it binds for RTP audio. Both default to a high, "unsuspicious"
// value (15060 / 16000) that dodges router SIP-ALGs and is forwardable
// 1:1 behind NAT. Always return a usable port (never 0). Configurable so
// a user with a restrictive router can move them.
int         config_sip_local_port(void);
int         config_rtp_port(void);

// STUN server ("host" or "host:port"; default port 3478) the dongle
// queries on its own RTP socket to discover the public (post-NAT) IP:port
// its media will appear to come from. That endpoint is advertised in the
// SDP answer instead of the unmapped local port, which is only correct
// when the router happens to preserve that port across NAT. Empty (the
// default) disables STUN; a provider preset fills it in (e.g. Telekom →
// stun.t-online.de).
const char *config_stun_server(void);

// Fritz!Box "app" credentials created by
// X_AVM-DE_AppSetup:RegisterApp during the setup wizard. Only
// Phone rights, no internet access — used by the later sync task
// to talk TR-064 without keeping the admin password around.
// Empty strings mean "setup never ran successfully against a
// Fritz!Box" (or ran against an older one without AppSetup).
const char *config_fritzbox_app_user(void);
const char *config_fritzbox_app_pass(void);

// The phonebook that "add this caller to the Fritz!Box address book"
// writes to, as a decimal NewPhonebookID ("0" is the box's default
// "Telefonbuch"). Empty means no phonebook has been chosen yet — the
// first add learns it, either implicitly (exactly one writable book) or
// from the user's pick. The name is cached alongside for display only;
// the ID is what writes use.
const char *config_fritzbox_phonebook(void);
const char *config_fritzbox_phonebook_name(void);

// Whether the daily + manual Fritz!Box-blocklist sync is enabled.
// Default off — the feature is explicit opt-in.
bool        config_sync_enabled(void);

// Whether calls that bypass the PhoneBlock API check — Fritz!Box
// address-book matches and internal/non-dialable numbers (**NN
// codes, *21# feature dials, …) — should be added to the recent-
// calls list. Counters (total/legitimate) are always updated; this
// flag only controls whether the list itself records the call.
// Default on so new users see every call the dongle handled.
bool        config_log_known_calls(void);

// Whether a call from an anonymous/withheld caller is answered with the
// separate suppressed-number announcement. Default off.
bool        config_anon_announce(void);

// Whether the global log hook also mirrors INFO lines (not just
// WARN/ERROR) into the log panel. Default off; a troubleshooting toggle
// — INFO carries the context (tried host:port, request URLs, …) that a
// bare WARN/ERROR omits. Floods the 47-entry ring, so meant to be turned
// on, reproduced, read, and turned off again.
bool        config_log_info(void);

// Whether the status LED runs in "quiet mode". Default off — the LED is
// solid-on in the READY state, as it always has been. When on, READY
// instead leaves the LED *dark*: off now means "everything is fine", so
// a lit/blinking LED unambiguously signals a problem (setup needed,
// registration lost, token rejected, no connection). Only the READY
// pattern changes; the fault states keep their existing blink/on
// patterns, so the dongle still signals trouble visibly. Meant for
// living-room installs where a permanently-lit LED is a nuisance.
bool        config_led_quiet(void);

// The dongle's host name on the LAN (#714): sent as the DHCP host name
// (option 12) and announced via mDNS as `<name>.local`. The NVS value if the
// user set one in the web UI, else HOSTNAME_DEFAULT ("answerbot"). Always
// satisfies hostname_valid(), so both users can take it as is.
const char *config_hostname(void);

// The name the user gave this dongle in the PhoneBlock account (the label of
// its API token), "" without one. The server owns it: the self-test stores
// what the server reports (api.h), so it is only as fresh as the last one.
// UTF-8 free text: escape it for HTML. The server allows 64 UTF-16 units,
// at most 3 bytes each.
#define DEVICE_NAME_CAP (64 * 3 + 1)
const char *config_device_name(void);

// Maximum Wi-Fi transmit power in dBm. Defaults to 15 dBm and is clamped to
// the supported user range.
#define CONFIG_WIFI_TX_POWER_MIN_DBM 8
#define CONFIG_WIFI_TX_POWER_MAX_DBM 20
// Returns the configured maximum Wi-Fi transmit power, or the default.
int         config_wifi_tx_power_dbm(void);
// Whether a maximum Wi-Fi transmit power is in the supported user range.
bool        config_wifi_tx_power_dbm_valid(int dbm);

// Whether the display is rotated by 180°. Depending on how the Fritz!Box's
// USB port is oriented, the stick sits upside down; this turns the logo the
// right way up. Default off; only meaningful with a display (display.h).
bool        config_lcd_flipped(void);

#if DISPLAY_PRESENT
// Seconds until the display's backlight dims (#773), as stored: "30", "60",
// "120", "300" or "always"; "" = the default. Raw value; the display
// resolves it per board with dm_dim_seconds() (display_model.h), which
// ignores what the board does not offer.
const char *config_display_dim(void);
#endif

// Board hardware settings (#730, board.h): the status LED spec
// ("none", "gpio:<pin>[:low]", "apa102:<data>:<clock>", "ws2812:<pin>")
// and whether the display is on ("1"/"0"). "" = not set, use the detected
// default. Raw stored values; board_effective() validates and resolves them.
const char *config_led_hw(void);
const char *config_display(void);

// Whether the web UI requires "Login with PhoneBlock" before
// showing call data or accepting setting changes. Default off —
// during initial provisioning the LAN-local UI must be reachable
// without credentials. Activated explicitly by the user only after
// a successful round-trip through the SSO flow, which proves the
// browser will be able to log in (avoids the lockout case).
bool        config_auth_enabled(void);

// The level of the access protection (#890), in a key of its own next to
// auth_enabled: an older firmware knows only auth_enabled and protects
// everything after a downgrade, and a dongle updated with protection on has
// no level yet and keeps protecting everything.
#define CONFIG_AUTH_LEVEL_SETTINGS "settings"

// True only for the level "Settings only": protection on, start page open
// on the home network. Any other stored value means "Everything".
bool        config_auth_settings_only(void);

// With "Settings only": without a login the start page only shows, its
// actions (report, whitelist, phone book, delete) need the login.
bool        config_auth_start_readonly(void);

// POSIX TZ string for the wall clock (see time_sync.c). NVS value if the
// user set one via the web UI, else the CONFIG_DONGLE_DEFAULT_TZ Kconfig
// default (Europe/Berlin). Always non-empty.
const char *config_timezone(void);

// UI / content locale code selected in the web UI ("de", "en", "fr", …),
// persisted so the autonomously-generated status mail and the answer-bot
// announcement can be localized to the language the user picked. Empty or
// corrupt NVS reads back as "en". Always a value that satisfies
// config_lang_code_valid(), so it is safe to splice into a CDN asset URL
// and a file name on the device.
const char *config_ui_lang(void);

// True once a valid UI language has actually been configured (NVS holds a
// config_lang_code_valid() code), i.e. config_ui_lang() is a real choice and
// not the "en" default. The web UI reads this to auto-pick the browser's
// language on first contact without clobbering a user's real selection.
bool        config_ui_lang_is_set(void);

// True if code is a well-formed locale code (2..11 chars of [a-z0-9] with
// single interior hyphens). Used to validate the ui_lang POST before it is
// written and, defensively, on every read.
bool        config_lang_code_valid(const char *code);

// Country dial prefix of the line ("+49", "+44", "+351", …), used to expand
// a caller ID that arrives in national form (single leading trunk "0") into
// E.164 — see normalize_e164() / phone_normalise(). Getting this wrong does
// not just mislabel the caller's country: the expanded number is what gets
// hashed for the /api/check-prefix lookup and submitted to /api/report-call,
// so a foreign line silently missed every spam verdict (issue #505).
//
// Defaults to "+49" for devices that predate the setting; a freshly
// activated device adopts its PhoneBlock account's country instead. Always
// satisfies config_dial_prefix_valid().
const char *config_dial_prefix(void);

// True once a country has actually been configured (NVS holds a
// config_dial_prefix_valid() value), i.e. config_dial_prefix() is a real
// choice and not the "+49" default. Gates the one-shot adoption from the
// account at token activation, so re-pairing cannot overwrite a user's
// explicit selection.
bool        config_dial_prefix_is_set(void);

// True if prefix is "+" followed by 1..3 digits, the first non-zero — the
// shape the server's account API accepts. Used to validate the dial_prefix
// POST before it is written and, defensively, on every read.
bool        config_dial_prefix_valid(const char *prefix);

// PhoneBlock user-name pinned at first activation of the access
// gate. Subsequent logins are accepted only when the JWT subject
// returned by the server matches this string. Empty when the gate
// is off; cleared together with config_auth_enabled when the user
// disables the gate. Trust-on-first-use: deliberately *not* tied
// to the configured API token, so deleting that token on
// phoneblock.net does not lock the user out of their own dongle.
const char *config_auth_user(void);

// Persistent "stay logged in" cookie value. Set when the user
// completes a successful SSO round-trip with the "remember me" box
// checked, cleared on logout, factory-reset, gate-disable, or
// when another browser opts-in (only one remembered browser at a
// time). Empty string = no remembered browser. The plaintext hex
// blob is also the cookie value sent to the browser, so anyone
// with NVS read access could replay it — the threat model already
// assumes physical custody of the dongle.
const char *config_auth_persist(void);

// Whether the daily firmware self-update task is allowed to install
// a newer version from the CDN. Default on. Auto-disabled when the
// user uploads a firmware image manually via the web UI — without
// this guard the auto-updater would happily overwrite a hand-picked
// build on the next nightly poll. Re-enable explicitly from the UI
// when ready to follow the released stream again.
bool        config_auto_update_enabled(void);

// OTA update channel the daily self-update and the manual "check"
// button poll. The manifest URL is built as
// <CONFIG_PHONEBLOCK_OTA_BASE_URL>/<channel>/ota-<target>.json, so the
// channel is the path segment that selects the released stream.
// Always returns one of the two known-safe literals "stable" (default)
// or "beta": any other / corrupt NVS value maps to "stable", which
// keeps the result safe to splice straight into the poll URL. "beta"
// is opt-in for users testing pre-release builds; releases publish to
// both channels so beta is always >= stable (see scripts/release.sh).
const char *config_ota_channel(void);

// Whether crashreport.c is allowed to upload a stored core dump to
// the PhoneBlock backend on the boot following a panic. Default on
// — the dump is otherwise dead weight in flash and the operator's
// only signal of field crashes. Set to false from the web UI to
// opt out; crashreport.c then erases pending dumps without sending
// them, so flipping the toggle later doesn't ship historical state
// the user no longer wants out the door.
bool        config_crash_report_enabled(void);

// Whether '*'-prefixed callers (Fritz!Box internal dial codes like
// **622 or *21#) are answered as SPAM, bypassing the API and the
// phone-book skip. Lets the user exercise the full
// answer + audio + BYE path by calling the dongle's extension from
// another internal Fritz!Box phone, without blacklisting a real
// external number on PhoneBlock. Default comes from
// CONFIG_SIP_TEST_FORCE_SPAM_STAR_NUMBERS until the user toggles
// the runtime setting in the web UI.
bool        config_accept_test_calls(void);

// Whether the local-blocklist lookup honours wildcard prefix entries
// from the community list (e.g. block the whole "030 12 34*" range
// when it has been flagged as spam). Default on; users who want strict
// exact-match-only blocking can turn it off without the server having
// to know — the binary file always carries the prefix section, the
// flag is evaluated locally at lookup time.
bool        config_blocklist_wildcards(void);

// Whether the local blocklist cache is active. Default on. When off, the
// daily download is skipped and call-time lookups bypass the local
// community/personal files and query the server API directly — the user
// trades the offline-resilient fast path for always-live server results.
bool        config_blocklist_enabled(void);

// Caller names that mean spam: '|'-separated texts, matched case-insensitively
// as substrings against the name the Fritz!Box announces in the INVITE (see
// name_filter.h for the syntax and issue #502 for the motivation). Empty — the
// default — means the name filter is off and the display name is only used for
// the is_known_contact() phone-book skip as before.
const char *config_spam_names(void);

// The subscribed CardDAV address book (#765, carddav_sync.h): the URL as the
// user typed it (server, account or address book; the discovery resolves it
// to config_carddav_book()), empty = off, and the Basic-auth
// credentials (no Authorization header while the user is empty). The
// password is write-only towards the web UI, like the SMTP password (#792):
// never in /api/status, never in the log.
#define CONFIG_CARDDAV_URL_CAP 256
const char *config_carddav_url(void);
const char *config_carddav_user(void);
const char *config_carddav_pass(void);
// The address book the discovery resolved carddav_url to (carddav_sync.h):
// the URL the daily REPORT goes to, "" until one was found, and its display
// name. Cleared when URL or user change (carddav_sync_settings_changed()) and
// by the factory reset.
const char *config_carddav_book(void);
const char *config_carddav_book_name(void);
int         config_set_carddav_book(const char *url, const char *name);

// PhoneBlock
// Site root URL, without "/api" suffix — api.c appends "/api/…",
// web.c appends "/mobile/…" directly.
const char *config_phoneblock_base_url(void);
const char *config_phoneblock_token(void);

// Minimum-vote thresholds for SPAM blocking. Two independent values
// because direct hits ("this exact number was reported") are a much
// stronger signal than range hits ("numbers in the same 10/100-block
// were reported"); applying one threshold to both flattens that
// distinction.
//
//   SPAM ⟺  direct  >= min_direct_votes
//        ∨  (min_range_votes >= 1  ∧  wildcard >= min_range_votes)
//
// Defaults: direct=4 (matches DB.MIN_VOTES on the server / public
// blocklist export), range=10 (more conservative since range evidence
// is weaker). min_range_votes=0 disables range-blocking entirely.
int         config_min_direct_votes(void);
int         config_min_range_votes(void);

// Status email (SMTP). The dongle sends status mails directly through
// the user's own mail account (authenticated submission), so the
// provider relays them — no central mail budget, and SPF/DKIM pass via
// the provider's relay rather than the dongle's IP. Credentials live in
// NVS in plaintext, consistent with the SIP / Fritz!Box passwords.
const char *config_smtp_host(void);
// Raw stored submission port; 0 = "auto" (caller derives 465 for implicit
// TLS / 587 for STARTTLS from config_smtp_security()).
int         config_smtp_port(void);
// "tls" (implicit TLS on connect, default) | "starttls". Clamped: any
// other stored value reads back as "tls".
const char *config_smtp_security(void);
const char *config_smtp_user(void);
const char *config_smtp_pass(void);
// Sender address; falls back to config_smtp_user() when unset.
const char *config_smtp_from(void);
// Recipients of the status mails as stored: one or more addresses separated
// by ';'. Callers hand the raw string to mail_rcpt_parse() rather than
// interpreting it — the web UI stores it verbatim, so it may carry
// surrounding whitespace and empty entries.
const char *config_smtp_to(void);
// Call webhook (webhook.c): up to WEBHOOK_MAX_URLS plain-http URLs in the
// home network, each of which gets one POST per listed call. Separated by
// a space (#843; an older version stored a single URL under the same key,
// which reads as a list of one); "" = off (default). Stored as
// webhook_list_normalize() produced it; read one URL with webhook_list_get().
const char *config_webhook_urls(void);
// Trigger toggles:
//   on_error:  (default off) a daily mail when an ERROR was logged since the
//              last one; also drives the immediate crash mail at boot.
//   on_spam:   (default off) a daily mail when spam calls were caught since
//              the last one.
//   spam_only: (default off) narrows that mail to the calls the dongle
//              blocked (verdict SPAM); off, it lists every new call as before
//              (issue #556).
//   on_update: (default on) a one-shot mail after a firmware update, with a
//              link to the release's changelog.
bool        config_mail_on_error(void);
bool        config_mail_on_spam(void);
bool        config_mail_spam_only(void);
bool        config_mail_on_update(void);

#if PB_CALL_RECORDING
// Record the calls held in dialog mode (call_rec.h, #663). Default off:
// recording a conversation is the user's own responsibility (§201 StGB,
// GDPR), so it takes an explicit opt-in.
bool        config_rec_enabled(void);
// Tell the caller about the recording before it starts (#961): the recording
// notice is played ahead of the dialog, and only what follows is recorded.
// Without a notice on the device the call is not recorded. Default off; no
// effect while config_rec_enabled() is off.
bool        config_rec_notice(void);
#endif

// Version string of the most recent OTA download that did NOT survive
// to the next successful boot, or "" if no such record exists. Set by
// the auto-update task before invoking esp_https_ota; cleared in
// app_main once the running image equals this version (i.e. the
// bootloader did not roll back). Used as a guard against the
// download → brick → rollback → retry-same-bits loop.
const char *config_last_failed_ota(void);

// Persist or clear the "last failed OTA" marker. Pass NULL or "" to
// clear. Writes through to NVS immediately; the in-RAM cache is
// updated on success.
int         config_set_last_failed_ota(const char *version);

// Answer-bot mode (issue #429): "announcement" (default) plays the
// announcement and hangs up; "dialog" holds an interactive conversation with
// the caller from a downloaded clip set (dialog.h), falling back to the
// announcement while no complete set is on the device. In dialog mode the
// user's own uploaded announcement serves only as that fallback. Always one
// of the two literals.
const char *config_ab_mode(void);
bool        config_ab_dialog(void);   // config_ab_mode() is "dialog"
bool        config_ab_mode_valid(const char *mode);

// Dialog speaker (#429): the id of a speaker of the locale's dialog index
// (dialog_manifest.h), "" until the first pick. The sync keeps it while the
// locale has that speaker; empty or missing there, it picks one of the
// locale's speakers at random and persists it (so the fleet does not all
// sound alike). The web UI sets the user's choice; a ui_lang change clears it
// (config_update()), so the next sync picks again. The getter returns "" for
// an unset or corrupt value; _valid() accepts "" and dialog_speaker_valid()
// ids ([a-z][a-z0-9-]{0,15}).
const char *config_dialog_speaker(void);
bool        config_dialog_speaker_valid(const char *id);
// Persists the speaker (the sync's pick). PB_KV_OK on success.
int         config_set_dialog_speaker(const char *id);

// Dialog tuning. The caller's audio counts as silence at or below
// vad_silence_db (dBFS); their turn ends after vad_min_silence_ms of
// continuous silence. comfort_noise_db is the level (dBFS) of the hiss the
// dongle sends under and between its prompts. Each getter clamps to the
// range below and falls back to its default (-35 dBFS, 500 ms, -60 dBFS)
// when unset or out of range; the _valid() functions guard the web POST.
#define CONFIG_VAD_SILENCE_DB_MIN       (-70)
#define CONFIG_VAD_SILENCE_DB_MAX       (-10)
#define CONFIG_VAD_MIN_SILENCE_MS_MIN   200
#define CONFIG_VAD_MIN_SILENCE_MS_MAX   5000
#define CONFIG_COMFORT_NOISE_DB_MIN     (-90)
#define CONFIG_COMFORT_NOISE_DB_MAX     (-30)
int         config_vad_silence_db(void);
int         config_vad_min_silence_ms(void);
int         config_comfort_noise_db(void);
bool        config_vad_silence_db_valid(int db);
bool        config_vad_min_silence_ms_valid(int ms);
bool        config_comfort_noise_db_valid(int db);

// Update the NVS-backed settings atomically. Any field passed as NULL
// or 0 is left untouched. The in-RAM cache is refreshed after NVS
// commit succeeds; on failure the cache is unchanged.
typedef struct {
    const char *sip_host;
    // Uses an explicit has_sip_port flag rather than the 0-sentinel
    // pattern because 0 is a real value here (= "auto": let DNS-SRV /
    // the transport default pick the port). A provider switch must be
    // able to clear a previously pinned port back to auto.
    bool        has_sip_port;
    int         sip_port;
    // Local SIP / RTP bind ports. Explicit has_ flags: 0 is a meaningful
    // value here (= reset to the built-in default).
    bool        has_sip_local_port;
    int         sip_local_port;
    bool        has_rtp_port;
    int         rtp_port;
    // Maximum Wi-Fi transmit power in dBm. 0 means unchanged.
    int         wifi_tx_power_dbm;
    const char *sip_user;
    const char *sip_pass;
    int         sip_expires;        // 0 = keep current
    const char *sip_internal_number;
    const char *sip_transport;
    const char *sip_auth_user;
    const char *sip_outbound;
    const char *sip_realm;
    const char *sip_srtp;
    const char *sip_stun;       // STUN server "host[:port]" ("" disables),
                                // NULL = leave unchanged
    const char *fritzbox_app_user;
    const char *fritzbox_app_pass;
    // Selected phonebook for new contacts: decimal ID and its name.
    // NULL = leave unchanged.
    const char *fritzbox_phonebook;
    const char *fritzbox_phonebook_name;
    // "1" = enable sync, "0" = disable, NULL = leave unchanged.
    const char *sync_enabled;
    // "1" = log known/internal calls, "0" = skip them, NULL = leave
    // unchanged. Default when the key is unset is "log them".
    const char *log_known_calls;
    // "1" = announce and end anonymous calls, "0" = let them ring; NULL
    // = leave unchanged. Default when unset is off.
    const char *anon_announce;
    // "1" = also capture INFO log lines, "0" = only WARN/ERROR. NULL =
    // leave unchanged. Default when unset is "off".
    const char *log_info;
    // "1" = status LED quiet mode (dark when READY), "0" = solid-on when
    // READY. NULL = leave unchanged. Default when unset is "off".
    const char *led_quiet;
    // "1" = display rotated 180°, "0" = normal orientation.
    // NULL = leave unchanged. Default when unset is "off".
    const char *lcd_flip;
#if DISPLAY_PRESENT
    // Backlight timeout, see config_display_dim(). NULL = leave unchanged.
    // Checked by the caller (dm_dim_valid) before storing.
    const char *display_dim;
#endif
    // Status LED spec / display "1"|"0" (board.h); "" = back to the
    // detected default. NULL = leave unchanged. Checked by the caller
    // (board_check_settings) before storing.
    const char *led_hw;
    const char *display;
    // "1" = require "Login with PhoneBlock" before serving the UI,
    // "0" = open access. NULL = leave unchanged. Default when the
    // key is unset is "open access" (setup phase).
    const char *auth_enabled;
    // PhoneBlock user-name pinned as the dongle's "owner" at first
    // activation. Empty string clears the pin (used when disabling
    // the gate); NULL leaves the current value untouched.
    const char *auth_user;
    // Persistent "remember me" cookie value. Empty string clears the
    // pin (logout / disable); NULL leaves the current value untouched.
    const char *auth_persist;
    // CONFIG_AUTH_LEVEL_SETTINGS or "" (everything), see
    // config_auth_settings_only(). NULL = leave unchanged.
    const char *auth_level;
    // "1" = start page read-only without login, "0" = actions allowed.
    // Must be given with auth_level = CONFIG_AUTH_LEVEL_SETTINGS. NULL =
    // leave unchanged.
    const char *auth_readonly;
    // "1" = let the daily self-update task install newer firmware,
    // "0" = freeze on the current build. NULL = leave unchanged.
    // Default when unset is "1" (auto-update on).
    const char *auto_update;
    // OTA update channel: "stable" | "beta". NULL = leave unchanged.
    // The caller is expected to pass only these two literals; any
    // other value is persisted verbatim but read back as "stable" by
    // config_ota_channel().
    const char *ota_channel;
    // "1" = upload core dumps to the PhoneBlock backend after a
    // panic-and-reboot, "0" = erase them locally without sending.
    // NULL = leave unchanged. Default when unset is "1".
    const char *crash_report;
    // "1" = answer Fritz!Box internal *-codes as SPAM (test hook),
    // "0" = treat them like any other caller. NULL = leave unchanged.
    // Default when unset comes from CONFIG_SIP_TEST_FORCE_SPAM_STAR_NUMBERS.
    const char *accept_test_calls;
    // "1" = consult wildcard prefixes in the local blocklist,
    // "0" = exact matches only. NULL = leave unchanged. Default when
    // unset is "1".
    const char *blocklist_wildcards;
    // "1" = keep the local blocklist cache active (daily download + call-
    // time fast path), "0" = disable it. NULL = leave unchanged. Default
    // when unset is "1".
    const char *blocklist_enabled;
    // '|'-separated caller-name patterns (see name_filter.h). Empty string
    // clears the filter; NULL leaves the current value untouched. The caller
    // is expected to have validated the spec with name_filter_parse() —
    // config stores it verbatim.
    const char *spam_names;
    const char *phoneblock_base_url;
    const char *phoneblock_token;
    // Direct-hit SPAM threshold. 0 = leave current value untouched
    // (0 itself is not a meaningful value — would block on no
    // evidence at all).
    int         min_direct_votes;
    // Range-hit SPAM threshold. Uses an explicit has_min_range_votes
    // flag rather than the 0-sentinel pattern because 0 is a real
    // value here (= disable range-blocking).
    bool        has_min_range_votes;
    int         min_range_votes;
    // Status email (SMTP). String fields follow the usual "NULL = leave
    // unchanged" rule — in particular the web UI passes smtp_pass = NULL
    // when the user did not re-enter the password, so a settings save
    // never clears it.
    const char *smtp_host;
    // Explicit has_smtp_port flag: 0 is meaningful here (= "auto", derive
    // the port from the security mode), distinct from "leave unchanged".
    bool        has_smtp_port;
    int         smtp_port;
    const char *smtp_security;   // "tls" | "starttls"
    const char *smtp_user;
    const char *smtp_pass;
    const char *smtp_from;
    const char *smtp_to;
    // CardDAV address book (#765). NULL = leave unchanged; "" for the URL
    // switches the subscription off. The web UI passes carddav_pass = NULL
    // when the user did not re-enter the password. The caller validates the
    // URL (web.c).
    const char *carddav_url;
    const char *carddav_user;
    const char *carddav_pass;
    // "1" = enable, "0" = disable, NULL = leave unchanged. on_error/on_spam
    // default off, on_update defaults on (see config_mail_on_update).
    const char *mail_on_error;
    const char *mail_on_spam;
    const char *mail_spam_only;   // "1"/"0", NULL = unchanged; default off
    const char *mail_on_update;
    // Call webhook URLs as webhook_list_normalize() stores them, "" = off.
    // NULL = leave unchanged. The caller validates them (see web.c).
    const char *webhook_urls;
    // POSIX TZ string for the wall clock. NULL = leave unchanged. The
    // caller is expected to validate it before writing (see web.c).
    const char *timezone;
    // UI / content locale code ("de","en",…). NULL = leave unchanged; a
    // different code also clears dialog_speaker unless that is set too. The
    // caller must pass only a config_lang_code_valid() string (web.c guards
    // the POST); the getter clamps defensively on read.
    const char *ui_lang;
    // Country dial prefix ("+49","+44",…). NULL = leave unchanged. The
    // caller must pass only a config_dial_prefix_valid() string (web.c
    // guards the POST); the getter clamps defensively on read.
    const char *dial_prefix;
    // Host name on the LAN (#714), "" = back to HOSTNAME_DEFAULT. NULL =
    // leave unchanged. The caller passes only a hostname_normalize() result
    // (web.c); the getter clamps defensively on read.
    const char *hostname;
    // Name of the dongle in the account, "" = none. NULL = leave unchanged.
    // Only api.c sets it, to what the server reports.
    const char *device_name;
    // Answer-bot mode: "announcement" | "dialog". NULL = leave unchanged.
    // The caller passes only a config_ab_mode_valid() value (web.c).
    const char *ab_mode;
    // Dialog tuning; 0 = leave unchanged (none of them has 0 in its valid
    // range). The caller passes only values its _valid() check accepts.
    int         vad_silence_db;
    int         vad_min_silence_ms;
    int         comfort_noise_db;
    // Dialog speaker id, "" = pick again. NULL = leave unchanged. The caller
    // passes only a config_dialog_speaker_valid() value (web.c).
    const char *dialog_speaker;
#if PB_CALL_RECORDING
    const char *rec_enabled;      // "1"/"0", NULL = unchanged; default off
    const char *rec_notice;       // "1"/"0", NULL = unchanged; default off
#endif
} config_update_t;

int config_update(const config_update_t *u);

// Erase the entire NVS namespace used by the dongle. Leaves other
// namespaces (WiFi credentials in the `nvs.net80211` namespace, etc.)
// intact. Caller should call esp_restart() afterwards, as the RAM
// cache is *not* refreshed to mirror the erase — a fresh boot
// guarantees a clean state.
int config_erase(void);

// Stable per-device id (UUIDv4 string, 36 chars), minted on first boot
// and persisted in NVS. Survives OTA updates; cleared only by a factory
// reset. Returns a pointer to a static buffer valid for the process
// lifetime (set once in config_load(), never mutated afterwards). Empty
// string only if NVS was unavailable at boot. Used as the SIP
// +sip.instance and embedded in the HTTP User-Agent.
const char *config_device_id(void);
