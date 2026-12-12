// Host test for heap_guard_low.c — the one-time low-heap warning (#770).
//
// The decision must fire below the threshold and never twice per boot (a
// recurring WARN would flush the web UI's log ring); the message must carry
// the figures and the breadcrumbs newest first, and stay inside its buffer
// however long the labels.

#include <stdio.h>
#include <string.h>

#include "../main/heap_guard_low.h"

static int tests_run, tests_failed;
#define CHECK(cond, msg) do {                                   \
    tests_run++;                                                \
    if (!(cond)) { tests_failed++;                              \
        printf("  FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__);\
    } else printf("  ok: %s\n", msg);                           \
} while (0)

// The web UI's log panel keeps this much of a message (stats.h).
#define PANEL_MSG_LEN 128

static void test_threshold(void)
{
    printf("test_threshold\n");
    CHECK(HG_LOW_HEAP_BYTES == 10240u, "threshold is 10 KB");

    bool warned = false;
    CHECK(!hg_low_heap_due(&warned, 10240, HG_LOW_HEAP_BYTES),
          "exactly 10240 B does not warn");
    CHECK(!warned, "no warning leaves the latch open");
    CHECK(!hg_low_heap_due(&warned, 76000, HG_LOW_HEAP_BYTES),
          "a healthy minimum does not warn");
    CHECK(hg_low_heap_due(&warned, 10239, HG_LOW_HEAP_BYTES),
          "10239 B warns");
    CHECK(warned, "warning closes the latch");
}

static void test_once(void)
{
    printf("test_once\n");
    bool warned = false;
    CHECK(hg_low_heap_due(&warned, 512, HG_LOW_HEAP_BYTES), "first low tick warns");
    CHECK(!hg_low_heap_due(&warned, 512, HG_LOW_HEAP_BYTES), "same minimum: silent");
    CHECK(!hg_low_heap_due(&warned, 100, HG_LOW_HEAP_BYTES),
          "minimum drops further: still silent");
    CHECK(!hg_low_heap_due(&warned, 0, HG_LOW_HEAP_BYTES), "zero: still silent");

    // A raised rig threshold behaves the same way.
    bool rig = false;
    CHECK(hg_low_heap_due(&rig, 76000, 200u * 1024u), "raised threshold warns");
    CHECK(!hg_low_heap_due(&rig, 70000, 200u * 1024u), "raised threshold: once");
}

static void test_format(void)
{
    printf("test_format\n");
    // Ring written in order a, b, c: next slot is 3, slot 3 unused.
    hg_note_t notes[HG_NOTES] = {
        { "blocklist:sync", 1000000 },
        { "api:check",      8000000 },
        { "http:api",       9500000 },
        { NULL,             0       },
    };
    char buf[192];
    hg_low_heap_format(buf, sizeof buf, 512, 76012, 40960, notes, 3, 10000000);
    CHECK(strcmp(buf, "heap low: min=512 free=76012 largest=40960; recent: "
                      "http:api@-500ms api:check@-2000ms "
                      "blocklist:sync@-9000ms") == 0,
          "figures and notes, newest first, unused slot skipped");
    printf("    %s\n", buf);
    CHECK(strlen(buf) < PANEL_MSG_LEN, "typical line fits the log panel");

    // Wrapped ring: the counter has run past HG_NOTES, all four slots used.
    hg_note_t full[HG_NOTES] = {
        { "e", 5000 }, { "b", 2000 }, { "c", 3000 }, { "d", 4000 },
    };
    hg_low_heap_format(buf, sizeof buf, 1, 2, 3, full, 9, 6000);
    CHECK(strcmp(buf, "heap low: min=1 free=2 largest=3; recent: "
                      "e@-1ms d@-2ms c@-3ms b@-4ms") == 0,
          "wrapped ring reads newest first");

    hg_note_t none[HG_NOTES] = { { NULL, 0 } };
    hg_low_heap_format(buf, sizeof buf, 1, 2, 3, none, 0, 0);
    CHECK(strcmp(buf, "heap low: min=1 free=2 largest=3; recent: none") == 0,
          "empty notes say none");
}

static void test_truncation(void)
{
    printf("test_truncation\n");
    hg_note_t notes[HG_NOTES] = {
        { "a-very-long-label-that-goes-on-and-on", 0 },
        { "another-very-long-label-for-good-measure", 0 },
        { "and-a-third-one-just-to-be-sure", 0 },
        { "and-a-fourth", 0 },
    };
    // Guard bytes behind the buffer prove nothing is written past it.
    struct { char buf[40]; char guard[16]; } m;
    memset(m.guard, 0x5a, sizeof m.guard);
    hg_low_heap_format(m.buf, sizeof m.buf, 512, 76012, 40960, notes, 4,
                       100000000);
    int intact = 1;
    for (size_t i = 0; i < sizeof m.guard; i++) if (m.guard[i] != 0x5a) intact = 0;
    CHECK(intact, "nothing written past the buffer");
    CHECK(strlen(m.buf) == sizeof m.buf - 1, "clipped to capacity, NUL-terminated");
    CHECK(strncmp(m.buf, "heap low: min=512", 17) == 0, "clipped line keeps its head");

    char one[1];
    hg_low_heap_format(one, sizeof one, 1, 2, 3, notes, 4, 0);
    CHECK(one[0] == '\0', "one-byte buffer stays an empty string");
}

static void test_append_notes(void)
{
    printf("test_append_notes\n");
    // The corruption summary shares this formatter.
    hg_note_t notes[HG_NOTES] = {
        { "sip:rx", 0 }, { NULL, 0 }, { NULL, 0 }, { NULL, 0 },
    };
    char buf[64];
    strbuf_t sb = sb_init(buf, sizeof buf);
    sb_appendf(&sb, "recent:");
    hg_append_notes(&sb, notes, 1, 1234567);
    CHECK(strcmp(buf, "recent: sip:rx@-1234ms") == 0, "single note with age");
}

int main(void)
{
    test_threshold();
    test_once();
    test_format();
    test_truncation();
    test_append_notes();

    printf("\n%d checks, %d failed\n", tests_run, tests_failed);
    return tests_failed ? 1 : 0;
}
