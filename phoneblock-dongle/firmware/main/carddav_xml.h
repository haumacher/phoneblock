// The small streaming XML layer under the CardDAV answer readers (#765):
// carddav_tel.h (TEL values of an addressbook-query) and carddav_props.h
// (the discovery's PROPFIND properties). Pure, no ESP-IDF, no I/O; tested
// through both readers' host tests.
//
// Fed one character at a time, in chunks of any size split at any position.
// Tags are read for their name only (the reader compares the local name, any
// namespace prefix); attributes are skipped, quoted values may contain '>'.
// Character data is decoded — the five named entities, numeric character
// references (as UTF-8), CDATA sections — and handed out one byte at a time;
// an unknown or malformed entity is passed on as written. Comments,
// processing instructions and declarations are skipped. Memory is fixed:
// the struct below, ~60 bytes.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct carddav_xml carddav_xml_t;

// A start tag (`close` false), an end tag (`close` true) or an empty-element
// tag (`self_closing`) ended; carddav_xml_is() asks for its name.
typedef void (*carddav_xml_tag_fn)(carddav_xml_t *x, bool close, bool self_closing);
// One decoded byte of character data.
typedef void (*carddav_xml_text_fn)(carddav_xml_t *x, char c);

// Embedded as the first member of the reader's state, so the callbacks get
// back to it with a cast.
struct carddav_xml {
    carddav_xml_tag_fn  on_tag;
    carddav_xml_text_fn on_text;
    uint8_t  state;
    bool     tag_close;        // "</…>"
    bool     tag_over;         // tag name longer than the buffer
    char     tag_last;         // last non-blank character of the tag
    char     tag_quote;        // open attribute quote, 0 if none
    uint8_t  tag_len;
    uint8_t  match;            // progress through "[CDATA[", "]]>", "-->", "?>"
    uint8_t  ent_len;
    char     tag[32];          // longer names are no element of interest
    char     ent[12];
};

void carddav_xml_init(carddav_xml_t *x, carddav_xml_tag_fn on_tag,
                      carddav_xml_text_fn on_text);
void carddav_xml_char(carddav_xml_t *x, char c);

// Whether the tag just ended has the local name `want` (any prefix, ASCII
// case ignored).
bool carddav_xml_is(const carddav_xml_t *x, const char *want);
