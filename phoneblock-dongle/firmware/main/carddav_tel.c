// Implementation of carddav_tel.h: one character at a time through the XML
// layer, whose decoded text inside <address-data> drives the vCard layer.

#include "carddav_tel.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

enum {
    X_TEXT = 0,   // character data
    X_LT,         // after '<'
    X_TAG,        // in the tag name
    X_TAG_REST,   // after the tag name: attributes up to '>'
    X_BANG,       // after "<!": CDATA, comment or declaration
    X_COMMENT_OPEN, // after "<!-"
    X_COMMENT,    // up to "-->"
    X_CDATA,      // up to "]]>"
    X_PI,         // "<?…?>"
    X_DECL,       // "<!DOCTYPE…>" and the like, up to '>'
    X_ENTITY,     // after '&', up to ';'
};

enum {
    V_NAME = 0,   // group and property name
    V_PARAMS,     // TEL parameters, up to the ':' outside quotes
    V_VALUE,      // TEL value
    V_SKIP,       // the rest of any other line
};

static const char CDATA_OPEN[] = "[CDATA[";

// --- vCard layer -----------------------------------------------------------

static void line_reset(carddav_tel_t *p)
{
    p->vstate = V_NAME;
    p->name_len = 0;
    p->name_over = false;
    p->value_len = 0;
    p->value_over = false;
    p->quote = false;
}

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

static void line_end(carddav_tel_t *p)
{
    if (p->vstate == V_VALUE) {
        if (p->value_over) {
            p->too_long++;
        } else {
            size_t start = 0, end = p->value_len;
            while (start < end && is_blank(p->value[start])) start++;
            while (end > start && is_blank(p->value[end - 1])) end--;
            if (end > start) {
                memmove(p->value, p->value + start, end - start);
                p->value[end - start] = '\0';
                p->tels++;
                if (p->on_tel) p->on_tel(p->value, p->ctx);
            }
        }
    }
    line_reset(p);
}

static bool name_is_tel(const carddav_tel_t *p)
{
    return !p->name_over && p->name_len == 3
        && strncasecmp(p->name, "TEL", 3) == 0;
}

// One character of a logical (unfolded) line.
static void line_char(carddav_tel_t *p, char c)
{
    switch (p->vstate) {
    case V_NAME:
        if (c == '.') {
            // "item1.TEL": what came so far was the group.
            p->name_len = 0;
            p->name_over = false;
        } else if (c == ';' || c == ':') {
            if (!name_is_tel(p)) p->vstate = V_SKIP;
            else p->vstate = c == ':' ? V_VALUE : V_PARAMS;
        } else if (is_blank(c) && p->name_len == 0) {
            // Indentation before the first line of an <address-data>.
        } else if (p->name_len < sizeof(p->name)) {
            p->name[p->name_len++] = c;
        } else {
            p->name_over = true;
        }
        break;
    case V_PARAMS:
        if (c == '"') p->quote = !p->quote;
        else if (c == ':' && !p->quote) p->vstate = V_VALUE;
        break;
    case V_VALUE:
        // One byte stays free for the terminator.
        if (p->value_len < sizeof(p->value) - 1) p->value[p->value_len++] = c;
        else p->value_over = true;
        break;
    default:
        break;
    }
}

// One decoded character of <address-data> text.
static void vcard_char(carddav_tel_t *p, char c)
{
    if (c == '\r' || c == '\n') {
        if (c == '\n' && p->last_cr) {
            p->last_cr = false;          // CRLF: one break
            return;
        }
        if (p->eol_pending) line_end(p); // an empty line in between
        p->last_cr = c == '\r';
        p->eol_pending = true;
        return;
    }
    p->last_cr = false;
    if (p->eol_pending) {
        p->eol_pending = false;
        if (is_blank(c)) return;         // folded: the line goes on
        line_end(p);
    }
    line_char(p, c);
}

// End of an <address-data> element or of the input.
static void vcard_flush(carddav_tel_t *p)
{
    line_end(p);
    p->eol_pending = false;
    p->last_cr = false;
}

// --- XML layer -------------------------------------------------------------

static void text_char(carddav_tel_t *p, char c)
{
    if (p->in_data) vcard_char(p, c);
}

// Appends the UTF-8 encoding of `cp` to the text.
static void text_codepoint(carddav_tel_t *p, unsigned long cp)
{
    if (cp < 0x80) {
        text_char(p, (char)cp);
    } else if (cp < 0x800) {
        text_char(p, (char)(0xC0 | (cp >> 6)));
        text_char(p, (char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        text_char(p, (char)(0xE0 | (cp >> 12)));
        text_char(p, (char)(0x80 | ((cp >> 6) & 0x3F)));
        text_char(p, (char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x110000) {
        text_char(p, (char)(0xF0 | (cp >> 18)));
        text_char(p, (char)(0x80 | ((cp >> 12) & 0x3F)));
        text_char(p, (char)(0x80 | ((cp >> 6) & 0x3F)));
        text_char(p, (char)(0x80 | (cp & 0x3F)));
    }
}

// Decodes the entity collected in p->ent (without '&' and ';'). An unknown or
// malformed one is passed through as written.
static void entity_end(carddav_tel_t *p)
{
    p->ent[p->ent_len] = '\0';
    const char *e = p->ent;
    if (strcmp(e, "amp") == 0)       text_char(p, '&');
    else if (strcmp(e, "lt") == 0)   text_char(p, '<');
    else if (strcmp(e, "gt") == 0)   text_char(p, '>');
    else if (strcmp(e, "quot") == 0) text_char(p, '"');
    else if (strcmp(e, "apos") == 0) text_char(p, '\'');
    else if (e[0] == '#' && e[1] != '\0') {
        bool hex = e[1] == 'x' || e[1] == 'X';
        const char *digits = e + (hex ? 2 : 1);
        char *end = NULL;
        unsigned long cp = strtoul(digits, &end, hex ? 16 : 10);
        // strtoul() also takes a sign or blanks; a character reference doesn't.
        bool plain = *digits != '\0' && *digits != '-' && *digits != '+'
                  && !is_blank(*digits);
        if (plain && end && *end == '\0') {
            text_codepoint(p, cp);
        } else {
            goto raw;
        }
    } else {
        goto raw;
    }
    return;
raw:
    text_char(p, '&');
    for (const char *c = e; *c; c++) text_char(p, *c);
    text_char(p, ';');
}

static bool local_name_is(const carddav_tel_t *p, const char *want)
{
    if (p->tag_over) return false;
    const char *name = p->tag;
    const char *colon = memchr(p->tag, ':', p->tag_len);
    size_t len = p->tag_len;
    if (colon) {
        name = colon + 1;
        len = p->tag_len - (size_t)(name - p->tag);
    }
    return len == strlen(want) && strncasecmp(name, want, len) == 0;
}

// '>' closed a start or end tag.
static void tag_end(carddav_tel_t *p)
{
    bool self_closing = !p->tag_close && p->tag_last == '/';
    if (local_name_is(p, "address-data")) {
        if (p->tag_close) {
            vcard_flush(p);
            p->in_data = false;
        } else if (!self_closing) {
            vcard_flush(p);
            p->in_data = true;
        }
    } else if (local_name_is(p, "multistatus")) {
        if (p->tag_close) p->saw_end = p->saw_multistatus;
        else p->saw_multistatus = true;
    }
    p->xstate = X_TEXT;
}

static void tag_name_char(carddav_tel_t *p, char c)
{
    if (p->tag_len < sizeof(p->tag)) p->tag[p->tag_len++] = c;
    else p->tag_over = true;
}

static void xml_char(carddav_tel_t *p, char c)
{
    switch (p->xstate) {
    case X_TEXT:
        if (c == '<') {
            p->xstate = X_LT;
        } else if (c == '&') {
            p->xstate = X_ENTITY;
            p->ent_len = 0;
        } else {
            text_char(p, c);
        }
        break;

    case X_LT:
        p->tag_len = 0;
        p->tag_over = false;
        p->tag_close = false;
        p->tag_last = 0;
        p->tag_quote = 0;
        p->match = 0;
        if (c == '!') {
            p->xstate = X_BANG;
        } else if (c == '?') {
            p->xstate = X_PI;
        } else if (c == '/') {
            p->tag_close = true;
            p->xstate = X_TAG;
        } else {
            p->xstate = X_TAG;
            tag_name_char(p, c);
        }
        break;

    case X_TAG:
        if (c == '>') {
            tag_end(p);
        } else if (c == '/' || c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            p->tag_last = c == '/' ? '/' : 0;
            p->xstate = X_TAG_REST;
        } else {
            tag_name_char(p, c);
        }
        break;

    case X_TAG_REST:
        if (p->tag_quote) {
            if (c == p->tag_quote) p->tag_quote = 0;
            p->tag_last = c;
        } else if (c == '"' || c == '\'') {
            p->tag_quote = c;
            p->tag_last = c;
        } else if (c == '>') {
            tag_end(p);
        } else if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            p->tag_last = c;
        }
        break;

    case X_BANG:
        if (p->match == 0 && c == '-') {
            p->xstate = X_COMMENT_OPEN;
        } else if (c == CDATA_OPEN[p->match]) {
            if (++p->match == sizeof(CDATA_OPEN) - 1) {
                p->xstate = X_CDATA;
                p->match = 0;
            }
        } else {
            p->xstate = c == '>' ? X_TEXT : X_DECL;
        }
        break;

    case X_COMMENT_OPEN:
        p->match = 0;
        p->xstate = c == '-' ? X_COMMENT : (c == '>' ? X_TEXT : X_DECL);
        break;

    case X_COMMENT:
        if (c == '-') {
            if (p->match < 2) p->match++;
        } else if (c == '>' && p->match >= 2) {
            p->xstate = X_TEXT;
        } else {
            p->match = 0;
        }
        break;

    case X_CDATA:
        // `match` counts pending ']' that may start the closing "]]>".
        if (c == ']') {
            if (p->match == 2) text_char(p, ']');
            else p->match++;
        } else if (c == '>' && p->match == 2) {
            p->xstate = X_TEXT;
            p->match = 0;
        } else {
            while (p->match > 0) { text_char(p, ']'); p->match--; }
            text_char(p, c);
        }
        break;

    case X_PI:
        if (c == '>' && p->match) p->xstate = X_TEXT;
        else p->match = c == '?';
        break;

    case X_DECL:
        if (c == '>') p->xstate = X_TEXT;
        break;

    case X_ENTITY:
        if (c == ';') {
            entity_end(p);
            p->xstate = X_TEXT;
        } else if (p->ent_len < sizeof(p->ent) - 1 && c != '<' && c != '&') {
            p->ent[p->ent_len++] = c;
        } else {
            // Not an entity after all: pass the text on as written.
            text_char(p, '&');
            for (uint8_t i = 0; i < p->ent_len; i++) text_char(p, p->ent[i]);
            p->xstate = X_TEXT;
            xml_char(p, c);
        }
        break;

    default:
        p->xstate = X_TEXT;
        break;
    }
}

// --- Public API ------------------------------------------------------------

void carddav_tel_init(carddav_tel_t *p, carddav_tel_fn on_tel, void *ctx)
{
    memset(p, 0, sizeof(*p));
    p->on_tel = on_tel;
    p->ctx = ctx;
    line_reset(p);
}

void carddav_tel_feed(carddav_tel_t *p, const char *data, size_t len)
{
    for (size_t i = 0; i < len; i++) xml_char(p, data[i]);
}

void carddav_tel_finish(carddav_tel_t *p)
{
    if (p->in_data) vcard_flush(p);
}
