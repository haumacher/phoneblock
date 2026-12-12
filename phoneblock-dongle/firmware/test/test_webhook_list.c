// Host test for webhook_list.c (#843): the web UI's multi-line webhook field
// turned into the stored list, and reading one URL of it back. A single URL
// saved by an older version must read as a list with one entry; a refused
// text names the line and stores nothing. Pure libc.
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

static void check_ok(const char *text, const char *want, const char *what)
{
    char out[WEBHOOK_LIST_CAP];
    int line = -1;
    webhook_list_result_t r = webhook_list_normalize(text, out, &line);
    CHECK(r == WEBHOOK_LIST_OK && line == 0 && strcmp(out, want) == 0, what);
    if (r != WEBHOOK_LIST_OK || strcmp(out, want) != 0)
        printf("    got: %d line %d \"%s\"\n", (int)r, line, out);
}

static void check_refused(const char *text, webhook_list_result_t want,
                          int want_line, const char *what)
{
    char out[WEBHOOK_LIST_CAP];
    memset(out, 'x', sizeof(out));
    int line = -1;
    webhook_list_result_t r = webhook_list_normalize(text, out, &line);
    CHECK(r == want && line == want_line && out[0] == '\0', what);
    if (r != want || line != want_line)
        printf("    got: %d line %d\n", (int)r, line);
}

// A URL of exactly `len` characters: "http://h/" padded with 'a'.
static void make_url(char *buf, size_t len)
{
    memset(buf, 'a', len);
    memcpy(buf, "http://h/", 9);
    buf[len] = '\0';
}

static void test_normalize(void)
{
    puts("normalize:");
    check_ok("", "", "empty text: webhook off");
    check_ok("\n \r\n\t\n", "", "only blank lines: webhook off");
    check_ok("http://homeassistant.local:8123/api/webhook/abc",
             "http://homeassistant.local:8123/api/webhook/abc",
             "single URL as stored by an older version");
    check_ok("http://a/1\nhttp://b:1880/2\nhttp://[fd00::10]/3",
             "http://a/1 http://b:1880/2 http://[fd00::10]/3", "three URLs");
    check_ok("\n  http://a/1  \n\n\thttp://b/2\n\n",
             "http://a/1 http://b/2", "blank lines and blanks around a URL dropped");
    check_ok("http://a/1\r\nhttp://b/2\r\n", "http://a/1 http://b/2",
             "CRLF line ends");
    check_ok("http://a/1\n\n\n\nhttp://b/2\n\nhttp://c/3\n\n",
             "http://a/1 http://b/2 http://c/3",
             "blank lines do not count towards the limit");

    check_refused("http://a/1\nhttp://b/2\nhttp://c/3\nhttp://d/4",
                  WEBHOOK_LIST_TOO_MANY, 4, "four URLs refused, line 4 named");
    check_refused("http://a/1\n\nhttp://b/2\nhttp://c/3\n\nhttp://d/4",
                  WEBHOOK_LIST_TOO_MANY, 6, "the line counts blank lines");
    check_refused("http://a/1\nhttps://b/2\nhttp://c/3",
                  WEBHOOK_LIST_BAD_URL, 2, "https on line 2 refused");
    check_refused("http://a/1\r\nnot a url", WEBHOOK_LIST_BAD_URL, 2,
                  "garbage on line 2 refused");
    check_refused("http://user@a/1", WEBHOOK_LIST_BAD_URL, 1,
                  "user info refused");
    check_refused("http://a/ b", WEBHOOK_LIST_BAD_URL, 1,
                  "blank inside a URL refused");

    // The length limit: WEBHOOK_URL_CAP - 1 characters fit, one more not.
    char longest[WEBHOOK_URL_CAP + 1];
    make_url(longest, WEBHOOK_URL_CAP - 1);
    check_ok(longest, longest, "URL at the length limit");
    char text[3 * (WEBHOOK_URL_CAP + 3)];
    snprintf(text, sizeof(text), "%s\r\n%s\r\n%s", longest, longest, longest);
    char want[WEBHOOK_LIST_CAP + 8];
    snprintf(want, sizeof(want), "%s %s %s", longest, longest, longest);
    check_ok(text, want, "three URLs at the length limit fill the list exactly");
    CHECK(strlen(want) == WEBHOOK_LIST_CAP - 1, "list capacity is exact");
    char over[WEBHOOK_URL_CAP + 1];
    make_url(over, WEBHOOK_URL_CAP);
    snprintf(text, sizeof(text), "http://a/1\n%s", over);
    check_refused(text, WEBHOOK_LIST_BAD_URL, 2, "one byte over the limit refused");
}

static void test_get(void)
{
    puts("get:");
    char url[WEBHOOK_URL_CAP];
    const char *list = "http://a/1 http://b/2 http://c/3";
    CHECK(webhook_list_get(list, 0, url, sizeof(url)) && strcmp(url, "http://a/1") == 0,
          "first URL");
    CHECK(webhook_list_get(list, 1, url, sizeof(url)) && strcmp(url, "http://b/2") == 0,
          "second URL");
    CHECK(webhook_list_get(list, 2, url, sizeof(url)) && strcmp(url, "http://c/3") == 0,
          "third URL");
    CHECK(!webhook_list_get(list, 3, url, sizeof(url)) && url[0] == '\0', "no fourth URL");
    CHECK(!webhook_list_get(list, -1, url, sizeof(url)), "negative index");
    CHECK(webhook_list_get("http://old/hook", 0, url, sizeof(url))
          && strcmp(url, "http://old/hook") == 0, "single stored URL is entry 0");
    CHECK(!webhook_list_get("http://old/hook", 1, url, sizeof(url)),
          "single stored URL has no entry 1");
    CHECK(!webhook_list_get("", 0, url, sizeof(url)), "empty list has no entry");
    CHECK(!webhook_list_get(list, 0, url, 10) && url[0] == '\0',
          "an entry that does not fit is refused, not clipped");
}

int main(void)
{
    test_normalize();
    test_get();
    printf("\ntest_webhook_list: %d tests, %d failures\n", tests_run, tests_failed);
    return tests_failed ? 1 : 0;
}
