#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "fb_contact.h"
#include "sip_client_pick.h"

// TR-064 auto-provisioning: the dongle uses the Fritz!Box's SOAP API
// on port 49000 (plain HTTP, LAN-only) to create a fresh IP-phone
// entry for itself. This replaces the manual "Telefoniegeräte → Neues
// Gerät einrichten" clicking-around in the Fritz!Box admin UI.
//
// Reference implementation: ~/git/fritz_tr064 (Dart).
// Spec: https://avm.de/service/schnittstellen/ → TR-064_VoIP.pdf.

// Sentinel values for tr064_sip_result_t::error_code when the failure
// did not produce a UPnPError SOAP fault. Real AVM codes are positive
// (402, 820, 866, …), so negative sentinels do not collide.
#define TR064_ERR_TRANSPORT  (-1)   // DNS, TCP, TLS, timeout — box not reached
#define TR064_ERR_HTTP       (-2)   // HTTP status != 200 without UPnPError body
#define TR064_ERR_AUTH       (-3)   // HTTP 503 + faultstring "Unauthenticated"
#define TR064_ERR_PARSE      (-4)   // unexpected/malformed response body
#define TR064_ERR_APP_ACCESS (-5)   // TR-064 "Zugriff für Apps" is off
#define TR064_ERR_CONFLICT   (-6)   // other PhoneBlock entries, user must choose (#708)
#define TR064_ERR_REFUSED    (-7)   // on_conflict refused / client list unusable

typedef struct {
    char sip_user[32];
    char sip_pass[48];
    char internal_number[16];
    // Filled in on failure: the Fritz!Box's own errorCode + Description
    // extracted from the UPnPError SOAP fault (positive AVM codes), or
    // one of the TR064_ERR_* sentinels above with a human-readable
    // diagnostic in error_message.
    int  error_code;         // 0 on success
    char error_message[128];
} tr064_sip_result_t;

// Create or overwrite the dongle's SIP client on the Fritz!Box and return
// the generated credentials. The caller typically hands these to
// config_update() so the SIP REGISTER loop picks them up.
//
// Flow internally:
//   1. InitChallenge on X_VoIP → receive nonce + realm from a 503 fault.
//   2. Compute MD5(MD5(user:realm:pass):nonce).
//   3. ClientAuth + X_AVM-DE_GetNumberOfClients and X_AVM-DE_GetClient3
//      per index → the box's SIP clients (username, name, internal number).
//   4. sip_pick_decide() (sip_client_pick.h) picks the entry: the dongle's
//      own one from an earlier setup (stored SIP user + same host), a new
//      "phoneblock-dongle", or — when other PhoneBlock entries exist —
//      what `on_conflict` says ("add" / "replace:<username>").
//   5. ClientAuth + X_AVM-DE_SetClient4 at that index with the picked
//      username and a random password → returns the internal extension
//      number assigned by the box.
//
// `host` may be an IP or hostname ("fritz.box", "192.168.178.1").
// `port` is 49000 for all current Fritz!Boxen.
// `phone_name` is the display name of a new first device (further ones
// get " <n>"); an overwritten entry keeps the name the box shows.
// `on_conflict` is the user's answer to a conflict, NULL/"" before one.
// `token_2fa` is an optional <avm:token>-header value obtained from
// tr064_auth_start + tr064_auth_poll once the user completed the
// second factor. Pass NULL for the initial attempt; on 2FA-enforced
// boxes this fails with out->error_code == 866 and the caller then
// drives the 2FA handshake and retries with the received token (and
// the same on_conflict). Steps 3–4 only read, so a conflict is reported
// before the box asks for the second factor.
// `pick` (caller-owned, ~2.6 KB — keep it off small stacks) receives the
// decision; with out->error_code == TR064_ERR_CONFLICT it lists the
// PhoneBlock entries and the "add" identity to offer the user.
//
// Returns 0 on success and fills `out`. On failure out->error_code
// and out->error_message carry the Fritz!Box's UPnPError details, or
// TR064_ERR_CONFLICT / TR064_ERR_REFUSED (nothing was written).
int tr064_provision_sip_client(
    const char *host,
    int         port,
    const char *admin_user,
    const char *admin_pass,
    const char *phone_name,
    const char *on_conflict,
    const char *token_2fa,
    tr064_sip_result_t *out,
    sip_pick_t *pick);

// Return the Fritz!Box's default login username — the account whose
// password the web login form would accept by itself (matches the
// "last logged-in user" logic the AVM UI uses). Lets the dongle's
// setup wizard make the user-name input optional: the user only has
// to type their password.
//
// On success writes the username into `out` and returns 0.
// On failure writes the AVM UPnPError (or one of the TR064_ERR_*
// sentinels) into `*out_err_code` / `out_err_msg`, returns nonzero.
int tr064_get_default_username(
    const char *host, int port,
    const char *admin_user, const char *admin_pass,
    char *out, size_t cap,
    int *out_err_code,
    char *out_err_msg, size_t err_msg_cap);

// Register a dedicated Fritz!Box "app" instance for the dongle via
// X_AVM-DE_AppSetup:RegisterApp. Only Phone rights (read-write),
// no internet access. Used so the later sync task can talk TR-064
// without us having to keep the admin password around.
//
// On success writes the generated username + password (buffers owned
// by caller) and returns ESP_OK. On failure, *out_err_code /
// out_err_msg are populated with the same sentinel/AVM-code scheme
// as tr064_provision_sip_client.
//
// `token_2fa` is the <avm:token> from the 2FA handshake when the
// admin user requires it (pass NULL otherwise). The same token
// that was used for SetClient4 is valid for RegisterApp within the
// same session.
int tr064_register_dongle_app(
    const char *host, int port,
    const char *admin_user, const char *admin_pass,
    const char *token_2fa,
    char *out_user, size_t user_cap,
    char *out_pass, size_t pass_cap,
    int  *out_err_code,
    char *out_err_msg, size_t err_msg_cap);

// Call-barring phonebook ("Rufsperre") helpers
// --------------------------------------------
//
// The Fritz!Box exposes its call-barring list as a dedicated phone
// book. Both actions live under X_AVM-DE_OnTel and only require the
// Phone right — the dongle's app credentials are sufficient, the
// admin password is not needed.

// Fetch the signed URL of an XML document listing all call-barring
// entries. The caller then does a plain HTTP GET on that URL.
int tr064_call_barring_list_url(
    const char *host, int port,
    const char *user, const char *pass,
    char *out_url, size_t url_cap,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

// Remove a specific call-barring entry by its UniqueID (as returned
// inside a <contact><uniqueid>…</uniqueid></contact> block).
int tr064_call_barring_delete(
    const char *host, int port,
    const char *user, const char *pass,
    const char *uid,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

// Phonebook helpers ("Telefonbuch")
// ---------------------------------
//
// Same service and right as the call-barring helpers above: the dongle's
// app credentials suffice, the admin password is not needed.
//
// Used for the personal allowlist: a caller the box could not
// resolve shows up nameless in the call list, and one click writes them
// into a Fritz!Box phonebook. From then on the box announces the name, the
// dongle's is_known_contact() short-circuit skips the API check, and with
// "log known calls" off the entry stops appearing in the list at all.

// Upper bound on phonebooks we enumerate. A box's own limit is far lower
// (a handful), so this only bounds our buffers.
#define TR064_MAX_PHONEBOOKS 8
#define TR064_PB_NAME_CAP    64

typedef struct {
    int  id;                        // NewPhonebookID, as used for writes
    char name[TR064_PB_NAME_CAP];   // "Telefonbuch", "PhoneBlock", …
    // Whether a new entry may be written here. False for a phonebook that
    // mirrors an online address book (CardDAV, Google): the box rejects
    // SetPhonebookEntryUID on those with UPnPError 713, verified against a
    // 7.6x box for a Google-synced book and for PhoneBlock's own CardDAV
    // blocklist. Determined by matching the phonebook's name against the
    // names of the configured online address books — NewPhonebookExtraID
    // is empty on all books and carries no such link.
    bool writable;
} tr064_phonebook_t;

// Enumerate the box's phonebooks with their write eligibility.
//
// Costs 2 + P + N SOAP calls (P phonebooks, N online address books), so
// it belongs on an explicit user action, not a poll. Writes at most `max`
// entries and reports how many in `*out_count`.
//
// A phonebook whose name could not be read is reported with an empty name
// and writable == false: without the name the online-address-book
// comparison cannot be made, and offering it anyway could put an
// allowlist entry into the blocklist phonebook.
int tr064_phonebook_list(
    const char *host, int port,
    const char *user, const char *pass,
    tr064_phonebook_t *out, int max, int *out_count,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

// Read just the name of one phonebook (a single GetPhonebook call).
//
// Needed because a NewPhonebookID is *positional*, not a stable handle:
// creating a phonebook shifts the IDs of all later ones (verified on a
// 7.6x box — adding a local book moved the CardDAV books from 1,2,3 to
// 2,3,4). A stored ID can therefore come to denote a different phonebook
// than the one the user chose, so a write verifies the name it expects
// before trusting the ID.
int tr064_phonebook_name(
    const char *host, int port,
    const char *user, const char *pass,
    int phonebook_id, char *out, size_t cap,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

// Create one contact in phonebook `phonebook_id` via
// SetPhonebookEntryUID and return the UniqueID the box assigned.
//
// `name`, `number`, `type` and `vip` are validated and assembled by
// tr064_build_contact_arg(); invalid input fails with
// ESP_ERR_INVALID_ARG before anything is sent.
//
// Writing to a synced phonebook fails with *out_err_code == 713
// (SpecifiedArrayIndexInvalid) — the caller should surface that as "this
// phonebook cannot be written to" rather than as a generic SOAP error.
int tr064_phonebook_add(
    const char *host, int port,
    const char *user, const char *pass,
    int phonebook_id,
    const char *name, const char *number, const char *type, bool vip,
    char *out_uid, size_t uid_cap,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

// Find contacts of phonebook `phonebook_id` whose name contains `query`
// (fb_contact.h): `on_match` gets the UniqueID and name of the first
// FB_CONTACT_MAX_MATCHES, `*out_more` tells whether there are others.
//
// The box has no search, so this downloads the phonebook and reads it as a
// stream: one GetPhonebook call plus the download, with a fixed ~1 KB of RAM.
// Matches may have been reported before a download fails, so the caller must
// drop them on an error.
int tr064_phonebook_search(
    const char *host, int port,
    const char *user, const char *pass,
    int phonebook_id, const char *query,
    fb_contact_match_fn on_match, void *ctx, bool *out_more,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

typedef enum {
    TR064_CONTACT_OK = 0,
    TR064_CONTACT_HAS_NUMBER,   // nothing written: the number is there already
    TR064_CONTACT_GONE,         // no contact with this UniqueID (any more)
    TR064_CONTACT_TOO_LARGE,    // nothing written: the entry exceeds our buffer
    TR064_CONTACT_READ_ONLY,    // the phonebook is synced (UPnPError 713)
    TR064_CONTACT_FAILED,       // anything else, see the out_err_* values
} tr064_contact_result_t;

// Add `number` to the existing contact `uid` of phonebook `phonebook_id`:
// GetPhonebookEntryUID, insert the number (fb_contact_add_number()),
// SetPhonebookEntryUID. Everything else in the entry goes back as the box
// sent it, and an entry that did not arrive whole is never written.
//
// `dial_prefix` (config_dial_prefix()) serves the comparison with the numbers
// already there. `out_name` receives the contact's name, also for
// TR064_CONTACT_HAS_NUMBER.
tr064_contact_result_t tr064_phonebook_add_number(
    const char *host, int port,
    const char *user, const char *pass,
    int phonebook_id, const char *uid,
    const char *number, const char *type, const char *dial_prefix,
    char *out_name, size_t name_cap,
    int *out_err_code, char *out_err_msg, size_t err_msg_cap);

// Two-factor-authentication helpers
// ---------------------------------

// Start a 2FA session against X_AVM-DE_Auth:SetConfig(NewAction=start).
// The Fritz!Box returns a token to carry in the <avm:token> SOAP header
// of subsequent 2FA-protected actions, its current state (typically
// "waitingforauth") and a comma-separated list of usable methods
// ("button", "dtmf;<seq>", "googleauth"). See X_AVM-DE_Auth SCPD.
int tr064_auth_start(
    const char *host, int port,
    const char *admin_user, const char *admin_pass,
    char *out_token,   size_t token_cap,
    char *out_state,   size_t state_cap,
    char *out_methods, size_t methods_cap);

// Poll the current 2FA state via X_AVM-DE_Auth:GetState.
//   "waitingforauth"   — user hasn't confirmed yet
//   "authenticated"    — good to go, retry the original action
//   "stopped"          — user cancelled
//   "blocked"          — too many tries
//
// `token_2fa` must be the token returned by tr064_auth_start — per the
// TR-064 Authentication spec (§6.4), GetState requires the token in the
// `<avm:token>` SOAP header to identify the running 2FA context.
int tr064_auth_get_state(
    const char *host, int port,
    const char *admin_user, const char *admin_pass,
    const char *token_2fa,
    char *out_state, size_t state_cap);
