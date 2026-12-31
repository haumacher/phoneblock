#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "call_rec_cfg.h"   // PB_CALL_RECORDING

// Voice announcements served as single G.711 A-law streams (8 kHz, mono,
// no header). The spam and anonymous slots, and the recording notice where
// calls can be recorded, resolve independently:
//   1. a custom recording, else
//   2. the localized file downloaded from the CDN for the active ui_lang, else
//   3. no audio. Anonymous calls are only answered when their slot has audio,
//      and calls to be announced as recorded are only recorded when theirs has.
//
// Lifecycle:
//   - announcement_init() must be called once during boot. It mounts
//     the storage partition (storage_mount(); formatting it on first boot).
//   - announcement_open()/read()/close() stream the spam announcement
//     (announcement_anon_open() selects the separate anonymous slot)
//     sequentially. The file is read straight from flash, never
//     loaded into a single heap block (the device has no PSRAM, so a
//     ~240 KB contiguous malloc fails once the heap is fragmented).
//   - announcement_write_*() replaces the spam slot's custom file;
//     announcement_anon_write_*() replaces the anonymous slot.
//   - announcement_reset() deletes the spam file; the next open()
//     falls back to the localized download, or to silence.

#define ANNOUNCEMENT_MAX_BYTES (240 * 1024)   // ~30 s at 8 kB/s A-law
#define ANNOUNCEMENT_ANON_MAX_BYTES (120 * 1024) // ~15 s at 8 kB/s A-law
#if PB_CALL_RECORDING
#define ANNOUNCEMENT_REC_MAX_BYTES (120 * 1024)  // ~15 s at 8 kB/s A-law
#endif

int         announcement_init(void);

// A handle for streaming the active announcement frame-by-frame.
// Either an in-memory source (the embedded default, mapped from flash)
// or an open file (a custom announcement). Treat as opaque:
// fill it with announcement_open(), drain it with announcement_read(),
// release it with announcement_close().
typedef struct {
    FILE          *file;   // non-NULL → read sequentially via fread
    const uint8_t *mem;    // non-NULL → read directly from flash RODATA
    size_t         pos;    // read cursor for the mem source
    size_t         len;    // total announcement length in bytes
} announcement_src_t;

// Open the active announcement for sequential streaming and fill *src.
// Returns 0 with an open source, or with src->len == 0 when no usable file
// exists or opening the selected file failed. A custom file that cannot be
// opened does not fall back to the localized download.
// The caller MUST release the handle with announcement_close().
int         announcement_open(announcement_src_t *src);

// Anonymous-caller announcement, independent from the spam-call slot.
int         announcement_anon_open(announcement_src_t *src);
bool        announcement_anon_available(void);

// Build the path of the downloaded announcement for a locale:
// "/spiffs/announcement-<lang>.alaw". lang must be a config_lang_code_valid()
// code. Shared by announcement_open() and i18n_sync.c so the naming
// convention lives in one place. Size `out` with PB_DATA_PATH_CAP
// (platform.h); false (`out` not to be used) if the path does not fit.
bool        announcement_localized_path(char *out, size_t cap, const char *lang);
bool        announcement_anon_localized_path(char *out, size_t cap,
                                             const char *lang);

// Read up to max bytes sequentially from src into out. Returns the
// number of bytes produced (0 at end-of-stream or on read error).
size_t      announcement_read(announcement_src_t *src, uint8_t *out, size_t max);

// Release any resources held by src (closes the file, if any).
// Safe to call on an already-closed or all-memory source.
void        announcement_close(announcement_src_t *src);

// Streaming write API — lets the web handler spool the upload
// directly from HTTP into flash without a 240 KB heap buffer.
//
//   announcement_write_begin(total) → truncates the live file in place
//   announcement_write_append(...)  → append a received chunk
//   announcement_write_commit()     → verify the byte count
//   announcement_write_abort()      → drop the partial file on error
//
// The write goes straight into the live file (no temp + rename), so the
// partition never needs room for two copies. The trade-off is that an
// interrupted write leaves no custom announcement until the user re-uploads
// (see write_begin). write_begin also drops the localized announcement — a
// recording supersedes it and i18n_sync.c does not keep both on the shared
// partition — and a failed write or a reset asks i18n_sync to fetch it
// again.
//
// Only one write session at a time. Not thread-safe — call from a
// single request handler.
int         announcement_write_begin(size_t total_bytes);
int         announcement_write_append(const uint8_t *buf, size_t len);
int         announcement_write_commit(void);
void        announcement_write_abort(void);

// Discard any user-provided announcement; the next open() returns the
// localized download, or no audio until one is available.
int         announcement_reset(void);

int         announcement_anon_write_begin(size_t total_bytes);
int         announcement_anon_write_append(const uint8_t *buf, size_t len);
int         announcement_anon_write_commit(void);
void        announcement_anon_write_abort(void);
int         announcement_anon_reset(void);
bool        announcement_anon_is_custom(void);
const char *announcement_anon_source(void);
size_t      announcement_anon_length(void);
// Remove the downloaded anonymous announcement when the feature is disabled.
void        announcement_anon_remove_localized(void);

// True if a user-uploaded custom announcement is present. For the
// dashboard (distinguishes a hand-uploaded file from a localized download).
bool        announcement_is_custom(void);

// Which announcement open() would serve right now, for the dashboard:
//   "custom"    — user-uploaded file
//   "localized" — CDN download for the active ui_lang
//   "none"      — nothing; answered calls are silent
const char *announcement_source(void);

// Byte length of the announcement open() would serve, or 0 when none is
// available. The dashboard reports it alongside announcement_source().
size_t      announcement_length(void);

#if PB_CALL_RECORDING
// The recording notice (#961): played before a dialog that is recorded, if
// config_rec_notice() is on. Its own slot, "announcement-rec.alaw" and
// "announcement-rec-<lang>.alaw"; the functions are those of the
// suppressed-number slot above. It exists in dialog mode, too.
int         announcement_rec_open(announcement_src_t *src);
// Whether there is a complete notice to play (not while one is uploaded).
bool        announcement_rec_available(void);
bool        announcement_rec_localized_path(char *out, size_t cap,
                                            const char *lang);
int         announcement_rec_write_begin(size_t total_bytes);
int         announcement_rec_write_append(const uint8_t *buf, size_t len);
int         announcement_rec_write_commit(void);
void        announcement_rec_write_abort(void);
int         announcement_rec_reset(void);
bool        announcement_rec_is_custom(void);
const char *announcement_rec_source(void);
size_t      announcement_rec_length(void);
#endif
