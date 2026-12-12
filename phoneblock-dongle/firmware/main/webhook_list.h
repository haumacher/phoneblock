#pragma once

// The call webhook's receivers (#843): up to WEBHOOK_MAX_URLS plain-http
// URLs, stored space-separated in one setting, so a single URL saved by an
// older version reads as a list with one entry. A space cannot be part of
// a valid URL (netloc_http_url_host()), and unlike '\n' the Linux build's
// line-based settings file can hold it. Pure string handling,
// no ESP-IDF dependencies, host-tested by test/test_webhook_list.c.

#include <stdbool.h>
#include <stddef.h>

#define WEBHOOK_MAX_URLS 3
// One URL with its terminator.
#define WEBHOOK_URL_CAP 128
// The stored list: WEBHOOK_MAX_URLS URLs of at most WEBHOOK_URL_CAP - 1
// characters, a space between two of them, and the terminator.
#define WEBHOOK_LIST_CAP (WEBHOOK_MAX_URLS * WEBHOOK_URL_CAP)

typedef enum {
    WEBHOOK_LIST_OK,
    WEBHOOK_LIST_BAD_URL,    // a line is no plain-http URL or too long
    WEBHOOK_LIST_TOO_MANY,   // a line beyond the WEBHOOK_MAX_URLS-th URL
} webhook_list_result_t;

// Turns the web UI's text, one URL per line ("\n" or "\r\n"), into the
// stored form in `out` (WEBHOOK_LIST_CAP bytes): blanks around a line are
// trimmed, blank lines dropped, the URLs joined by a space. Every URL must be
// one netloc_http_url_host() accepts, shorter than WEBHOOK_URL_CAP. "" (or
// only blank lines) gives "", the webhook off. On an error `out` is "" and
// `*line` the 1-based line of the text that is refused.
webhook_list_result_t webhook_list_normalize(const char *text, char *out,
                                             int *line);

// Copies the URL with this 0-based index of a stored list into `out`.
// False (and "") when the list has no such entry or it does not fit `cap`.
bool webhook_list_get(const char *list, int index, char *out, size_t cap);
