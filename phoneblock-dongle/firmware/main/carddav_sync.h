// The subscribed CardDAV address book as an additional block list (#765).
//
// Once a day, with the blocklist download (blocklist_sync_run(), which calls
// carddav_sync_run() first), the dongle sends one REPORT addressbook-query
// (RFC 6352, Depth: 1, asking for the TEL property only) to the address book,
// Basic auth with the configured user and password.
//
// The URL the user enters need not be the address book itself: the server's
// root, the account (principal) or the home of the address books work as
// well, as with every CardDAV client. Discovery (RFC 6764, 5397, 6352 7.1)
// walks from it with PROPFIND requests (carddav_props.h): is it an address
// book (resourcetype) — else the user's principal (current-user-principal,
// or the RFC 6764 well-known URL when the URL names nothing) — its
// addressbook-home-set — the address books in there (Depth: 1). One found is
// used; several are offered in the settings to choose from, and nothing is
// fetched until one is chosen; none is a readable error. The result is kept
// in config_carddav_book(), next to the URL as typed. Discovery runs only
// when no address book is stored (after URL or user changed, or a failed
// one) and once when a fetch fails in a way that suggests a wrong URL
// (redirect, 404, 405, 415, 501, an answer that is no multistatus) — never
// on every daily fetch, and at most once per run. Redirects are followed by
// hand (at most 3 per request), only on the same host or from http to https,
// so the credentials never travel elsewhere; an href in an answer
// contributes its path only (carddav_url_resolve()). The
// answer streams through carddav_tel.h into carddav_list.h's writer, which
// sorts it into a regular PBBL binary blocklist: first sorted runs and a temp
// file, renamed over the live list only once the answer was complete. Any failure — connection, HTTP status, an answer cut short or
// not a multistatus at all, the flash — keeps the previous list, records the
// reason for the settings view and logs one WARN.
//
// At call time blocklist_sync_check_ex() consults the list between the
// personal list (whose whitelist wins) and the community list. Blocked calls
// are reported to PhoneBlock like every other; the address book itself is
// never uploaded. An empty URL switches the feature off and removes the file.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "carddav_list.h"
#include "carddav_props.h"

#ifdef ESP_PLATFORM
#define CARDDAV_LIST_PATH "/spiffs/carddav.bin"
#else
#include "platform.h"   // PHONEBLOCK_DATA_DIR
#define CARDDAV_LIST_PATH PHONEBLOCK_DATA_DIR "/carddav.bin"
#endif

// Creates the status mutex and reads the header of a list kept from before
// the reboot. Called by blocklist_sync_init(); no-op on repeated calls.
void carddav_sync_init(void);

// Whether an address book URL is configured.
bool carddav_sync_configured(void);

// The settings changed (web.c, after config_update()). `target_changed`: the
// URL or the user, which point somewhere else — the stored address book and
// the choice go, so the next run discovers anew. A run in progress repeats
// itself once with the new settings.
void carddav_sync_settings_changed(bool target_changed);

// An address book found by the discovery.
typedef struct {
    char url[CARDDAV_HREF_CAP];
    char name[CARDDAV_NAME_CAP];
} carddav_book_t;

// Address books kept for the choice at most; more are counted.
#define CARDDAV_BOOKS_MAX 8

// Calls `fn` for each address book of the last discovery that found more than
// one (under the status lock: `fn` must not call back into this module).
// The list lives in RAM until the next discovery, the settings change or a
// reboot.
void carddav_sync_each_book(void (*fn)(const carddav_book_t *book, void *ctx),
                            void *ctx);

// Stores `url`, one of those address books, as the one to fetch. false when
// it is none of them (the list is gone, e.g. after a reboot).
bool carddav_sync_choose(const char *url);

// Why the last attempt failed, beyond `last_http` and `last_error`.
typedef enum {
    CARDDAV_REASON_NONE = 0,
    CARDDAV_REASON_NO_BOOK,   // the URL leads to no address book
    CARDDAV_REASON_CHOOSE,    // several found, none chosen yet (no failure)
} carddav_reason_t;

// One fetch (on the scheduler task, from blocklist_sync_run()). With no URL
// configured it removes a leftover list instead.
void carddav_sync_run(void);

// Removes the list and forgets the status: the URL was cleared, or the
// configuration is being erased (factory reset).
void carddav_sync_clear(void);

// Whether `digits` is on the list (blocklist_lookup_ex() on its PBBL file,
// ranges always consulted). Only while a URL is configured.
blocklist_verdict_t carddav_sync_check(const char *digits, bool *wildcard);

// What the settings view shows. Only the entry count and `have_list` come
// from flash (the list's PBBL header); the figures of a fetch live in RAM and
// are 0 after a reboot until the next fetch, like the blocklist sync status.
typedef struct {
    bool     have_list;          // a valid list file is on flash
    uint32_t count;              // its entries (exact + prefix section)
    carddav_list_info_t info;    // figures of the last successful fetch
    int64_t  fetched;            // UTC seconds of it, 0 if unknown
    bool     running;            // a fetch is in progress
    bool     ever_ran;           // a fetch was attempted since boot
    bool     last_ok;            // the last attempt succeeded
    int64_t  last_at_us;         // pb_monotonic_us() when it ended
    int      last_http;          // HTTP status of the last attempt, 0 if none
    char     last_error[64];     // why it failed, "" after a success
    uint8_t  reason;             // carddav_reason_t of the last attempt
    uint8_t  book_count;         // address books in the choice (0 or >= 2)
    bool     books_more;         // and more than CARDDAV_BOOKS_MAX were found
} carddav_sync_status_t;

void carddav_sync_snapshot(carddav_sync_status_t *out);
