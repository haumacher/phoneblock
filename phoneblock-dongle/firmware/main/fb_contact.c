// Implementation of fb_contact.h.

#include "fb_contact.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phone_norm.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

enum { F_NONE = 0, F_NAME, F_UID, F_NUMBER };

// --- Text ------------------------------------------------------------------

static bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Removes surrounding blanks in place.
static void trim(char *s)
{
    size_t start = 0, end = strlen(s);
    while (is_blank(s[start])) start++;
    while (end > start && is_blank(s[end - 1])) end--;
    memmove(s, s + start, end - start);
    s[end - start] = '\0';
}

// The length of `s` without a UTF-8 character cut off at the end.
static size_t whole_chars(const char *s, size_t len)
{
    size_t start = len;
    while (start > 0 && ((unsigned char)s[start - 1] & 0xC0) == 0x80) start--;
    if (start == 0) return len;
    unsigned char lead = (unsigned char)s[start - 1];
    size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    return len - (start - 1) < need ? start - 1 : len;
}

void fb_contact_copy_name(char *out, size_t cap, const char *in)
{
    size_t len = strlen(in);
    if (len >= cap) len = whole_chars(in, cap - 1);
    memcpy(out, in, len);
    out[len] = '\0';
}

// Lower case of a letter with a two-byte UTF-8 form: Latin (Western, Central
// and Northern European), Greek and Cyrillic. The result has two bytes, too.
static unsigned lower2(unsigned cp)
{
    if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) return cp + 0x20;
    if ((cp >= 0x100 && cp <= 0x137 && cp != 0x130 && cp != 0x131)
            || (cp >= 0x14A && cp <= 0x177)) return cp | 1;
    if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E)) return (cp + 1) & ~1u;
    if (cp == 0x386) return 0x3AC;
    if (cp >= 0x388 && cp <= 0x38A) return cp + 37;
    if (cp == 0x38C) return 0x3CC;
    if (cp == 0x38E || cp == 0x38F) return cp + 63;
    if (cp >= 0x391 && cp <= 0x3AB) return cp + 0x20;
    if (cp >= 0x410 && cp <= 0x42F) return cp + 0x20;
    if (cp >= 0x400 && cp <= 0x40F) return cp + 0x50;
    if (cp == 0x490) return 0x491;
    return cp;
}

static void lower(char *s)
{
    for (unsigned char *p = (unsigned char *)s; *p; p++) {
        if (*p >= 'A' && *p <= 'Z') {
            *p += 'a' - 'A';
        } else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
            unsigned cp = lower2(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p[0] = (unsigned char)(0xC0 | (cp >> 6));
            p[1] = (unsigned char)(0x80 | (cp & 0x3F));
            p++;
        }
    }
}

// --- Search ----------------------------------------------------------------

static void search_text(carddav_xml_t *x, char c)
{
    fb_contact_search_t *s = (fb_contact_search_t *)x;
    if (s->field == F_NAME) {
        if (s->name_len < sizeof(s->name) - 1) s->name[s->name_len++] = c;
        else s->name_over = true;
    } else if (s->field == F_UID) {
        if (s->uid_len < sizeof(s->uid) - 1) s->uid[s->uid_len++] = c;
        else s->uid_over = true;
    } else if (s->field == F_NUMBER && !is_blank(c)) {
        if (c != '*') {
            s->external = true;
            s->field = F_NONE;
        } else if (++s->stars == 2) {
            s->internal = true;
            s->field = F_NONE;
        }
    }
}

static void contact_end(fb_contact_search_t *s)
{
    if (s->name_over) s->name_len = (uint8_t)whole_chars(s->name, s->name_len);
    s->name[s->name_len] = '\0';
    s->uid[s->uid_len] = '\0';
    trim(s->name);
    trim(s->uid);
    if (!s->name[0] || !s->uid[0] || s->uid_over) return;
    if (s->internal && !s->external) return;

    char folded[FB_CONTACT_NAME_CAP];
    memcpy(folded, s->name, sizeof(folded));
    lower(folded);
    if (!strstr(folded, s->query)) return;
    if (s->matches >= FB_CONTACT_MAX_MATCHES) {
        s->more = true;
        return;
    }
    s->matches++;
    s->on_match(s->uid, s->name, s->ctx);
}

static void search_tag(carddav_xml_t *x, bool close, bool self_closing)
{
    fb_contact_search_t *s = (fb_contact_search_t *)x;
    s->field = F_NONE;
    if (carddav_xml_is(x, "contact")) {
        if (close && s->in_contact) contact_end(s);
        s->in_contact = !close && !self_closing;
        s->name_len = s->uid_len = 0;
        s->name_over = s->uid_over = false;
        s->internal = s->external = false;
    } else if (carddav_xml_is(x, "phonebook")) {
        if (close || self_closing) s->saw_end = true;
    } else if (s->in_contact && !close && !self_closing) {
        if (carddav_xml_is(x, "realName")) {
            s->field = F_NAME;
            s->name_len = 0;
        } else if (carddav_xml_is(x, "uniqueid")) {
            s->field = F_UID;
            s->uid_len = 0;
        } else if (carddav_xml_is(x, "number")) {
            s->field = F_NUMBER;
            s->stars = 0;
        }
    }
}

bool fb_contact_search_init(fb_contact_search_t *s, const char *query,
                            fb_contact_match_fn on_match, void *ctx)
{
    memset(s, 0, sizeof(*s));
    if (strlen(query) >= sizeof(s->query)) return false;
    memcpy(s->query, query, strlen(query) + 1);
    trim(s->query);
    lower(s->query);
    carddav_xml_init(&s->x, search_tag, search_text);
    s->on_match = on_match;
    s->ctx = ctx;
    return s->query[0] != '\0';
}

bool fb_contact_search_feed(fb_contact_search_t *s, const char *data, size_t len)
{
    for (size_t i = 0; i < len && !s->saw_end && !s->more; i++) {
        carddav_xml_char(&s->x, data[i]);
    }
    return !s->saw_end && !s->more;
}

// --- Adding a number -------------------------------------------------------

typedef struct {
    carddav_xml_t x;                 // first, see carddav_xml.h
    const char *entry;
    const char *uid;
    const char *number;
    const char *dial_prefix;
    char   *name;                    // FB_CONTACT_NAME_CAP bytes
    size_t  name_len;
    bool    name_over;
    char    text[FB_CONTACT_NUMBER_CAP];  // of <uniqueid> or <number>
    size_t  text_len;
    bool    text_over;
    uint8_t field;
    // Offsets in the entry: the character being fed and the one after it, and
    // the last '<' and '/' read, which start and end the current tag.
    size_t  pos, next, lt, slash;
    size_t  from, to;                // where the number goes
    enum { P_NONE = 0, P_CONTACT, P_PERSON, P_EMPTY, P_TELEPHONY } place;
    bool    in_contact, complete, uid_ok, has_number;
    int     numbers;
    int     next_id;                 // above every id="…", at least the nid
    size_t  nid_from, nid_to;        // the value of <telephony nid="…">
} edit_t;

// Decodes one character of the escaped entry at entry[pos]; *next is the
// offset after it. An entity outside XML's own set stays as written.
static char unescape_char(const char *entry, size_t len, size_t pos, size_t *next)
{
    static const struct { const char *name; char c; } names[] = {
        { "&lt;", '<' }, { "&gt;", '>' }, { "&amp;", '&' }, { "&quot;", '"' },
        { "&apos;", '\'' }, { "&#34;", '"' }, { "&#39;", '\'' },
        { "&#10;", '\n' }, { "&#13;", '\r' }, { "&#9;", '\t' },
    };
    if (entry[pos] == '&') {
        for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
            size_t l = strlen(names[i].name);
            if (l <= len - pos && memcmp(entry + pos, names[i].name, l) == 0) {
                *next = pos + l;
                return names[i].c;
            }
        }
    }
    *next = pos + 1;
    return entry[pos];
}

// The value N of the attribute `want` ("id=") in the tag that ends at e->next,
// -1 if it has none. The digits are at [*from, *to).
static int tag_number(const edit_t *e, const char *want, size_t *from, size_t *to)
{
    const size_t want_len = strlen(want);
    size_t match = 0;        // characters of `want` seen after a blank
    bool blank = false;
    char quote = 0;          // the open quote of any attribute value
    int value = -1;
    bool in_id = false;
    for (size_t p = e->lt; p < e->next;) {
        size_t at = p;
        char c = unescape_char(e->entry, e->next, p, &p);
        if (quote) {
            if (c == quote) {
                *to = at;
                if (in_id) return value;
                quote = 0;
            } else if (in_id) {
                if (c < '0' || c > '9' || value > 9999) return -1;
                value = (value < 0 ? 0 : value) * 10 + (c - '0');
            }
            blank = false;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            in_id = match == want_len;
            *from = p;
            match = 0;
        } else if (match < want_len && c == want[match] && (match || blank)) {
            match++;
        } else {
            match = 0;
        }
        blank = is_blank(c);
    }
    return -1;
}

// Drops the separators people type: "0471 / 12-34 (5)".
static void bare_number(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    for (; *in && o + 1 < cap; in++) {
        if (!strchr(" -/().\t\r\n", *in)) out[o++] = *in;
    }
    out[o] = '\0';
}

static bool same_number(const char *a, const char *b, const char *dial_prefix)
{
    char bare_a[FB_CONTACT_NUMBER_CAP], bare_b[FB_CONTACT_NUMBER_CAP];
    char norm_a[FB_CONTACT_NUMBER_CAP], norm_b[FB_CONTACT_NUMBER_CAP];
    bare_number(a, bare_a, sizeof(bare_a));
    bare_number(b, bare_b, sizeof(bare_b));
    if (strcmp(bare_a, bare_b) == 0) return true;
    return phone_normalise(bare_a, norm_a, sizeof(norm_a), dial_prefix) == PHONE_RATEABLE
        && phone_normalise(bare_b, norm_b, sizeof(norm_b), dial_prefix) == PHONE_RATEABLE
        && strcmp(norm_a, norm_b) == 0;
}

static void edit_text(carddav_xml_t *x, char c)
{
    edit_t *e = (edit_t *)x;
    if (e->field == F_NAME) {
        if (e->name_len < FB_CONTACT_NAME_CAP - 1) e->name[e->name_len++] = c;
        else e->name_over = true;
    } else if (e->field != F_NONE) {
        if (e->text_len < sizeof(e->text) - 1) e->text[e->text_len++] = c;
        else e->text_over = true;
    }
}

// The number goes to [from, to), unless a better place is known already.
static void place(edit_t *e, int kind, size_t from, size_t to)
{
    if ((int)e->place >= kind) return;
    e->place = kind;
    e->from = from;
    e->to = to;
}

static void edit_tag(carddav_xml_t *x, bool close, bool self_closing)
{
    edit_t *e = (edit_t *)x;
    if (close && (e->field == F_UID || e->field == F_NUMBER)) {
        e->text[e->text_len] = '\0';
        trim(e->text);
        if (e->field == F_UID) {
            e->uid_ok = !e->text_over && strcmp(e->text, e->uid) == 0;
        } else if (!e->text_over && same_number(e->text, e->number, e->dial_prefix)) {
            e->has_number = true;
        }
    }
    e->field = F_NONE;
    e->text_len = 0;
    e->text_over = false;

    if (carddav_xml_is(x, "contact")) {
        if (close) {
            place(e, P_CONTACT, e->lt, e->lt);
            e->complete = e->in_contact;
        }
        e->in_contact = !close && !self_closing;
        return;
    }
    if (!e->in_contact) return;
    size_t from = 0, to = 0;
    if (carddav_xml_is(x, "person")) {
        if (close || self_closing) place(e, P_PERSON, e->next, e->next);
    } else if (carddav_xml_is(x, "telephony")) {
        if (close) {
            place(e, P_TELEPHONY, e->lt, e->lt);
            return;
        }
        int nid = tag_number(e, "nid=", &from, &to);
        if (nid >= 0 && e->nid_to == 0) {
            e->nid_from = from;
            e->nid_to = to;
            if (nid > e->next_id) e->next_id = nid;
        }
        if (self_closing) place(e, P_EMPTY, e->slash, e->next);
    } else if (carddav_xml_is(x, "number")) {
        if (close) return;
        e->numbers++;
        int id = tag_number(e, "id=", &from, &to);
        if (id >= e->next_id) e->next_id = id + 1;
        if (!self_closing) e->field = F_NUMBER;
    } else if (!close && !self_closing) {
        if (carddav_xml_is(x, "realName")) {
            e->field = F_NAME;
            e->name_len = 0;
        } else if (carddav_xml_is(x, "uniqueid")) {
            e->field = F_UID;
        }
    }
}

fb_contact_result_t fb_contact_add_number(const char *entry, size_t len,
                                          const char *uid, const char *number,
                                          const char *type, const char *dial_prefix,
                                          fb_contact_edit_t *edit)
{
    memset(edit, 0, sizeof(*edit));
    edit_t *e = calloc(1, sizeof(*e));   // the httpd stack is small
    if (!e) return FB_CONTACT_UNUSABLE;
    carddav_xml_init(&e->x, edit_tag, edit_text);
    e->entry = entry;
    e->uid = uid;
    e->number = number;
    e->dial_prefix = dial_prefix;
    e->name = edit->name;

    fb_contact_result_t result = FB_CONTACT_UNUSABLE;
    // A '<' that is not escaped: some other form than the one edited here.
    if (memchr(entry, '<', len)) goto done;
    while (e->pos < len) {
        char c = unescape_char(entry, len, e->pos, &e->next);
        if (c == '<') e->lt = e->pos;
        else if (c == '/') e->slash = e->pos;
        carddav_xml_char(&e->x, c);
        e->pos = e->next;
    }
    if (e->name_over) e->name_len = whole_chars(e->name, e->name_len);
    e->name[e->name_len] = '\0';
    trim(e->name);

    if (!e->complete || !e->uid_ok) goto done;
    // A <telephony> that never ends, or a second one: not an entry we know.
    if (e->nid_to > e->from) goto done;
    if (e->has_number) {
        result = FB_CONTACT_HAS_NUMBER;
        goto done;
    }

    const char *open = "", *close = "";
    if (e->place == P_EMPTY) {
        // <telephony …/>: the '/' and '>' become '>', the number, the end tag.
        open = "&gt;";
        close = "&lt;/telephony&gt;";
    } else if (e->place != P_TELEPHONY) {
        open = "&lt;telephony&gt;";
        close = "&lt;/telephony&gt;";
    }
    if (e->next_id < e->numbers) e->next_id = e->numbers;
    int n = snprintf(edit->insert, sizeof(edit->insert),
        "%s&lt;number type=&quot;%s&quot; prio=&quot;%d&quot; id=&quot;%d&quot;&gt;%s&lt;/number&gt;%s",
        open, type, e->numbers ? 0 : 1, e->next_id, number, close);
    if (n < 0 || (size_t)n >= sizeof(edit->insert)) goto done;
    edit->from = e->from;
    edit->to = e->to;
    // The box keeps the next free id in the nid.
    if (e->nid_to) {
        edit->nid_from = e->nid_from;
        edit->nid_to = e->nid_to;
        snprintf(edit->nid, sizeof(edit->nid), "%d", e->next_id + 1);
    }
    result = FB_CONTACT_EDIT;
done:
    free(e);
    return result;
}
