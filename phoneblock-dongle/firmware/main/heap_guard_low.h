#pragma once

// Low-heap warning for the heap sentinel (heap_guard.c), kept free of every
// ESP-IDF dependency so the host test suite can cover it (#770).
//
// A dongle reported min_free_heap = 0.5 KB with ~76 KB free, stable over two
// days: a short spike, not a leak, and /api/status says nothing about its
// cause. So once the low-water mark since boot drops below a threshold, the
// sentinel logs a single warning naming the low-water mark, the current free
// heap, the largest free block and the most recent breadcrumbs with their age.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "strbuf.h"

// The warning fires once the minimum free heap since boot is *below* this many
// bytes (10239 warns, 10240 does not). The one knob to raise temporarily for a
// rig build that should see the warning on a healthy device.
#define HG_LOW_HEAP_BYTES (10u * 1024u)

// One breadcrumb from heap_guard_note(): the label (a string literal, never
// copied) and the esp_timer time it was left at. `what == NULL` is an unused
// slot.
#define HG_NOTES 4
typedef struct {
    const char *what;
    int64_t     at_us;
} hg_note_t;

// The decision: true exactly once — on the first call that sees `min_free`
// below `threshold`; every later call returns false, however much lower the
// minimum goes. `*warned` is the latch, false at boot.
bool hg_low_heap_due(bool *warned, size_t min_free, size_t threshold);

// Append the notes of the ring `notes[HG_NOTES]`, newest first, as
// " label@-<age>ms" each. `next` is the index the next note will be written
// to (a running counter, taken modulo HG_NOTES); `now_us` the current time.
// Unused slots are skipped. Shared by the corruption summary and the low-heap
// warning.
void hg_append_notes(strbuf_t *sb, const hg_note_t notes[HG_NOTES],
                     uint32_t next, int64_t now_us);

// Format the warning into `buf` (capacity `cap`), clipped safely if it does
// not fit. Kept short enough for the web UI's log panel in the usual case.
void hg_low_heap_format(char *buf, int cap, size_t min_free, size_t free_now,
                        size_t largest, const hg_note_t notes[HG_NOTES],
                        uint32_t next, int64_t now_us);
