// Streaming extraction of the TEL values from a CardDAV addressbook-query
// answer (#765) — pure, no ESP-IDF, no I/O, host-tested
// (test/test_carddav_tel.c).
//
// The answer is a WebDAV multistatus (RFC 4918) whose <address-data>
// elements (RFC 6352) carry vCards as XML text. Instead of an XML and a vCard
// parser, one small state machine is fed the body in chunks of any size and
// split at any position, and reports each TEL value through a callback:
//
//  XML layer (carddav_xml.h): tags are read only for their local name (any
//  namespace prefix). Text counts only inside <address-data>…</address-data>,
//  where the entities (&amp; &lt; &gt; &quot; &apos; &#13; &#x0D; …) and CDATA
//  sections are decoded. Comments, processing instructions and declarations
//  are skipped, quoted attribute values may contain '>'.
//
//  vCard layer: folded lines (a line break followed by a space or tab, RFC
//  6350 3.2) are unfolded, CR, LF and CRLF all end a line. A content line is
//  [group "."] name *(";" param) ":" value; only lines named TEL (any case,
//  any group such as "item1.", any parameters, quoted ones included) keep
//  their value. Every other line — a PHOTO of many KB included — passes
//  through without being stored.
//
// Memory is fixed: the struct below, ~120 bytes. A TEL value longer than
// CARDDAV_TEL_VALUE_CAP is dropped and counted in `too_long`, never stored
// in part.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "carddav_xml.h"

// Longest TEL value kept: room for a formatted number with a tel: URI prefix
// ("tel:+49-30-1234567;ext=123"); real numbers are ~20 characters.
#define CARDDAV_TEL_VALUE_CAP 64

// Called once per TEL value (NUL-terminated, trimmed of surrounding blanks,
// not yet normalized).
typedef void (*carddav_tel_fn)(const char *value, void *ctx);

typedef struct {
    carddav_xml_t  x;          // XML layer; first, see carddav_xml.h
    carddav_tel_fn on_tel;
    void          *ctx;
    bool     in_data;          // inside <address-data>

    // vCard layer.
    uint8_t  vstate;
    bool     eol_pending;      // a line break, maybe the start of a fold
    bool     last_cr;          // the break was a CR (an LF after it is the same break)
    bool     name_over;
    bool     value_over;
    bool     quote;            // inside a quoted parameter value
    uint8_t  name_len;
    uint8_t  value_len;
    char     name[8];
    char     value[CARDDAV_TEL_VALUE_CAP];

    // Results.
    bool     saw_multistatus;  // a <multistatus> start tag was seen
    bool     saw_end;          // and its end tag: the answer is complete
    uint32_t tels;             // TEL values reported
    uint32_t too_long;         // TEL values dropped for their length
} carddav_tel_t;

// Resets `p` and sets the callback.
void carddav_tel_init(carddav_tel_t *p, carddav_tel_fn on_tel, void *ctx);

// Feeds the next `len` bytes of the body.
void carddav_tel_feed(carddav_tel_t *p, const char *data, size_t len);

// Ends the input: a TEL line still open (an answer cut short) is reported.
void carddav_tel_finish(carddav_tel_t *p);
