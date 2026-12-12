// Probe for heap_guard_low.c (#770): the note ring composed with a wrapped
// write counter and with a note left after the reader took its time stamp.
//
// heap_guard_note() advances a running uint32_t counter; after 2^32 notes it
// wraps, and the newest-first order must survive the wrap. hg_summarise()
// reads the clock before it copies the ring, so another task may leave a note
// "in the future" of that time stamp: its age must not print as a wrapped
// 64-bit number.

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

static void test_counter_wrap(void)
{
    printf("test_counter_wrap\n");
    // Notes x, y, z written with the counter at 0xFFFFFFFE, 0xFFFFFFFF, 0
    // (slots 2, 3, 0); the next write goes to counter 1.
    hg_note_t notes[HG_NOTES] = { { 0 } };
    notes[2] = (hg_note_t){ "x", 1000000 };
    notes[3] = (hg_note_t){ "y", 2000000 };
    notes[0] = (hg_note_t){ "z", 3000000 };
    char buf[192];
    hg_low_heap_format(buf, sizeof buf, 512, 76000, 40000, notes, 1u, 4000000);
    printf("  %s\n", buf);
    CHECK(strstr(buf, "recent: z@-1000ms y@-2000ms x@-3000ms") != NULL,
          "newest first across the counter wrap");
}

static void test_future_note(void)
{
    printf("test_future_note\n");
    hg_note_t notes[HG_NOTES] = { { 0 } };
    notes[0] = (hg_note_t){ "old", 1000000 };
    notes[1] = (hg_note_t){ "racer", 5002000 };   // after now_us
    char buf[192];
    hg_low_heap_format(buf, sizeof buf, 512, 76000, 40000, notes, 2u, 5000000);
    printf("  %s\n", buf);
    CHECK(strstr(buf, "racer@-0ms") != NULL, "a note after the time stamp has age 0");
    CHECK(strstr(buf, "old@-4000ms") != NULL, "older note unaffected");
}

int main(void)
{
    test_counter_wrap();
    test_future_note();
    printf("%d tests, %d failures\n", tests_run, tests_failed);
    return tests_failed ? 1 : 0;
}
