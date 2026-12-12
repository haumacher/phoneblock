// Implementation of carddav_xml.h.

#include "carddav_xml.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

enum {
    X_TEXT = 0,     // character data
    X_LT,           // after '<'
    X_TAG,          // in the tag name
    X_TAG_REST,     // after the tag name: attributes up to '>'
    X_BANG,         // after "<!": CDATA, comment or declaration
    X_COMMENT_OPEN, // after "<!-"
    X_COMMENT,      // up to "-->"
    X_CDATA,        // up to "]]>"
    X_PI,           // "<?…?>"
    X_DECL,         // "<!DOCTYPE…>" and the like, up to '>'
    X_ENTITY,       // after '&', up to ';'
};

static const char CDATA_OPEN[] = "[CDATA[";

static bool is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static void text(carddav_xml_t *x, char c)
{
    x->on_text(x, c);
}

// Appends the UTF-8 encoding of `cp`.
static void text_codepoint(carddav_xml_t *x, unsigned long cp)
{
    if (cp < 0x80) {
        text(x, (char)cp);
    } else if (cp < 0x800) {
        text(x, (char)(0xC0 | (cp >> 6)));
        text(x, (char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        text(x, (char)(0xE0 | (cp >> 12)));
        text(x, (char)(0x80 | ((cp >> 6) & 0x3F)));
        text(x, (char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x110000) {
        text(x, (char)(0xF0 | (cp >> 18)));
        text(x, (char)(0x80 | ((cp >> 12) & 0x3F)));
        text(x, (char)(0x80 | ((cp >> 6) & 0x3F)));
        text(x, (char)(0x80 | (cp & 0x3F)));
    }
}

// Decodes the entity collected in x->ent (without '&' and ';'). An unknown or
// malformed one is passed through as written.
static void entity_end(carddav_xml_t *x)
{
    x->ent[x->ent_len] = '\0';
    const char *e = x->ent;
    // Name, NUL, the character, NUL.
    static const char names[] = "amp\0&\0lt\0<\0gt\0>\0quot\0\"\0apos\0'";
    for (const char *n = names; n < names + sizeof(names) - 1;) {
        size_t l = strlen(n);
        if (strcmp(e, n) == 0) {
            text(x, n[l + 1]);
            return;
        }
        n += l + 3;
    }
    if (e[0] == '#' && e[1] != '\0') {
        bool hex = e[1] == 'x' || e[1] == 'X';
        const char *digits = e + (hex ? 2 : 1);
        char *end = NULL;
        unsigned long cp = strtoul(digits, &end, hex ? 16 : 10);
        // strtoul() also takes a sign or blanks; a character reference doesn't.
        if (*digits && *digits != '-' && *digits != '+' && !is_space(*digits)
                && end && *end == '\0') {
            text_codepoint(x, cp);
            return;
        }
    }
    text(x, '&');
    for (const char *c = e; *c; c++) text(x, *c);
    text(x, ';');
}

bool carddav_xml_is(const carddav_xml_t *x, const char *want)
{
    if (x->tag_over) return false;
    const char *name = x->tag;
    size_t len = x->tag_len;
    const char *colon = memchr(x->tag, ':', x->tag_len);
    if (colon) {
        name = colon + 1;
        len = x->tag_len - (size_t)(name - x->tag);
    }
    return len == strlen(want) && strncasecmp(name, want, len) == 0;
}

// '>' closed a start or end tag.
static void tag_end(carddav_xml_t *x)
{
    x->state = X_TEXT;
    x->on_tag(x, x->tag_close, !x->tag_close && x->tag_last == '/');
}

static void tag_name_char(carddav_xml_t *x, char c)
{
    if (x->tag_len < sizeof(x->tag)) x->tag[x->tag_len++] = c;
    else x->tag_over = true;
}

void carddav_xml_char(carddav_xml_t *x, char c)
{
    switch (x->state) {
    case X_TEXT:
        if (c == '<') {
            x->state = X_LT;
        } else if (c == '&') {
            x->state = X_ENTITY;
            x->ent_len = 0;
        } else {
            text(x, c);
        }
        break;

    case X_LT:
        x->tag_len = 0;
        x->tag_over = false;
        x->tag_close = false;
        x->tag_last = 0;
        x->tag_quote = 0;
        x->match = 0;
        if (c == '!') {
            x->state = X_BANG;
        } else if (c == '?') {
            x->state = X_PI;
        } else if (c == '/') {
            x->tag_close = true;
            x->state = X_TAG;
        } else {
            x->state = X_TAG;
            tag_name_char(x, c);
        }
        break;

    case X_TAG:
        if (c == '>') {
            tag_end(x);
        } else if (c == '/' || is_space(c)) {
            x->tag_last = c == '/' ? '/' : 0;
            x->state = X_TAG_REST;
        } else {
            tag_name_char(x, c);
        }
        break;

    case X_TAG_REST:
        if (x->tag_quote) {
            if (c == x->tag_quote) x->tag_quote = 0;
            x->tag_last = c;
        } else if (c == '"' || c == '\'') {
            x->tag_quote = c;
            x->tag_last = c;
        } else if (c == '>') {
            tag_end(x);
        } else if (!is_space(c)) {
            x->tag_last = c;
        }
        break;

    case X_BANG:
        if (x->match == 0 && c == '-') {
            x->state = X_COMMENT_OPEN;
        } else if (c == CDATA_OPEN[x->match]) {
            if (++x->match == sizeof(CDATA_OPEN) - 1) {
                x->state = X_CDATA;
                x->match = 0;
            }
        } else {
            x->state = c == '>' ? X_TEXT : X_DECL;
        }
        break;

    case X_COMMENT_OPEN:
        x->match = 0;
        x->state = c == '-' ? X_COMMENT : (c == '>' ? X_TEXT : X_DECL);
        break;

    case X_COMMENT:
        if (c == '-') {
            if (x->match < 2) x->match++;
        } else if (c == '>' && x->match >= 2) {
            x->state = X_TEXT;
        } else {
            x->match = 0;
        }
        break;

    case X_CDATA:
        // `match` counts pending ']' that may start the closing "]]>".
        if (c == ']') {
            if (x->match == 2) text(x, ']');
            else x->match++;
        } else if (c == '>' && x->match == 2) {
            x->state = X_TEXT;
            x->match = 0;
        } else {
            while (x->match > 0) { text(x, ']'); x->match--; }
            text(x, c);
        }
        break;

    case X_PI:
        if (c == '>' && x->match) x->state = X_TEXT;
        else x->match = c == '?';
        break;

    case X_DECL:
        if (c == '>') x->state = X_TEXT;
        break;

    case X_ENTITY:
        if (c == ';') {
            entity_end(x);
            x->state = X_TEXT;
        } else if (x->ent_len < sizeof(x->ent) - 1 && c != '<' && c != '&') {
            x->ent[x->ent_len++] = c;
        } else {
            // Not an entity after all: pass the text on as written.
            text(x, '&');
            for (uint8_t i = 0; i < x->ent_len; i++) text(x, x->ent[i]);
            x->state = X_TEXT;
            carddav_xml_char(x, c);
        }
        break;

    default:
        x->state = X_TEXT;
        break;
    }
}

void carddav_xml_init(carddav_xml_t *x, carddav_xml_tag_fn on_tag,
                      carddav_xml_text_fn on_text)
{
    memset(x, 0, sizeof(*x));
    x->on_tag = on_tag;
    x->on_text = on_text;
}
