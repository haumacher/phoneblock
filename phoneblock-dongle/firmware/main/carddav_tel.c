// Implementation of carddav_tel.h: one character at a time through the XML
// layer (carddav_xml.h), whose decoded text inside <address-data> drives the
// vCard layer.

#include "carddav_tel.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

enum {
    V_NAME = 0,   // group and property name
    V_PARAMS,     // TEL parameters, up to the ':' outside quotes
    V_VALUE,      // TEL value
    V_SKIP,       // the rest of any other line
};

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

static void on_text(carddav_xml_t *x, char c)
{
    carddav_tel_t *p = (carddav_tel_t *)x;
    if (p->in_data) vcard_char(p, c);
}

static void on_tag(carddav_xml_t *x, bool close, bool self_closing)
{
    carddav_tel_t *p = (carddav_tel_t *)x;
    if (carddav_xml_is(x, "address-data")) {
        if (close) {
            vcard_flush(p);
            p->in_data = false;
        } else if (!self_closing) {
            vcard_flush(p);
            p->in_data = true;
        }
    } else if (carddav_xml_is(x, "multistatus")) {
        if (close) p->saw_end = p->saw_multistatus;
        else p->saw_multistatus = true;
    }
}

// --- Public API ------------------------------------------------------------

void carddav_tel_init(carddav_tel_t *p, carddav_tel_fn on_tel, void *ctx)
{
    memset(p, 0, sizeof(*p));
    carddav_xml_init(&p->x, on_tag, on_text);
    p->on_tel = on_tel;
    p->ctx = ctx;
    line_reset(p);
}

void carddav_tel_feed(carddav_tel_t *p, const char *data, size_t len)
{
    for (size_t i = 0; i < len; i++) carddav_xml_char(&p->x, data[i]);
}

void carddav_tel_finish(carddav_tel_t *p)
{
    if (p->in_data) vcard_flush(p);
}
