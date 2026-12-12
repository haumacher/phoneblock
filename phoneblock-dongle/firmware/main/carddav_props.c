// Implementation of carddav_props.h: the tags from the XML layer
// (carddav_xml.h) steer which href or display name its text goes into.

#include "carddav_props.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "strbuf.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

// Bits of carddav_props_t.in: 1 << E_* of the container elements below.
enum {
    IN_RESPONSE = 1,
    IN_PROPSTAT = 2,
    IN_RESTYPE  = 4,
    IN_CUP      = 8,    // current-user-principal
    IN_HOME     = 16,   // addressbook-home-set
};

static bool is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// --- Text targets ----------------------------------------------------------

static void text_begin(carddav_props_t *p, char *buf, size_t cap, bool href)
{
    p->text = buf;
    p->text_cap = (uint16_t)cap;
    p->text_len = 0;
    p->text_over = false;
    p->text_is_href = href;
    buf[0] = '\0';
}

static void text_end(carddav_props_t *p)
{
    char *t = p->text;
    if (!t) return;
    size_t len = p->text_len;
    while (len > 0 && is_space(t[len - 1])) len--;
    if (p->text_over) {
        if (p->text_is_href) {
            len = 0;                      // never an href in part
        } else {
            // Drop a multi-byte character the cut split.
            size_t lead = len;
            while (lead > 0 && ((unsigned char)t[lead - 1] & 0xC0) == 0x80) lead--;
            if (lead > 0) {
                unsigned char c = (unsigned char)t[lead - 1];
                size_t need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
                if (lead - 1 + need > len) len = lead - 1;
            }
        }
    }
    t[len] = '\0';
    p->text = NULL;
}

static void text_char(carddav_props_t *p, char c)
{
    if (!p->text) return;
    if (p->text_len == 0 && is_space(c)) return;    // leading blanks
    if (p->text_len + 1u < p->text_cap) p->text[p->text_len++] = c;
    else p->text_over = true;
}

// --- Tags ------------------------------------------------------------------

static void on_text(carddav_xml_t *x, char c)
{
    text_char((carddav_props_t *)x, c);
}

// The elements of interest; the containers' index is their bit in `in`.
enum { E_RESPONSE, E_PROPSTAT, E_RESTYPE, E_CUP, E_HOME,
       E_MULTISTATUS, E_HREF, E_DISPLAYNAME, E_ADDRESSBOOK, E_OTHER };
static const char *const ELEMENTS[] = {
    "response", "propstat", "resourcetype", "current-user-principal",
    "addressbook-home-set", "multistatus", "href", "displayname", "addressbook",
};

static void on_tag(carddav_xml_t *x, bool close, bool self_closing)
{
    carddav_props_t *p = (carddav_props_t *)x;
    int e = 0;
    while (e < E_OTHER && !carddav_xml_is(x, ELEMENTS[e])) e++;

    switch (e) {
    case E_MULTISTATUS:
        if (close) p->saw_end = p->saw_multistatus;
        else p->saw_multistatus = true;
        return;
    case E_RESPONSE:
        text_end(p);
        if (close) {
            if (p->in & IN_RESPONSE) {
                p->responses++;
                if (p->on_resp) p->on_resp(&p->r, p->ctx);
            }
            p->in = 0;
        } else if (!self_closing) {
            memset(&p->r, 0, sizeof(p->r));
            p->in = IN_RESPONSE;
        }
        return;
    default:
        break;
    }
    if (!(p->in & IN_RESPONSE)) return;

    switch (e) {
    case E_HREF: {
        text_end(p);
        if (close || self_closing) return;
        char *target = NULL;
        if (p->in & IN_CUP) target = p->r.principal;
        else if (p->in & IN_HOME) target = p->r.home;
        else if (!(p->in & IN_PROPSTAT)) target = p->r.href;
        // The first href of each kind counts.
        if (target && !target[0]) text_begin(p, target, CARDDAV_HREF_CAP, true);
        break;
    }
    case E_DISPLAYNAME:
        text_end(p);
        if (!close && !self_closing && (p->in & IN_PROPSTAT))
            text_begin(p, p->r.name, sizeof(p->r.name), false);
        break;
    case E_ADDRESSBOOK:
        if (!close && (p->in & IN_RESTYPE)) p->r.addressbook = true;
        break;
    case E_PROPSTAT: case E_RESTYPE: case E_CUP: case E_HOME:
        // A container: its bit is set between start and end tag.
        if (close) p->in &= (uint8_t)~(1u << e);
        else if (!self_closing) p->in |= (uint8_t)(1u << e);
        break;
    default:
        break;
    }
}

void carddav_props_init(carddav_props_t *p, carddav_resp_fn on_resp, void *ctx)
{
    memset(p, 0, sizeof(*p));
    carddav_xml_init(&p->x, on_tag, on_text);
    p->on_resp = on_resp;
    p->ctx = ctx;
}

void carddav_props_feed(carddav_props_t *p, const char *data, size_t len)
{
    for (size_t i = 0; i < len; i++) carddav_xml_char(&p->x, data[i]);
}

// --- URLs --------------------------------------------------------------------

typedef struct {
    bool        https;
    const char *host;       // without userinfo and port
    size_t      host_len;
    int         port;       // the scheme's default when absent
    const char *path;       // the rest after the authority ("" or "/…", "?…")
} url_parts_t;

static bool url_split(const char *url, url_parts_t *u)
{
    const char *a;
    if (strncasecmp(url, "https://", 8) == 0) {
        u->https = true;
        a = url + 8;
    } else if (strncasecmp(url, "http://", 7) == 0) {
        u->https = false;
        a = url + 7;
    } else {
        return false;
    }
    u->path = a + strcspn(a, "/?#");
    const char *at = NULL;
    for (const char *c = a; c < u->path; c++) if (*c == '@') at = c;
    if (at) a = at + 1;
    const char *end = u->path;
    const char *colon = NULL;
    if (*a == '[') {
        const char *rb = memchr(a, ']', (size_t)(end - a));
        if (!rb) return false;
        if (rb + 1 < end && rb[1] == ':') colon = rb + 1;
    } else {
        colon = memchr(a, ':', (size_t)(end - a));
    }
    u->host = a;
    u->host_len = (size_t)((colon ? colon : end) - a);
    u->port = u->https ? 443 : 80;
    if (colon && colon + 1 < end) u->port = atoi(colon + 1);
    return u->host_len > 0;
}

// Length of the directory part of `path` ("/a/b/c?q" → "/a/b/"), 0 when the
// path is empty.
static size_t dir_len(const char *path)
{
    size_t n = strcspn(path, "?#");
    while (n > 0 && path[n - 1] != '/') n--;
    return n;
}

// Appends scheme and authority of `base` (everything before its path).
static void put_origin(strbuf_t *sb, const char *base, const url_parts_t *b)
{
    sb_appendf(sb, "%.*s", (int)(b->path - base), base);
}

bool carddav_url_resolve(const char *base, const char *href,
                         char *out, size_t cap)
{
    url_parts_t b;
    if (!href || !href[0] || !url_split(base, &b)) return false;
    strbuf_t sb = sb_init(out, (int)cap);
    put_origin(&sb, base, &b);
    url_parts_t h;
    if (url_split(href, &h)) {
        sb_appendf(&sb, "%s", h.path[0] == '/' ? h.path : "/");
    } else if (href[0] == '/' && href[1] == '/') {
        const char *p = href + 2 + strcspn(href + 2, "/?#");
        sb_appendf(&sb, "%s", *p == '/' ? p : "/");
    } else if (href[0] == '/') {
        sb_appendf(&sb, "%s", href);
    } else {
        size_t d = dir_len(b.path);
        if (d == 0) sb_appendf(&sb, "/%s", href);
        else sb_appendf(&sb, "%.*s%s", (int)d, b.path, href);
    }
    return !sb.truncated;
}

bool carddav_url_redirect(const char *base, const char *location,
                          char *out, size_t cap)
{
    url_parts_t b, l;
    if (!location || !url_split(base, &b)) return false;
    if (!url_split(location, &l)) return carddav_url_resolve(base, location, out, cap);
    bool same_host = l.host_len == b.host_len
                  && strncasecmp(l.host, b.host, b.host_len) == 0;
    bool same_origin = l.https == b.https && l.port == b.port;
    bool upgrade = !b.https && l.https;
    if (!same_host || !(same_origin || upgrade)) return false;
    strbuf_t sb = sb_init(out, (int)cap);
    sb_appendf(&sb, "%s", location);
    return !sb.truncated;
}

bool carddav_url_well_known(const char *url, int n, char *out, size_t cap)
{
    url_parts_t u;
    if (!url_split(url, &u)) return false;
    size_t d = dir_len(u.path);
    bool root = d <= 1;
    if (n > 1 || (n == 1 && root)) return false;
    strbuf_t sb = sb_init(out, (int)cap);
    put_origin(&sb, url, &u);
    if (n == 0 && !root) sb_appendf(&sb, "%.*s", (int)d, u.path);
    else sb_appendf(&sb, "/");
    sb_appendf(&sb, ".well-known/carddav");
    return !sb.truncated;
}
