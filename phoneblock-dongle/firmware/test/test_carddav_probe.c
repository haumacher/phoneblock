// Probe for #765: the TEL value conversion composed with the list file and
// the call-time lookup, for spellings an address book really contains — the
// "00" international prefix, "(0)" after the country code, tel: URIs with
// parameters, national ranges — in Germany and in Austria. Every spelling of
// one number must give the same record and be found by the digits a call
// delivers.

#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../main/carddav_list.h"

static int tests_run, tests_failed;
#define CHECK(cond, msg) do {                                   \
    tests_run++;                                                \
    if (!(cond)) { tests_failed++;                              \
        printf("  FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__);\
    } else printf("  ok: %s\n", msg);                           \
} while (0)

static uint64_t rec(const char *tel, const char *dial)
{
    uint64_t r = 0;
    if (!carddav_list_entry(tel, dial, &r)) return 0;
    return r;
}

static void test_spellings(void)
{
    printf("test_spellings\n");
    uint64_t ref = rec("+49301234567", "+49");
    CHECK(ref != 0, "reference converts");
    CHECK(rec("0049 30 1234567", "+49") == ref, "00 international prefix");
    CHECK(rec("030/123 45-67", "+49") == ref, "national with separators");
    CHECK(rec("+49 (0) 30 1234567", "+49") == ref, "(0) after the country code");
    CHECK(rec("tel:+49-30-1234567;ext=12", "+49") == ref, "tel: URI with parameter");
    CHECK(rec("+49 30 1234567", "+43") == ref, "international form in another country");
    CHECK(rec("0049301234567", "+43") == ref, "00 form in another country");

    uint64_t at = rec("+43 1 2345678", "+43");
    CHECK(at != 0 && rec("01 2345678", "+43") == at, "Austrian national number");
    CHECK(rec("01 2345678", "+49") != at, "same digits in Germany are another number");

    CHECK(rec("030 1234*", "+49") == rec("+49301234*", "+49"), "national range");
    CHECK(rec("030 1234*", "+49") != rec("030 1234", "+49"), "range differs from exact");
}

static blocklist_verdict_t look(const char *path, const char *digits, bool *wc)
{
    blocklist_t *bl = blocklist_open(path);
    blocklist_verdict_t v = blocklist_lookup_ex(bl, digits, true, wc);
    blocklist_close(bl);
    return v;
}

static void test_lookup(void)
{
    printf("test_lookup\n");
    char path[] = "/tmp/carddav_probe_XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0, "temp file");
    close(fd);
    char runs[64];
    snprintf(runs, sizeof(runs), "%s.runs", path);
    carddav_list_writer_t w;
    CHECK(carddav_list_begin(&w, runs), "begin");
    carddav_list_add(&w, "0049 30 1234567", "+49");
    carddav_list_add(&w, "089 555*", "+49");
    carddav_list_add(&w, "+49 89 5551234", "+49");
    carddav_list_add(&w, "Büro", "+49");
    CHECK(carddav_list_finish(&w, path, 0), "finish");

    blocklist_t *bl = blocklist_open(path);
    CHECK(bl != NULL, "read the PBBL file");
    CHECK(blocklist_size(bl) == 3 && w.info.count == 3 && w.info.skipped == 1,
          "3 stored, 1 skipped");
    blocklist_close(bl);

    bool wc = true;
    CHECK(look(path, "49301234567", &wc) == BLOCKLIST_SPAM && !wc, "exact hit");
    CHECK(look(path, "4930123456", &wc) == BLOCKLIST_UNKNOWN, "shorter number misses");
    CHECK(look(path, "49895559999", &wc) == BLOCKLIST_SPAM && wc, "range hit");
    CHECK(look(path, "49895551234", &wc) == BLOCKLIST_SPAM && !wc,
          "exact entry wins over the range after it");
    CHECK(look(path, "49895569999", &wc) == BLOCKLIST_UNKNOWN, "outside the range");
    unlink(path);
}

int main(void)
{
    test_spellings();
    test_lookup();
    printf("%d tests, %d failures\n", tests_run, tests_failed);
    return tests_failed ? 1 : 0;
}
