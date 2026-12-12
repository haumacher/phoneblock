// The subscribed CardDAV address book as a local block list (#765): turning a
// TEL value into a list entry and writing those entries as a binary
// blocklist file. Pure stdio, no ESP-IDF — host-tested
// (test/test_carddav_list.c). The download lives in carddav_sync.c.
//
// The file is a regular PBBL binary blocklist (blocklist_lookup.h, the
// format of phoneblock-shared's BlocklistBinaryFormat.java): the 16-byte
// header, the exact section, then the prefix section, each sorted
// unsigned-ascending, every record black. A range ("…*") goes into the prefix
// section with its length bit set in the header bitmap, exactly as the server
// encodes a wildcard. The call-time lookup is blocklist_open() /
// blocklist_lookup_ex() like for the other two lists.
//
// Sorting without the RAM for 8000 entries, once per fetch: the writer
// collects records in a buffer of CARDDAV_RUN_RECORDS (4 KB, on the heap).
// When it is full it is sorted and deduplicated; if it is still at least half
// full it goes to a run file as one sorted run (all runs in one file, their
// offsets kept in the writer), otherwise collecting continues. At the end the
// runs are merged k-way — the same buffer split into one read buffer per run
// — into the PBBL file, duplicates across runs dropped. A list that fits the
// buffer is written straight from it, without a run file.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "blocklist_lookup.h"

// Entries stored at most ("rund 8.000 Einträge, 64 KB"); numbers beyond are
// counted in `dropped` and reported as truncated.
#define CARDDAV_LIST_MAX          8000
#define CARDDAV_LIST_FILE_MAX \
    (BLOCKLIST_HEADER_SIZE + CARDDAV_LIST_MAX * BLOCKLIST_RECORD_SIZE)

// Records collected in RAM before a sorted run is written: 4 KB.
#define CARDDAV_RUN_RECORDS       512
// A full buffer is written as a run only while at least this many records
// remain after deduplication, so every run but the last holds at least this
// many records and there are at most CARDDAV_RUNS_MAX of them.
#define CARDDAV_RUN_MIN           (CARDDAV_RUN_RECORDS / 2)
#define CARDDAV_RUNS_MAX          (CARDDAV_LIST_MAX / CARDDAV_RUN_MIN + 2)

// Flash a fetch needs next to the old list at its peak: the run file and
// the new list, both at most the limit.
#define CARDDAV_FETCH_ROOM \
    (CARDDAV_LIST_MAX * BLOCKLIST_RECORD_SIZE + CARDDAV_LIST_FILE_MAX)

// Turns a TEL value (as carddav_tel.h reports it) into a record: the PBBL
// record (key in bits 63..8, bit 0 black) with the length of a range in bits
// 7..4 (0 for an exact number; the writer moves it into the header bitmap).
// Accepted: an optional "tel:" prefix, URI parameters after ';' (dropped),
// the visual separators blank, '-', '.', '/', '(' and ')', a "(0)" after the
// country code ("+49 (0)30 …"), and a trailing '*' for a range. The number
// itself is normalized by phone_normalise() (phone_norm.h) with
// `dial_prefix`, the line's country: "+…" and "<intl>…" as they are,
// "<trunk>…" with the country added, a bare number only in a country without
// trunk prefix. Returns false — the value is skipped and counted — for
// anything else: a letter, a '*' elsewhere, no digit, more than
// BLOCKLIST_MAX_DIGITS digits.
bool carddav_list_entry(const char *tel, const char *dial_prefix,
                        uint64_t *record);

typedef struct {
    uint32_t count;     // unique entries written (carddav_list_finish())
    uint32_t seen;      // numbers converted, duplicates included
    uint32_t skipped;   // TEL values that were no number
    uint32_t too_long;  // TEL values longer than the extractor keeps
    uint32_t dropped;   // numbers beyond CARDDAV_LIST_MAX, not stored
} carddav_list_info_t;

typedef struct {
    const char *run_path;            // the run file (caller keeps the string)
    uint64_t   *buf;                 // CARDDAV_RUN_RECORDS records, heap
    unsigned    buf_len;
    bool        buf_sorted;          // sorted and deduplicated since the last add
    FILE       *runs;                // the run file, open once a run exists
    unsigned    nruns;
    uint32_t    run_off[CARDDAV_RUNS_MAX];   // first record of each run
    uint16_t    run_len[CARDDAV_RUNS_MAX];   // its records
    uint32_t    written;             // records in runs
    carddav_list_info_t info;
    int         err;                 // errno of the first failure, 0 if none
} carddav_list_writer_t;

// Starts collecting; `run_path` is where runs go if needed (removed now,
// and again by finish/abort). False (w->err = ENOMEM) without the buffer.
bool carddav_list_begin(carddav_list_writer_t *w, const char *run_path);

// Adds one TEL value: collected if it converts and the list is not full,
// counted otherwise. No-op after an error.
void carddav_list_add(carddav_list_writer_t *w, const char *tel,
                      const char *dial_prefix);

// Writes the PBBL file to `out_path` (merging the runs), records `too_long`,
// removes the run file and frees the buffer. False (w->err set, `out_path`
// removed) on any failure; w->info.count is the number of entries written.
bool carddav_list_finish(carddav_list_writer_t *w, const char *out_path,
                         uint32_t too_long);

// Gives up: removes the run file and frees the buffer. Safe after finish.
void carddav_list_abort(carddav_list_writer_t *w);

// Whether `url` can be stored as the address book URL: empty (= off), or
// "http://" / "https://" (any case) followed by a host, shorter than `cap`,
// without blanks or control characters. Plain http is meant for servers in
// the home network; self-signed certificates are not supported.
bool carddav_url_valid(const char *url, size_t cap);
