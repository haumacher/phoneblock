// Implementation of carddav_list.h.

#include "carddav_list.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "phone_norm.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

#define KEY_SHIFT     8
#define LEN_SHIFT     4
#define LEN_MASK      0xFu
#define FLAG_BLACK    1ULL
// The bits of a collected record that are not part of the PBBL record.
#define TAG_BITS      ((uint64_t)LEN_MASK << LEN_SHIFT)

// stdio buffer of the run and list files.
#define FILE_BUF      1024

// --- Entries -----------------------------------------------------------------

bool carddav_list_entry(const char *tel, const char *dial_prefix,
                        uint64_t *record)
{
    if (!tel) return false;
    if (strncasecmp(tel, "tel:", 4) == 0) tel += 4;

    // Compact form: '+', digits and a trailing '*' only.
    char compact[BLOCKLIST_MAX_DIGITS + 8];
    size_t n = 0;
    bool range = false;
    for (const char *c = tel; *c && *c != ';'; c++) {
        if (range) return false;                  // anything after the '*'
        if (*c == ' ' || *c == '\t' || *c == '-' || *c == '.' || *c == '/') {
            continue;
        }
        if (*c == '(' && c[1] == '0' && c[2] == ')' && n > 0 && compact[0] == '+') {
            c += 2;                               // "+49 (0)30": the trunk zero
            continue;
        }
        if (*c == '(' || *c == ')') continue;
        if (*c == '*') {
            range = true;
            continue;
        }
        bool plus = *c == '+' && n == 0;
        if (!plus && (*c < '0' || *c > '9')) return false;
        if (n + 1 >= sizeof(compact)) return false;
        compact[n++] = *c;
    }
    compact[n] = '\0';
    if (n == 0) return false;

    char e164[BLOCKLIST_MAX_DIGITS + 8];
    if (phone_normalise(compact, e164, sizeof(e164), dial_prefix) != PHONE_RATEABLE) {
        return false;
    }
    const char *digits = e164 + 1;               // after the '+'
    size_t len = strlen(digits);
    if (len == 0 || len > BLOCKLIST_MAX_DIGITS) return false;

    uint64_t r = (blocklist_key(digits) << KEY_SHIFT) | FLAG_BLACK;
    if (range) r |= (uint64_t)len << LEN_SHIFT;
    *record = r;
    return true;
}

// --- Records -----------------------------------------------------------------

static unsigned range_len(uint64_t r)
{
    return (unsigned)((r >> LEN_SHIFT) & LEN_MASK);
}

// Order of the file: every exact entry before every range (the two
// sections), each by key. Equal records are duplicates.
static int cmp_record(uint64_t x, uint64_t y)
{
    int cx = range_len(x) != 0, cy = range_len(y) != 0;
    if (cx != cy) return cx - cy;
    x >>= KEY_SHIFT;
    y >>= KEY_SHIFT;
    return x < y ? -1 : x > y;
}

static int qsort_cmp(const void *a, const void *b)
{
    return cmp_record(*(const uint64_t *)a, *(const uint64_t *)b);
}

static void put_u64(uint8_t *p, uint64_t v)
{
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static uint64_t get_u64(const uint8_t *p)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

static void fail(carddav_list_writer_t *w, int e)
{
    if (!w->err) w->err = e ? e : EIO;
}

// Sorts and deduplicates the buffer in place.
static void compact(carddav_list_writer_t *w)
{
    if (w->buf_sorted) return;
    qsort(w->buf, w->buf_len, sizeof(w->buf[0]), qsort_cmp);
    unsigned n = 0;
    for (unsigned i = 0; i < w->buf_len; i++) {
        if (n == 0 || w->buf[i] != w->buf[n - 1]) w->buf[n++] = w->buf[i];
    }
    w->buf_len = n;
    w->buf_sorted = true;
}

// Appends the (compacted) buffer to the run file as one run.
static void write_run(carddav_list_writer_t *w)
{
    if (w->err || w->buf_len == 0) return;
    if (w->nruns >= CARDDAV_RUNS_MAX) { fail(w, EOVERFLOW); return; }
    if (!w->runs) {
        errno = 0;
        w->runs = fopen(w->run_path, "w+b");
        if (!w->runs) { fail(w, errno); return; }
        setvbuf(w->runs, NULL, _IOFBF, FILE_BUF);
    }
    w->run_off[w->nruns] = w->written;
    w->run_len[w->nruns] = (uint16_t)w->buf_len;
    for (unsigned i = 0; i < w->buf_len; i++) {
        uint8_t b[BLOCKLIST_RECORD_SIZE];
        put_u64(b, w->buf[i]);
        errno = 0;
        if (fwrite(b, 1, sizeof(b), w->runs) != sizeof(b)) { fail(w, errno); return; }
    }
    w->nruns++;
    w->written += w->buf_len;
    w->buf_len = 0;
    w->buf_sorted = true;
}

// Whether `r` is in the compacted buffer.
static bool in_buffer(const carddav_list_writer_t *w, uint64_t r)
{
    unsigned lo = 0, hi = w->buf_len;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        int c = cmp_record(w->buf[mid], r);
        if (c == 0) return true;
        if (c < 0) lo = mid + 1;
        else hi = mid;
    }
    return false;
}

// --- Writer ------------------------------------------------------------------

bool carddav_list_begin(carddav_list_writer_t *w, const char *run_path)
{
    memset(w, 0, sizeof(*w));
    w->run_path = run_path;
    w->buf_sorted = true;
    unlink(run_path);
    w->buf = malloc(CARDDAV_RUN_RECORDS * sizeof(w->buf[0]));
    if (!w->buf) {
        w->err = ENOMEM;
        return false;
    }
    return true;
}

void carddav_list_add(carddav_list_writer_t *w, const char *tel,
                      const char *dial_prefix)
{
    if (w->err || !w->buf) return;
    uint64_t r;
    if (!carddav_list_entry(tel, dial_prefix, &r)) {
        w->info.skipped++;
        return;
    }
    w->info.seen++;
    if (w->written + w->buf_len >= CARDDAV_LIST_MAX) {
        // At the limit — unless duplicates in the buffer make room.
        compact(w);
        if (w->written + w->buf_len >= CARDDAV_LIST_MAX) {
            if (!in_buffer(w, r)) w->info.dropped++;
            return;
        }
    }
    w->buf[w->buf_len++] = r;
    w->buf_sorted = false;
    if (w->buf_len == CARDDAV_RUN_RECORDS) {
        compact(w);
        if (w->buf_len >= CARDDAV_RUN_MIN) write_run(w);
    }
}

void carddav_list_abort(carddav_list_writer_t *w)
{
    if (w->runs) {
        fclose(w->runs);
        w->runs = NULL;
    }
    if (w->run_path) unlink(w->run_path);
    free(w->buf);
    w->buf = NULL;
}

// The list file being written: the sections in file order, duplicates
// dropped, counts and length bitmap for the header.
typedef struct {
    carddav_list_writer_t *w;
    FILE     *f;
    bool      have_last;
    uint64_t  last;
    uint32_t  exact;
    uint32_t  prefix;
    uint16_t  lengths;
} out_t;

static void emit(out_t *o, uint64_t r)
{
    if (o->w->err) return;
    if (o->have_last && r == o->last) return;   // duplicate across runs
    o->have_last = true;
    o->last = r;
    unsigned len = range_len(r);
    if (len) {
        o->prefix++;
        o->lengths |= (uint16_t)(1u << len);
    } else {
        o->exact++;
    }
    uint8_t b[BLOCKLIST_RECORD_SIZE];
    put_u64(b, r & ~TAG_BITS);
    errno = 0;
    if (fwrite(b, 1, sizeof(b), o->f) != sizeof(b)) fail(o->w, errno);
}

static void write_header(out_t *o)
{
    uint8_t h[BLOCKLIST_HEADER_SIZE] = { 0 };
    uint32_t v[4] = { BLOCKLIST_MAGIC,
                      (uint32_t)BLOCKLIST_VERSION | ((uint32_t)o->lengths << 16),
                      o->exact, o->prefix };
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) h[4 * i + j] = (uint8_t)(v[i] >> (8 * j));
    }
    errno = 0;
    if (fwrite(h, 1, sizeof(h), o->f) != sizeof(h)) fail(o->w, errno);
}

// One run's read position during the merge, its buffer a slice of w->buf.
typedef struct {
    uint32_t next;       // next record of the run to read from the file
    uint32_t end;        // one past its last record
    unsigned pos, len;   // consumed / filled part of the slice
    uint64_t *slice;
} cursor_t;

static bool cursor_fill(carddav_list_writer_t *w, cursor_t *c, unsigned cap)
{
    if (c->pos < c->len) return true;
    if (c->next >= c->end) return false;
    unsigned want = c->end - c->next < cap ? c->end - c->next : cap;
    errno = 0;
    if (fseek(w->runs, (long)c->next * BLOCKLIST_RECORD_SIZE, SEEK_SET) != 0) {
        fail(w, errno);
        return false;
    }
    for (unsigned i = 0; i < want; i++) {
        uint8_t b[BLOCKLIST_RECORD_SIZE];
        if (fread(b, 1, sizeof(b), w->runs) != sizeof(b)) {
            fail(w, ferror(w->runs) ? errno : EIO);
            return false;
        }
        c->slice[i] = get_u64(b);
    }
    c->next += want;
    c->pos = 0;
    c->len = want;
    return true;
}

static void merge_runs(carddav_list_writer_t *w, out_t *o)
{
    cursor_t cur[CARDDAV_RUNS_MAX];
    unsigned cap = CARDDAV_RUN_RECORDS / w->nruns;
    for (unsigned i = 0; i < w->nruns; i++) {
        cur[i].next = w->run_off[i];
        cur[i].end = w->run_off[i] + w->run_len[i];
        cur[i].pos = cur[i].len = 0;
        cur[i].slice = w->buf + i * cap;
    }
    for (;;) {
        int best = -1;
        for (unsigned i = 0; i < w->nruns; i++) {
            if (!cursor_fill(w, &cur[i], cap)) continue;
            if (best < 0 || cmp_record(cur[i].slice[cur[i].pos],
                                       cur[best].slice[cur[best].pos]) < 0) {
                best = (int)i;
            }
        }
        if (w->err || best < 0) return;
        emit(o, cur[best].slice[cur[best].pos++]);
    }
}

bool carddav_list_finish(carddav_list_writer_t *w, const char *out_path,
                         uint32_t too_long)
{
    w->info.too_long = too_long;
    w->info.count = 0;
    FILE *f = NULL;
    if (!w->err && w->buf) {
        errno = 0;
        f = fopen(out_path, "wb");
        if (!f) fail(w, errno);
    }
    if (f) {
        setvbuf(f, NULL, _IOFBF, FILE_BUF);
        out_t o = { .w = w, .f = f };
        write_header(&o);                       // placeholder, counts follow
        compact(w);
        if (w->nruns == 0) {
            // Fits the buffer: no run file, no merge.
            for (unsigned i = 0; i < w->buf_len; i++) emit(&o, w->buf[i]);
        } else {
            write_run(w);                       // the rest as the last run
            merge_runs(w, &o);
        }
        errno = 0;
        if (!w->err && fseek(f, 0, SEEK_SET) != 0) fail(w, errno);
        if (!w->err) write_header(&o);
        errno = 0;
        if (fclose(f) != 0) fail(w, errno);
        if (!w->err) w->info.count = o.exact + o.prefix;
    } else if (!w->err) {
        fail(w, ENOMEM);
    }
    carddav_list_abort(w);
    if (w->err) unlink(out_path);
    return w->err == 0;
}

// --- Settings ----------------------------------------------------------------

bool carddav_url_valid(const char *url, size_t cap)
{
    if (!url) return false;
    size_t len = strlen(url);
    if (len == 0) return true;
    if (len >= cap) return false;
    size_t scheme;
    if (strncasecmp(url, "https://", 8) == 0) scheme = 8;
    else if (strncasecmp(url, "http://", 7) == 0) scheme = 7;
    else return false;
    if (url[scheme] == '\0' || url[scheme] == '/' || url[scheme] == ':') return false;
    for (const char *c = url; *c; c++) {
        unsigned char ch = (unsigned char)*c;
        if (ch <= 0x20 || ch == 0x7f) return false;
    }
    return true;
}
