// The subscribed CardDAV address book as an additional block list (#765).
//
// Once a day, with the blocklist download (blocklist_sync_run(), which calls
// carddav_sync_run() first), the dongle sends one REPORT addressbook-query
// (RFC 6352, Depth: 1, asking for the TEL property only) to the configured
// address book URL, Basic auth with the configured user and password. The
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
} carddav_sync_status_t;

void carddav_sync_snapshot(carddav_sync_status_t *out);
