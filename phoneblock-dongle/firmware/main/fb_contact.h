// Fritz!Box phone book contacts (#918): finding one by a part of its name in
// the phone book XML, and adding a number to one. Pure, no ESP-IDF, no I/O;
// host-tested (test/test_fb_contact.c).
//
// The search reads the phone book as a stream (carddav_xml.h) and holds one
// contact's name and ID, never the book. Adding a number edits the entry in
// the form the box sent it: only the place of the new <number> is worked out
// and the nid (the next free id) raised, every other byte goes back as
// received. A picture, ringtone, e-mail address or an element this firmware
// does not know therefore survives.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "carddav_xml.h"

#define FB_CONTACT_NAME_CAP   96   // longer names are cut (at a whole character)
#define FB_CONTACT_UID_CAP    16
#define FB_CONTACT_QUERY_CAP  48
#define FB_CONTACT_NUMBER_CAP 64

// Matches reported by one search at most.
#define FB_CONTACT_MAX_MATCHES 10

// --- Search ----------------------------------------------------------------

typedef void (*fb_contact_match_fn)(const char *uid, const char *name, void *ctx);

typedef struct {
    carddav_xml_t       x;           // first, see carddav_xml.h
    fb_contact_match_fn on_match;
    void               *ctx;
    char                query[FB_CONTACT_QUERY_CAP];  // trimmed, lower case
    char                name[FB_CONTACT_NAME_CAP];
    char                uid[FB_CONTACT_UID_CAP];
    uint8_t             name_len;
    uint8_t             uid_len;
    uint8_t             field;       // the element whose text is collected
    bool                name_over;
    bool                uid_over;
    bool                in_contact;
    uint8_t             stars;       // '*' at the start of the current number
    bool                internal;    // has a number like "**610"
    bool                external;    // has any other number
    uint8_t             matches;     // reported so far
    bool                more;        // there were more than FB_CONTACT_MAX_MATCHES
    bool                saw_end;     // the end of the phone book was read
} fb_contact_search_t;

// Searches for contacts whose name contains `query` in any case, umlauts and
// other two-byte letters included. false if the query is blank or too long.
// Contacts with internal numbers ("**610") only are left out: these are the
// box's own, which it lists but answers with error 713 when asked for one.
bool fb_contact_search_init(fb_contact_search_t *s, const char *query,
                            fb_contact_match_fn on_match, void *ctx);

// Feeds the next `len` bytes. Returns false once the rest is not needed: the
// phone book ended, or there are more matches than reported.
bool fb_contact_search_feed(fb_contact_search_t *s, const char *data, size_t len);

// --- Adding a number -------------------------------------------------------

typedef enum {
    FB_CONTACT_EDIT = 0,  // write the entry back with `edit` applied
    FB_CONTACT_HAS_NUMBER,// the contact has the number already
    FB_CONTACT_UNUSABLE,  // not a complete entry of contact `uid`
} fb_contact_result_t;

typedef struct {
    size_t from, to;       // the bytes of the entry to replace, [from, to)
    char   insert[224];    // by this text, in the entry's (escaped) form
    size_t nid_from, nid_to;  // before `from`: the bytes to replace, maybe none,
    char   nid[12];           // by this value of <telephony nid="…">
    char   name[FB_CONTACT_NAME_CAP];  // the contact's name, decoded
} fb_contact_edit_t;

// Works out how `number` is added to `entry`, the value (`len` bytes) of
// <NewPhonebookEntryData> as it stands in the box's SOAP answer: a <contact>
// document with its XML escaped once. `number` and `type` must satisfy
// tr064_number_plausible() and tr064_number_type_valid().
//
// `uid` must be the entry's own <uniqueid>: without it the box would store the
// entry as a new contact. Numbers are compared in E.164 form as far as
// phone_normalise() can tell (`dial_prefix`), whatever separators the user
// typed.
fb_contact_result_t fb_contact_add_number(const char *entry, size_t len,
                                          const char *uid, const char *number,
                                          const char *type, const char *dial_prefix,
                                          fb_contact_edit_t *edit);

// Copies `in`, cut at a whole UTF-8 character if it does not fit.
void fb_contact_copy_name(char *out, size_t cap, const char *in);
