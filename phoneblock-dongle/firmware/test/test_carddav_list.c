// Host tests for main/carddav_list.{c,h} (#765): TEL value → entry in
// several countries, and the run/merge writer of the PBBL file: 0, 1, 512,
// 513, 8000 and more entries, duplicates within and across runs, ranges of
// several lengths among exact entries, descending and shuffled input, an
// abort mid-stream — each file checked byte by byte (header, sorted sections)
// and through blocklist_open()/blocklist_lookup_ex(). Plus the time to build
// an 8000-entry list. All numbers are fictitious.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "carddav_list.h"
#include "carddav_tel.h"

static int g_tests, g_failures;

#define REQUIRE_OK(cond) do {                                          \
    if (!(cond)) {                                                     \
        fprintf(stderr, "FATAL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(2);                                                       \
    }                                                                  \
} while (0)

#define CHECK(cond, ...) do {                                  \
    g_tests++;                                                 \
    if (!(cond)) {                                             \
        g_failures++;                                          \
        fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);   \
        fprintf(stderr, __VA_ARGS__);                          \
        fprintf(stderr, "\n");                                 \
    }                                                          \
} while (0)

static char g_path[64];

// The record a TEL value should give: key of `digits`, range length `len`.
static uint64_t rec(const char *digits, unsigned len)
{
    return (blocklist_key(digits) << 8) | ((uint64_t)len << 4) | 1u;
}

static void entry_ok(const char *tel, const char *prefix, const char *digits,
                     unsigned len)
{
    uint64_t r = 0;
    bool ok = carddav_list_entry(tel, prefix, &r);
    CHECK(ok && r == rec(digits, len), "'%s' (%s) → %s/%u: ok=%d", tel, prefix,
          digits, len, ok);
}

static void entry_skip(const char *tel, const char *prefix)
{
    uint64_t r = 0;
    CHECK(!carddav_list_entry(tel, prefix, &r), "'%s' (%s) must be skipped", tel, prefix);
}

static void test_entries(void)
{
    // International form, with every separator and URI form.
    entry_ok("+493011000", "+49", "493011000", 0);
    entry_ok("+49 170 1234567", "+49", "491701234567", 0);
    entry_ok("+49-30-1234570", "+49", "49301234570", 0);
    entry_ok("tel:+49-30-1234571;ext=12", "+49", "49301234571", 0);
    entry_ok("TEL:+49.30.1234576", "+49", "49301234576", 0);
    entry_ok("+49 (0)30 1234569", "+49", "49301234569", 0);
    entry_ok("+49 (30) 1234577", "+49", "49301234577", 0);
    entry_ok("0049 30 1234578", "+49", "49301234578", 0);
    // National form takes the configured country, whichever it is.
    entry_ok("030 1234567", "+49", "49301234567", 0);
    entry_ok("(030) 123 45 67", "+49", "49301234567", 0);
    entry_ok("01 23 45 67 89", "+33", "33123456789", 0);        // France: trunk 0
    entry_ok("06 1234 5678", "+39", "390612345678", 0);         // Italy: 0 kept
    entry_ok("1 (212) 555-0100", "+1", "12125550100", 0);       // NANP: trunk 1
    entry_ok("011 49 30 1234567", "+1", "49301234567", 0);      // NANP: intl 011
    entry_ok("8 495 123-45-67", "+7", "74951234567", 0);        // Russia: trunk 8
    entry_ok("0043 1 1234567", "+43", "4311234567", 0);
    // Ranges: the same key as the prefix's digits, length in the record.
    entry_ok("+4930888*", "+49", "4930888", 7);
    entry_ok("030 888*", "+49", "4930888", 7);
    entry_ok("tel:+4930888*", "+49", "4930888", 7);
    entry_ok("+44 20 7946*", "+44", "44207946", 8);
    // Skipped: ambiguous, malformed, empty, too long.
    entry_skip("30123456", "+49");                  // bare, country with trunk 0
    entry_skip("110", "+49");
    entry_skip("", "+49");
    entry_skip("tel:", "+49");
    entry_skip("+49 30 CALL-NOW", "+49");
    entry_skip("+49*30", "+49");                    // '*' not at the end
    entry_skip("**610", "+49");                     // Fritz!Box internal
    entry_skip("*", "+49");
    entry_skip("0*", "+49");
    entry_skip("+4930123456789012", "+49");         // 16 digits
    entry_skip("+49 30\xC2\xA0" "1234573", "+49");  // non-ASCII blank
    entry_skip("030 1234567", "");                  // no country set
}

// --- The run/merge writer ----------------------------------------------------

static char g_runs[80];

static bool exists(const char *path)
{
    return access(path, F_OK) == 0;
}

static uint64_t get_u64(const uint8_t *p)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

// Checks the file at g_path directly against the PBBL format: header, both
// sections strictly ascending (sorted, no duplicates), every record black
// with no other bit set, the bitmap exactly `lengths`. Returns the entry count.
static long check_pbbl(uint32_t want_exact, uint32_t want_prefix, uint16_t lengths)
{
    FILE *f = fopen(g_path, "rb");
    if (!f) { CHECK(false, "list file missing"); return -1; }
    uint8_t h[16];
    bool ok = fread(h, 1, 16, f) == 16;
    uint32_t magic = (uint32_t)get_u64(h) & 0xffffffffu;
    unsigned version = h[4] | (h[5] << 8);
    unsigned bitmap = h[6] | (h[7] << 8);
    uint32_t exact = h[8] | (h[9] << 8) | ((uint32_t)h[10] << 16) | ((uint32_t)h[11] << 24);
    uint32_t prefix = h[12] | (h[13] << 8) | ((uint32_t)h[14] << 16) | ((uint32_t)h[15] << 24);
    CHECK(ok && magic == BLOCKLIST_MAGIC && version == BLOCKLIST_VERSION,
          "PBBL header (magic %08x version %u)", magic, version);
    CHECK(exact == want_exact && prefix == want_prefix && bitmap == lengths,
          "counts %u/%u (want %u/%u), bitmap %04x (want %04x)", exact, prefix,
          want_exact, want_prefix, bitmap, lengths);
    int unsorted = 0, bad_bits = 0;
    for (int section = 0; section < 2; section++) {
        uint32_t n = section ? prefix : exact;
        uint64_t last = 0;
        for (uint32_t i = 0; i < n; i++) {
            uint8_t b[8];
            if (fread(b, 1, 8, f) != 8) { unsorted++; break; }
            uint64_t r = get_u64(b);
            if ((r & 0xff) != 1) bad_bits++;
            if (i > 0 && r <= last) unsorted++;
            last = r;
        }
    }
    uint8_t extra;
    CHECK(fread(&extra, 1, 1, f) == 0, "nothing after the sections");
    fclose(f);
    CHECK(unsorted == 0 && bad_bits == 0, "sections strictly ascending (%d), records black (%d)",
          unsorted, bad_bits);
    blocklist_t *bl = blocklist_open(g_path);
    CHECK(bl != NULL && blocklist_size(bl) == (int)(exact + prefix), "blocklist_open accepts it");
    blocklist_close(bl);
    return (long)exact + prefix;
}

static blocklist_verdict_t look(const char *digits, bool *wildcard)
{
    blocklist_t *bl = blocklist_open(g_path);
    blocklist_verdict_t v = blocklist_lookup_ex(bl, digits, true, wildcard);
    blocklist_close(bl);
    return v;
}

static bool write_list(const char *const *tels, carddav_list_writer_t *w)
{
    REQUIRE_OK(carddav_list_begin(w, g_runs));
    for (int i = 0; tels[i]; i++) carddav_list_add(w, tels[i], "+49");
    return carddav_list_finish(w, g_path, 3);
}

// n numbers "+4930<i, 7 digits>", in the order `order` gives.
static uint32_t s_lcg = 12345;
static unsigned rnd(unsigned n) { s_lcg = s_lcg * 1103515245u + 12345u; return (s_lcg >> 8) % n; }

static unsigned *permutation(unsigned n, int kind)
{
    unsigned *p = malloc(n * sizeof(*p));
    for (unsigned i = 0; i < n; i++) p[i] = kind == 1 ? n - 1 - i : i;   // 1: descending
    if (kind == 2) {                                                     // 2: shuffled
        for (unsigned i = n - 1; i > 0; i--) {
            unsigned j = rnd(i + 1), t = p[i];
            p[i] = p[j];
            p[j] = t;
        }
    }
    return p;
}

static bool write_numbers(unsigned n, int kind, carddav_list_writer_t *w, bool *had_runs)
{
    unsigned *p = permutation(n, kind);
    REQUIRE_OK(carddav_list_begin(w, g_runs));
    char tel[24];
    *had_runs = false;
    for (unsigned i = 0; i < n; i++) {
        snprintf(tel, sizeof(tel), "+4930%07u", p[i]);
        carddav_list_add(w, tel, "+49");
        if (exists(g_runs)) *had_runs = true;
    }
    free(p);
    return carddav_list_finish(w, g_path, 0);
}

static void test_sizes(void)
{
    static const struct { unsigned n; int kind; bool runs; } cases[] = {
        { 0, 0, false }, { 1, 0, false }, { 511, 2, false },
        { CARDDAV_RUN_RECORDS, 1, true }, { CARDDAV_RUN_RECORDS + 1, 2, true },
        { 3000, 1, true }, { CARDDAV_LIST_MAX, 2, true },
        { CARDDAV_LIST_MAX + 1, 2, true }, { CARDDAV_LIST_MAX + 250, 0, true },
    };
    for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        unsigned n = cases[c].n;
        unsigned want = n > CARDDAV_LIST_MAX ? CARDDAV_LIST_MAX : n;
        carddav_list_writer_t w;
        bool had_runs;
        bool ok = write_numbers(n, cases[c].kind, &w, &had_runs);
        CHECK(ok && w.info.count == want && w.info.seen == n
              && w.info.dropped == n - want && had_runs == cases[c].runs
              && !exists(g_runs),
              "%u numbers (order %d): count %u dropped %u, runs %d, run file left %d",
              n, cases[c].kind, (unsigned)w.info.count, (unsigned)w.info.dropped,
              had_runs, exists(g_runs));
        check_pbbl(want, 0, 0);
        if (n == 0) continue;
        // Every stored number hits (sampled), the first dropped one misses.
        char d[24];
        int misses = 0;
        for (unsigned i = 0; i < want; i += want / 50 + 1) {
            snprintf(d, sizeof(d), "4930%07u", i);
            bool wc;
            if (look(d, &wc) != BLOCKLIST_SPAM || wc) misses++;
        }
        snprintf(d, sizeof(d), "4930%07u", want - 1);
        bool wc;
        if (look(d, &wc) != BLOCKLIST_SPAM) misses++;
        CHECK(misses == 0, "%u numbers: stored numbers hit (%d misses)", n, misses);
        // Which numbers were dropped: those added after the limit was reached.
        if (n > want && cases[c].kind == 0) {
            snprintf(d, sizeof(d), "4930%07u", want);
            CHECK(look(d, &wc) == BLOCKLIST_UNKNOWN, "first number over the limit misses");
        }
    }
}

static void test_duplicates(void)
{
    // 2000 numbers, each three times, shuffled: duplicates in one run and
    // across runs; one slot each.
    const unsigned uniq = 2000, copies = 3;
    unsigned *p = permutation(uniq * copies, 2);
    carddav_list_writer_t w;
    REQUIRE_OK(carddav_list_begin(&w, g_runs));
    char tel[24];
    for (unsigned i = 0; i < uniq * copies; i++) {
        snprintf(tel, sizeof(tel), "030 %07u", p[i] % uniq);
        carddav_list_add(&w, tel, "+49");
    }
    free(p);
    // A run of the same number back to back, and the same number spelled
    // differently.
    for (int i = 0; i < 700; i++) carddav_list_add(&w, "+49 30 0000007", "+49");
    carddav_list_add(&w, "0049300000007", "+49");
    bool ok = carddav_list_finish(&w, g_path, 0);
    CHECK(ok && w.info.count == uniq && w.info.dropped == 0
          && w.info.seen == uniq * copies + 701,
          "duplicates: count %u (want %u), dropped %u", (unsigned)w.info.count, uniq,
          (unsigned)w.info.dropped);
    check_pbbl(uniq, 0, 0);
}

static void test_ranges(void)
{
    // Ranges of several lengths mixed with exact entries, unsorted, spread
    // over several runs by filler numbers.
    carddav_list_writer_t w;
    REQUIRE_OK(carddav_list_begin(&w, g_runs));
    static const char *const ranges[] = {
        "+491701234*", "+4930888*", "+49301*", "+4989*", "+4930888*", NULL,
    };
    static const char *const exacts[] = {
        "+493088812", "+49891234567", "+491701234567", NULL,
    };
    char tel[24];
    for (int i = 0; i < 1500; i++) {
        snprintf(tel, sizeof(tel), "+4940%07d", 1499 - i);
        carddav_list_add(&w, tel, "+49");
        if (i % 400 == 0) {
            for (int j = 0; ranges[j]; j++) carddav_list_add(&w, ranges[j], "+49");
            for (int j = 0; exacts[j]; j++) carddav_list_add(&w, exacts[j], "+49");
        }
    }
    bool ok = carddav_list_finish(&w, g_path, 0);
    // Lengths: 491701234 → 9, 4930888 → 7, 49301 → 5, 4989 → 4.
    uint16_t bitmap = (1u << 9) | (1u << 7) | (1u << 5) | (1u << 4);
    CHECK(ok && w.info.count == 1500 + 3 + 4, "ranges: count %u", (unsigned)w.info.count);
    check_pbbl(1503, 4, bitmap);

    bool wc;
    CHECK(look("493088812", &wc) == BLOCKLIST_SPAM && !wc, "exact beats the range around it");
    CHECK(look("493088813", &wc) == BLOCKLIST_SPAM && wc, "longest range hit");
    CHECK(look("49301999", &wc) == BLOCKLIST_SPAM && wc, "5-digit range");
    CHECK(look("493077777", &wc) == BLOCKLIST_UNKNOWN && !wc, "in no range");
    CHECK(look("49891234567", &wc) == BLOCKLIST_SPAM && !wc, "exact inside a short range");
    CHECK(look("4989555", &wc) == BLOCKLIST_SPAM && wc, "4-digit range");
    CHECK(look("4917012345", &wc) == BLOCKLIST_SPAM && wc, "9-digit range");
    CHECK(look("49400000123", &wc) == BLOCKLIST_SPAM && !wc, "filler exact");
}

static void test_failures(void)
{
    // An old list in place.
    static const char *const old[] = { "+493011000", NULL };
    carddav_list_writer_t w;
    write_list(old, &w);
    bool wc;
    REQUIRE_OK(look("493011000", &wc) == BLOCKLIST_SPAM);

    // Abort mid-stream after runs were written: run file gone, old list intact.
    REQUIRE_OK(carddav_list_begin(&w, g_runs));
    char tel[24];
    for (int i = 0; i < 3000; i++) {
        snprintf(tel, sizeof(tel), "+4950%07d", i);
        carddav_list_add(&w, tel, "+49");
    }
    CHECK(exists(g_runs), "runs written before the abort");
    carddav_list_abort(&w);
    CHECK(!exists(g_runs) && look("493011000", &wc) == BLOCKLIST_SPAM
          && look("49500000001", &wc) == BLOCKLIST_UNKNOWN,
          "abort: no run file, old list intact");
    carddav_list_abort(&w);   // twice is harmless

    // The output cannot be written: false, runs removed.
    REQUIRE_OK(carddav_list_begin(&w, g_runs));
    for (int i = 0; i < 1000; i++) {
        snprintf(tel, sizeof(tel), "+4950%07d", i);
        carddav_list_add(&w, tel, "+49");
    }
    CHECK(!carddav_list_finish(&w, "/nonexistent-dir/carddav.bin", 0) && w.err
          && !exists(g_runs), "unwritable output: failure, no run file");
}

// Time to build the largest list, shuffled input (the fetch's sort cost).
static void test_timing(void)
{
    unsigned *p = permutation(CARDDAV_LIST_MAX, 2);
    char (*tels)[24] = malloc((size_t)CARDDAV_LIST_MAX * 24);
    for (unsigned i = 0; i < CARDDAV_LIST_MAX; i++)
        snprintf(tels[i], 24, "+4930%07u", p[i]);
    free(p);
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    carddav_list_writer_t w;
    REQUIRE_OK(carddav_list_begin(&w, g_runs));
    for (unsigned i = 0; i < CARDDAV_LIST_MAX; i++) carddav_list_add(&w, tels[i], "+49");
    bool ok = carddav_list_finish(&w, g_path, 0);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    free(tels);
    double ms = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
    CHECK(ok && w.info.count == CARDDAV_LIST_MAX, "8000 entries built");
    printf("  building the %d-entry list (convert, %u runs, merge): %.1f ms on the host\n",
           CARDDAV_LIST_MAX, w.nruns, ms);
}

// End to end without the network: an answer through the extractor into the
// writer, as carddav_sync.c wires them.
static void add_tel(const char *value, void *ctx)
{
    carddav_list_add(ctx, value, "+49");
}

static void test_extract_to_list(void)
{
    static const char doc[] =
        "<d:multistatus xmlns:d=\"DAV:\" xmlns:card=\"urn:ietf:params:xml:ns:carddav\">"
        "<d:response><d:propstat><d:prop><card:address-data>BEGIN:VCARD&#13;\n"
        "item1.TEL;TYPE=CELL:+49 170 1234567&#13;\nTEL:030 888*&#13;\n"
        "TEL:30123456&#13;\nEND:VCARD&#13;\n</card:address-data></d:prop>"
        "</d:propstat></d:response></d:multistatus>";
    carddav_list_writer_t w;
    REQUIRE_OK(carddav_list_begin(&w, g_runs));
    carddav_tel_t p;
    carddav_tel_init(&p, add_tel, &w);
    carddav_tel_feed(&p, doc, strlen(doc));
    carddav_tel_finish(&p);
    bool ok = carddav_list_finish(&w, g_path, p.too_long);
    bool wc;
    CHECK(ok && w.info.count == 2 && w.info.skipped == 1,
          "extract → list: count %u skipped %u", (unsigned)w.info.count, (unsigned)w.info.skipped);
    check_pbbl(1, 1, 1u << 7);
    CHECK(look("491701234567", &wc) == BLOCKLIST_SPAM && !wc, "mobile number hit");
    CHECK(look("4930888555", &wc) == BLOCKLIST_SPAM && wc, "national range hit");
}

int main(void)
{
    snprintf(g_path, sizeof(g_path), "/tmp/test_carddav_list.%d", (int)getpid());
    snprintf(g_runs, sizeof(g_runs), "%s.runs", g_path);
    test_entries();
    test_sizes();
    test_duplicates();
    test_ranges();
    test_failures();
    test_extract_to_list();
    test_timing();
    unlink(g_path);
    unlink(g_runs);
    printf("test_carddav_list: %d tests, %d failures\n", g_tests, g_failures);
    return g_failures ? 1 : 0;
}
