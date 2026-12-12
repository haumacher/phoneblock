// Review probe for webhook_list.c (#843): the stored list separates URLs by
// a space, so whatever normalize() accepts must read back through get() as
// exactly the URLs that were entered, one per line, never split in two. A
// line with whitespace inside the URL must therefore be refused, naming it.
// Pure libc.
#include <stdio.h>
#include <string.h>

#include "webhook_list.h"

static int tests_run, tests_failed;

#define CHECK(cond, what) do {                                  \
    tests_run++;                                                \
    if (cond) printf("  ok: %s\n", (what));                     \
    else { tests_failed++; printf("  FAIL: %s (%s:%d)\n",       \
                                  (what), __FILE__, __LINE__); } \
} while (0)

// Each accepted list reads back as the given lines, and nothing more.
static void check_roundtrip(const char *text, const char *const *want, int n,
                            const char *what)
{
    char list[WEBHOOK_LIST_CAP];
    int line = -1;
    int ok = webhook_list_normalize(text, list, &line) == WEBHOOK_LIST_OK;
    for (int i = 0; ok && i < n; i++) {
        char url[WEBHOOK_URL_CAP];
        ok = webhook_list_get(list, i, url, sizeof(url)) && strcmp(url, want[i]) == 0;
    }
    char extra[WEBHOOK_URL_CAP];
    ok = ok && !webhook_list_get(list, n, extra, sizeof(extra));
    CHECK(ok, what);
}

static void check_refused_line(const char *text, int want_line, const char *what)
{
    char list[WEBHOOK_LIST_CAP];
    int line = -1;
    webhook_list_result_t r = webhook_list_normalize(text, list, &line);
    CHECK(r == WEBHOOK_LIST_BAD_URL && line == want_line && list[0] == '\0', what);
    if (r != WEBHOOK_LIST_BAD_URL || line != want_line)
        printf("    got: %d line %d \"%s\"\n", (int)r, line, list);
}

int main(void)
{
    printf("test_webhook_list_probe\n");

    const char *const three[] = {
        "http://192.168.178.20:8123/api/webhook/abc",
        "http://homescreen.local/hook?x=1&y=2",
        "http://10.0.0.5/",
    };
    check_roundtrip("\t http://192.168.178.20:8123/api/webhook/abc \r\n"
                    "\r\n"
                    "http://homescreen.local/hook?x=1&y=2\t\n"
                    "http://10.0.0.5/",
                    three, 3, "tabs and CRLF around URLs: read back exactly");

    check_refused_line("http://192.168.178.20/hook\nhttp://10.0.0.5/a b\n",
                       2, "space inside a URL is refused, not split in two");
    check_refused_line("http://10.0.0.5/a\tb", 1, "tab inside a URL is refused");
    check_refused_line("http://10.0.0.5/a\rb", 1, "CR inside a URL is refused");

    printf("%d tests, %d failures\n", tests_run, tests_failed);
    return tests_failed ? 1 : 0;
}
