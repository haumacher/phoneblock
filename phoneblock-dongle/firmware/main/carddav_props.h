// Streaming extraction of the few properties the address book discovery
// needs from a WebDAV PROPFIND answer, and the URL arithmetic around it —
// pure, no ESP-IDF, no I/O, host-tested (test/test_carddav_props.c).
//
// The discovery (carddav_sync.c, RFC 6764 / 5397 / 6352 7.1) walks from the
// URL the user typed to the address book: is it one (resourcetype), who is
// the user (current-user-principal), where are their address books
// (addressbook-home-set), which children of that are address books. Every
// answer is a multistatus (RFC 4918); this state machine is fed the body in
// chunks of any size, split at any position, and reports each <response>
// through a callback with:
//
//  - the response's own <href>,
//  - whether its <resourcetype> contains an <addressbook> element,
//  - its <displayname>, cut at a UTF-8 boundary to CARDDAV_NAME_CAP - 1,
//  - the <href> inside <current-user-principal> and the first one inside
//    <addressbook-home-set>.
//
// Elements are matched by their LOCAL NAME only, whatever the prefix and
// without resolving namespace declarations: the names above are unique
// across DAV: and the CardDAV namespace, and servers bind both to arbitrary
// prefixes or to the default namespace. Text is decoded by the XML layer
// shared with carddav_tel.h (carddav_xml.h: entities, character references,
// CDATA; comments, processing instructions, declarations skipped). An href longer than CARDDAV_HREF_CAP - 1 is
// dropped (empty), never used in part. Memory is fixed: the struct below,
// ~900 bytes, so callers keep it on the heap.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "carddav_xml.h"

// Longest href kept (as long as a configured URL, CONFIG_CARDDAV_URL_CAP).
#define CARDDAV_HREF_CAP 256
// Longest display name kept, including the terminator.
#define CARDDAV_NAME_CAP 64

typedef struct {
    char href[CARDDAV_HREF_CAP];
    char principal[CARDDAV_HREF_CAP];
    char home[CARDDAV_HREF_CAP];
    char name[CARDDAV_NAME_CAP];
    bool addressbook;
} carddav_resp_t;

// Called at each </response>. The strings are trimmed of surrounding blanks.
typedef void (*carddav_resp_fn)(const carddav_resp_t *resp, void *ctx);

typedef struct {
    carddav_xml_t   x;          // XML layer; first, see carddav_xml.h
    carddav_resp_fn on_resp;
    void           *ctx;
    carddav_resp_t  r;

    // Where we are: bits of the enclosing elements of interest.
    uint8_t  in;
    // The text being collected (an href or the display name), NULL if none.
    char    *text;
    uint16_t text_cap;
    uint16_t text_len;
    bool     text_over;
    bool     text_is_href;

    // Results.
    bool     saw_multistatus;
    bool     saw_end;
    uint32_t responses;
} carddav_props_t;

void carddav_props_init(carddav_props_t *p, carddav_resp_fn on_resp, void *ctx);
void carddav_props_feed(carddav_props_t *p, const char *data, size_t len);

// Resolves the href `href` of an answer to the request URL `base` (an
// absolute http(s) URL) into `out`: the scheme and authority always come
// from `base` — an absolute href contributes its path only, so credentials
// never travel to another host and a server announcing its public name
// behind a proxy still works — a path-absolute href replaces the path, a
// relative one is appended to the directory of base's path (no dot-segment
// processing). false when the result does not fit or an input is malformed.
bool carddav_url_resolve(const char *base, const char *href,
                         char *out, size_t cap);

// The target of a redirect from `base` to `location` (an absolute URL or a
// reference as for carddav_url_resolve()) into `out`. An absolute location
// is accepted only on the same host with the same scheme and port, or as
// the upgrade from http to https on the same host; any other (another host,
// https down to http) is refused with false.
bool carddav_url_redirect(const char *base, const char *location,
                          char *out, size_t cap);

// The RFC 6764 well-known URL `n` (0, 1, …) to try for `url`: first
// ".well-known/carddav" below the directory of url's path (an application
// installed under a path, such as PhoneBlock's /phoneblock/), then the one
// at the host root. false when there is no further candidate (the root one
// is not repeated when the directory is the root).
bool carddav_url_well_known(const char *url, int n, char *out, size_t cap);
