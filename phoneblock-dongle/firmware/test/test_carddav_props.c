// Host tests for main/carddav_props.{c,h} (#765 discovery): the properties
// the address book discovery reads from PROPFIND answers as PhoneBlock,
// Nextcloud (Sabre) and Radicale send them — any namespace prefix, entities,
// CDATA, comments — fed whole, byte by byte and split in two at every
// position; and the URL arithmetic (href resolution, redirects, well-known
// URLs). Users and hosts are synthetic.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "carddav_props.h"
#include "strbuf.h"

static int g_tests, g_failures;

#define CHECK(cond, ...) do {                                  \
    g_tests++;                                                 \
    if (!(cond)) {                                             \
        g_failures++;                                          \
        fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);   \
        fprintf(stderr, __VA_ARGS__);                          \
        fprintf(stderr, "\n");                                 \
    }                                                          \
} while (0)

// --- Fixtures ----------------------------------------------------------------

// PhoneBlock (CardDavServlet / Resource.fillProperty): DAV: as the default
// namespace, "card:" for CardDAV, absolute hrefs with the public server name,
// one propstat per property, 404 propstats empty. The root with the
// principal, the principal with the home set, the address book (whose home
// set is the book itself) with one card.
static const char PB_ROOT[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<multistatus xmlns=\"DAV:\" xmlns:card=\"urn:ietf:params:xml:ns:carddav\""
    " xmlns:cs=\"http://calendarserver.org/ns/\">"
    "<response><href>https://phoneblock.net/pb-test/contacts/</href>"
    "<propstat><prop><resourcetype></resourcetype></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><displayname></displayname></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><current-user-principal>"
    "<href>https://phoneblock.net/pb-test/contacts/principals/alice</href>"
    "</current-user-principal></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop></prop><status>HTTP/1.1 404 Not Found</status></propstat>"
    "</response></multistatus>";

static const char PB_PRINCIPAL[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<multistatus xmlns=\"DAV:\" xmlns:card=\"urn:ietf:params:xml:ns:carddav\">"
    "<response><href>https://phoneblock.net/pb-test/contacts/principals/alice</href>"
    "<propstat><prop><resourcetype/></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><displayname>alice</displayname></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><current-user-principal>"
    "<href>https://phoneblock.net/pb-test/contacts/principals/alice</href>"
    "</current-user-principal></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><card:addressbook-home-set>"
    "<href>https://phoneblock.net/pb-test/contacts/addresses/alice/</href>"
    "</card:addressbook-home-set></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "</response></multistatus>";

static const char PB_BOOK[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<multistatus xmlns=\"DAV:\" xmlns:card=\"urn:ietf:params:xml:ns:carddav\">"
    "<response><href>https://phoneblock.net/pb-test/contacts/addresses/alice/</href>"
    "<propstat><prop><resourcetype><collection/><card:addressbook/></resourcetype></prop>"
    "<status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><displayname>BLOCKLIST</displayname></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "</response>"
    "<response><href>https://phoneblock.net/pb-test/contacts/addresses/alice/+49301</href>"
    "<propstat><prop><resourcetype/></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><displayname>+49301</displayname></prop><status>HTTP/1.1 200 OK</status></propstat>"
    "</response></multistatus>";

// Nextcloud (Sabre/DAV): "d:" and "card:" prefixes, indentation, relative
// hrefs, all found properties in one propstat and the missing ones in a 404
// propstat. The home of alice with the two address books "contacts" and
// "spam", the system address book "z-server-generated--system" as a plain
// collection (as some versions list it), and an entity in a display name.
static const char NC_HOME[] =
    "<?xml version=\"1.0\"?>\n"
    "<d:multistatus xmlns:d=\"DAV:\" xmlns:s=\"http://sabredav.org/ns\""
    " xmlns:card=\"urn:ietf:params:xml:ns:carddav\" xmlns:oc=\"http://owncloud.org/ns\">\n"
    " <d:response>\n  <d:href>/remote.php/dav/addressbooks/users/alice/</d:href>\n"
    "  <d:propstat>\n   <d:prop>\n    <d:resourcetype>\n     <d:collection/>\n    </d:resourcetype>\n"
    "   </d:prop>\n   <d:status>HTTP/1.1 200 OK</d:status>\n  </d:propstat>\n"
    "  <d:propstat>\n   <d:prop>\n    <d:displayname/>\n    <d:current-user-principal/>\n"
    "    <card:addressbook-home-set/>\n   </d:prop>\n"
    "   <d:status>HTTP/1.1 404 Not Found</d:status>\n  </d:propstat>\n </d:response>\n"
    " <d:response>\n  <d:href>/remote.php/dav/addressbooks/users/alice/contacts/</d:href>\n"
    "  <d:propstat>\n   <d:prop>\n"
    "    <d:resourcetype><d:collection/><card:addressbook/></d:resourcetype>\n"
    "    <d:displayname>Kontakte</d:displayname>\n"
    "    <d:current-user-principal><d:href>/remote.php/dav/principals/users/alice/</d:href>"
    "</d:current-user-principal>\n"
    "   </d:prop>\n   <d:status>HTTP/1.1 200 OK</d:status>\n  </d:propstat>\n </d:response>\n"
    " <d:response>\n  <d:href>/remote.php/dav/addressbooks/users/alice/spam/</d:href>\n"
    "  <d:propstat>\n   <d:prop>\n"
    "    <d:resourcetype><d:collection/><card:addressbook/></d:resourcetype>\n"
    "    <d:displayname>Spam &amp; Werbung</d:displayname>\n"
    "   </d:prop>\n   <d:status>HTTP/1.1 200 OK</d:status>\n  </d:propstat>\n </d:response>\n"
    " <d:response>\n  <d:href>/remote.php/dav/addressbooks/users/alice/z-server-generated--system/</d:href>\n"
    "  <d:propstat>\n   <d:prop>\n    <d:resourcetype><d:collection/></d:resourcetype>\n"
    "   </d:prop>\n   <d:status>HTTP/1.1 200 OK</d:status>\n  </d:propstat>\n </d:response>\n"
    "</d:multistatus>\n";

// Radicale: default namespace DAV:, "CR:" for CardDAV declared on the
// element, the principal as its own home, an address book with a UUID name
// and its display name in CDATA, a comment and a processing instruction.
static const char RADICALE_HOME[] =
    "<?xml version='1.0' encoding='utf-8'?>\n"
    "<!-- Radicale -->"
    "<multistatus xmlns=\"DAV:\" xmlns:CR=\"urn:ietf:params:xml:ns:carddav\">"
    "<response><href>/alice/</href><propstat><prop>"
    "<resourcetype><principal /><collection /></resourcetype>"
    "<current-user-principal><href>/alice/</href></current-user-principal>"
    "<CR:addressbook-home-set><href>/alice/</href></CR:addressbook-home-set>"
    "</prop><status>HTTP/1.1 200 OK</status></propstat>"
    "<propstat><prop><displayname /></prop><status>HTTP/1.1 404 Not Found</status></propstat>"
    "</response>"
    "<response><href>/alice/00000000-0000-4000-8000-000000000000/</href><propstat><prop>"
    "<resourcetype><CR:addressbook xmlns:CR=\"urn:ietf:params:xml:ns:carddav\"/><collection/></resourcetype>"
    "<displayname><![CDATA[Gesperrt <privat>]]></displayname><?pi x?>"
    "</prop><status>HTTP/1.1 200 OK</status></propstat></response>"
    "</multistatus>";

// --- Harness -----------------------------------------------------------------

typedef struct {
    char    out[2048];
    strbuf_t sb;
} collect_t;

static void on_resp(const carddav_resp_t *r, void *ctx)
{
    collect_t *c = ctx;
    sb_appendf(&c->sb, "%s|%d|%s|%s|%s\n", r->href, r->addressbook, r->name,
               r->principal, r->home);
}

// Feeds `doc` in two pieces split at `at` (or byte by byte with at == -1).
static void parse(const char *doc, long at, collect_t *c, carddav_props_t *p)
{
    c->sb = sb_init(c->out, sizeof(c->out));
    carddav_props_init(p, on_resp, c);
    size_t len = strlen(doc);
    if (at < 0) {
        for (size_t i = 0; i < len; i++) carddav_props_feed(p, doc + i, 1);
    } else {
        carddav_props_feed(p, doc, (size_t)at);
        carddav_props_feed(p, doc + at, len - (size_t)at);
    }
}

static void expect(const char *name, const char *doc, const char *want)
{
    carddav_props_t *p = malloc(sizeof(*p));
    collect_t *c = malloc(sizeof(*c));
    parse(doc, (long)strlen(doc), c, p);
    CHECK(strcmp(c->out, want) == 0, "%s:\n got  %s\n want %s", name, c->out, want);
    CHECK(p->saw_multistatus && p->saw_end, "%s: complete multistatus", name);

    parse(doc, -1, c, p);
    CHECK(strcmp(c->out, want) == 0, "%s byte by byte: %s", name, c->out);

    size_t len = strlen(doc);
    int bad = 0;
    size_t first = 0;
    for (size_t at = 0; at <= len; at++) {
        parse(doc, (long)at, c, p);
        if (strcmp(c->out, want) != 0 || !p->saw_end) {
            if (!bad) first = at;
            bad++;
        }
    }
    CHECK(bad == 0, "%s: %d of %zu split positions wrong (first %zu)", name, bad,
          len + 1, first);
    free(c);
    free(p);
}

// --- Extractor ---------------------------------------------------------------

static void test_servers(void)
{
    expect("PhoneBlock root", PB_ROOT,
           "https://phoneblock.net/pb-test/contacts/|0||"
           "https://phoneblock.net/pb-test/contacts/principals/alice|\n");
    expect("PhoneBlock principal", PB_PRINCIPAL,
           "https://phoneblock.net/pb-test/contacts/principals/alice|0|alice|"
           "https://phoneblock.net/pb-test/contacts/principals/alice|"
           "https://phoneblock.net/pb-test/contacts/addresses/alice/\n");
    expect("PhoneBlock address book", PB_BOOK,
           "https://phoneblock.net/pb-test/contacts/addresses/alice/|1|BLOCKLIST||\n"
           "https://phoneblock.net/pb-test/contacts/addresses/alice/+49301|0|+49301||\n");
    expect("Nextcloud home", NC_HOME,
           "/remote.php/dav/addressbooks/users/alice/|0|||\n"
           "/remote.php/dav/addressbooks/users/alice/contacts/|1|Kontakte|"
           "/remote.php/dav/principals/users/alice/|\n"
           "/remote.php/dav/addressbooks/users/alice/spam/|1|Spam & Werbung||\n"
           "/remote.php/dav/addressbooks/users/alice/z-server-generated--system/|0|||\n");
    expect("Radicale home", RADICALE_HOME,
           "/alice/|0||/alice/|/alice/\n"
           "/alice/00000000-0000-4000-8000-000000000000/|1|Gesperrt <privat>||\n");
}

static void test_edges(void)
{
    // Not a multistatus at all.
    carddav_props_t *p = malloc(sizeof(*p));
    collect_t *c = malloc(sizeof(*c));
    parse("<!DOCTYPE html><html><body><a href=\"x\">Login</a></body></html>", 10, c, p);
    CHECK(!p->saw_multistatus && p->responses == 0 && c->out[0] == '\0', "HTML page");

    // Cut short: no end.
    parse("<d:multistatus xmlns:d=\"DAV:\"><d:response><d:href>/a/</d:href>", 5, c, p);
    CHECK(p->saw_multistatus && !p->saw_end && p->responses == 0, "cut short");

    // An href over the cap is dropped, never kept in part; a long display
    // name is cut at a character boundary ("ä" is two bytes).
    static char doc[1024];
    strbuf_t sb = sb_init(doc, sizeof(doc));
    sb_appendf(&sb, "<multistatus xmlns=\"DAV:\"><response><href>/");
    for (int i = 0; i < CARDDAV_HREF_CAP; i++) sb_appendf(&sb, "a");
    sb_appendf(&sb, "/</href><propstat><prop><displayname>x");
    for (int i = 0; i < CARDDAV_NAME_CAP; i++) sb_appendf(&sb, "\xc3\xa4");
    sb_appendf(&sb, "</displayname><resourcetype><addressbook/></resourcetype>"
               "</prop></propstat></response></multistatus>");
    parse(doc, 77, c, p);
    char want[256];
    strbuf_t w = sb_init(want, sizeof(want));
    sb_appendf(&w, "|1|x");
    for (int i = 0; i < (CARDDAV_NAME_CAP - 2) / 2; i++) sb_appendf(&w, "\xc3\xa4");
    sb_appendf(&w, "||\n");
    CHECK(strcmp(c->out, want) == 0, "over-long href dropped, name cut: %s", c->out);

    // addressbook outside resourcetype, hrefs outside the response, a
    // numeric reference, unknown entity kept as written.
    parse("<multistatus xmlns=\"DAV:\"><href>/x/</href><response>"
          "<href> /a&#x2F;b&#47;c&nbsp; </href><propstat><prop><addressbook/>"
          "<owner><href>/other/</href></owner></prop></propstat></response></multistatus>",
          30, c, p);
    CHECK(strcmp(c->out, "/a/b/c&nbsp;|0|||\n") == 0, "outside resourcetype: %s", c->out);
    free(c);
    free(p);
}

// --- URLs --------------------------------------------------------------------

static void expect_resolve(const char *base, const char *href, const char *want)
{
    char out[CARDDAV_HREF_CAP];
    bool ok = carddav_url_resolve(base, href, out, sizeof(out));
    CHECK(want ? ok && strcmp(out, want) == 0 : !ok, "resolve(%s, %s) = %s (want %s)",
          base, href, ok ? out : "-", want ? want : "-");
}

static void expect_redirect(const char *base, const char *loc, const char *want)
{
    char out[CARDDAV_HREF_CAP];
    bool ok = carddav_url_redirect(base, loc, out, sizeof(out));
    CHECK(want ? ok && strcmp(out, want) == 0 : !ok, "redirect(%s, %s) = %s (want %s)",
          base, loc, ok ? out : "-", want ? want : "-");
}

static void test_urls(void)
{
    // Absolute hrefs contribute their path only.
    expect_resolve("http://localhost:8080/pb-test/contacts/",
                   "https://phoneblock.net/pb-test/contacts/principals/alice",
                   "http://localhost:8080/pb-test/contacts/principals/alice");
    expect_resolve("https://cloud.example.org/remote.php/dav/",
                   "/remote.php/dav/principals/users/alice/",
                   "https://cloud.example.org/remote.php/dav/principals/users/alice/");
    expect_resolve("http://192.168.178.10:5232/alice/", "00000000-0000-4000-8000-000000000000/",
                   "http://192.168.178.10:5232/alice/00000000-0000-4000-8000-000000000000/");
    expect_resolve("https://dav.example.org/a/b?x=1", "c/", "https://dav.example.org/a/c/");
    expect_resolve("https://dav.example.org", "c/", "https://dav.example.org/c/");
    expect_resolve("https://alice@dav.example.org:8443/a/", "//evil.example.net/x/",
                   "https://alice@dav.example.org:8443/x/");
    expect_resolve("https://dav.example.org/", "https://evil.example.net", "https://dav.example.org/");
    expect_resolve("https://[2001:db8::1]:8443/a/", "/b/", "https://[2001:db8::1]:8443/b/");
    expect_resolve("ftp://dav.example.org/", "/b/", NULL);
    expect_resolve("https://dav.example.org/", "", NULL);

    char longhref[300];
    memset(longhref, 'a', sizeof(longhref) - 1);
    longhref[0] = '/';
    longhref[sizeof(longhref) - 1] = '\0';
    expect_resolve("https://dav.example.org/", longhref, NULL);

    // Redirects: same origin, relative, upgrade; refused elsewhere.
    expect_redirect("https://phoneblock.net/pb-test/.well-known/carddav", "/pb-test/contacts/",
                    "https://phoneblock.net/pb-test/contacts/");
    expect_redirect("https://cloud.example.org/.well-known/carddav",
                    "https://cloud.example.org:443/remote.php/dav/",
                    "https://cloud.example.org:443/remote.php/dav/");
    expect_redirect("https://Cloud.Example.org/a", "https://cloud.example.org/b",
                    "https://cloud.example.org/b");
    expect_redirect("http://cloud.example.org/a", "https://cloud.example.org/b",
                    "https://cloud.example.org/b");
    expect_redirect("https://cloud.example.org/a", "http://cloud.example.org/b", NULL);
    expect_redirect("https://cloud.example.org/a", "https://login.example.net/b", NULL);
    expect_redirect("https://cloud.example.org/a", "https://cloud.example.org:8443/b", NULL);
    expect_redirect("http://192.168.178.10:5232/a", "http://192.168.178.10/b", NULL);

    // Well-known URLs.
    char out[CARDDAV_HREF_CAP];
    CHECK(carddav_url_well_known("https://phoneblock.net/pb-test/", 0, out, sizeof(out))
          && strcmp(out, "https://phoneblock.net/pb-test/.well-known/carddav") == 0,
          "well-known below the path: %s", out);
    CHECK(carddav_url_well_known("https://phoneblock.net/pb-test/", 1, out, sizeof(out))
          && strcmp(out, "https://phoneblock.net/.well-known/carddav") == 0,
          "well-known at the root: %s", out);
    CHECK(!carddav_url_well_known("https://phoneblock.net/pb-test/", 2, out, sizeof(out)),
          "no third candidate");
    CHECK(carddav_url_well_known("https://cloud.example.org", 0, out, sizeof(out))
          && strcmp(out, "https://cloud.example.org/.well-known/carddav") == 0
          && !carddav_url_well_known("https://cloud.example.org/", 1, out, sizeof(out)),
          "bare host: the root only (%s)", out);
}

int main(void)
{
    test_servers();
    test_edges();
    test_urls();
    printf("test_carddav_props: %d tests, %d failures\n", g_tests, g_failures);
    return g_failures ? 1 : 0;
}
