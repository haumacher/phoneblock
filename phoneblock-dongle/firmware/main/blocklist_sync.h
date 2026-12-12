// Daily download of the binary blocklist files from the server.
//
// Two files are kept on the storage partition (storage.h):
//   /spiffs/community.bin   — community list (shared across users with the
//                             same minVotes; depends only on that setting)
//   /spiffs/personal.bin    — user's personal black/white overrides
//
// The download runs once per day from the shared scheduler task (see
// scheduler.c) and can be triggered on demand from the web UI via
// blocklist_sync_trigger_now(). Each file is streamed to a `.tmp`
// sibling, then atomic-renamed into place — same pattern announcement.c
// uses. A lookup that races with the rename either still sees the old
// file (open during rename) or the new file (open after rename); it
// never sees a half-written one.
//
// The dongle's "wildcards on/off" preference is evaluated locally at
// lookup time, not at sync time. The community file always carries the
// prefix section; the user's setting only decides whether to consult it.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "blocklist_lookup.h"

#ifdef ESP_PLATFORM
#define BLOCKLIST_COMMUNITY_PATH "/spiffs/community.bin"
#define BLOCKLIST_PERSONAL_PATH  "/spiffs/personal.bin"
#else
#include "platform.h"   // PHONEBLOCK_DATA_DIR
#define BLOCKLIST_COMMUNITY_PATH PHONEBLOCK_DATA_DIR "/community.bin"
#define BLOCKLIST_PERSONAL_PATH  PHONEBLOCK_DATA_DIR "/personal.bin"
#endif

// Initialise the sync status mutex and prime the cached file sizes.
// Called once by scheduler_start() before the scheduler task (or any
// web-UI snapshot) can run; no-op on duplicate calls.
void blocklist_sync_init(void);

// Perform one download run: the subscribed CardDAV address book first
// (carddav_sync_run(), whenever a URL is set), then — with the local cache
// on — community + personal. Invoked by the shared scheduler task, never
// inline on a caller's thread. The PhoneBlock lists are skipped silently
// when no PhoneBlock token is configured yet.
//
// The address book goes first because its file has precedence on the
// storage partition (storage.h): if making room for it evicts the community
// list, the community download right after fetches one sized for what is
// left.
void blocklist_sync_run(void);

// Ask the scheduler to run a download as soon as possible. Returns false
// if the scheduler is not running, a run is already in progress, or there
// is nothing to download (local cache off and no address book).
bool blocklist_sync_trigger_now(void);

// Deletes the cached community list to make room for a file that has
// precedence on the shared storage partition (storage.c,
// storage_make_room()). Lookups fall back to the live API until the next
// daily sync downloads a list sized for what is left. Returns false if there
// was no community file.
bool blocklist_sync_evict_community(void);

// Combined verdict of the PhoneBlock lists: the user's personal list first,
// then the community list (no address book; see blocklist_sync_check_ex()).
//
// `community_wildcards` is the user's "Wildcard-Sperren auswerten"
// preference, which is documented as being about ranges *the community*
// reports as spam — so it gates the prefix-section search of the community
// list only. The personal list's prefix section is always consulted: those
// prefixes are rules the user entered themselves on phoneblock.net, and
// opting out of the community's range judgement is not opting out of one's
// own (#516).
//
// Returns BLOCKLIST_UNKNOWN when neither file is available or when the
// query matches no entry. The caller decides the UNKNOWN-vs-LEGIT
// default policy.
blocklist_verdict_t blocklist_sync_check(const char *digits,
                                         bool community_wildcards);

// As blocklist_sync_check(), but in the full lookup order and reporting
// where and how the hit was found, so the caller can label it precisely:
//
//   1. the personal list (black and white entries, its prefixes always on),
//   2. the subscribed CardDAV address book (carddav_sync.h, #765) — black
//      only, so a personal whitelist entry beats it,
//   3. the community list (its prefixes per `community_wildcards`).
//
// `phoneblock_lists` is config_blocklist_enabled(): with the local cache off
// only the address book is consulted — it exists nowhere else, while the
// PhoneBlock lists then come from the live API.
//
//   *wildcard_out → true if the match was a range/prefix entry (vs exact).
//   *source_out   → the list that answered (BL_SRC_NONE on a miss).
// Either out-pointer may be NULL.
blocklist_verdict_t blocklist_sync_check_ex(const char *digits,
                                            bool phoneblock_lists,
                                            bool community_wildcards,
                                            bool *wildcard_out,
                                            blocklist_source_t *source_out);

// Status snapshot for the dashboard.
typedef struct {
    bool    have_community;
    bool    have_personal;
    int     community_size;     // total records (exact + prefix)
    int     personal_size;
    bool    ever_ran;           // at least one attempt since boot
    bool    last_ok;            // last attempt finished without error
    bool    running;            // a sync is in progress
    int64_t last_at_us;         // esp_timer when the last attempt finished
    char    last_error[64];
} blocklist_sync_status_t;

void blocklist_sync_snapshot(blocklist_sync_status_t *out);
