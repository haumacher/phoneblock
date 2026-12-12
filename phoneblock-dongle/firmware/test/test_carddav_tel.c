// Host tests for main/carddav_tel.{c,h} (#765): the TEL values of
// addressbook-query answers as PhoneBlock, Nextcloud (Sabre) and Radicale
// send them, fed whole, byte by byte, in chunks of every size and split in
// two at every position. All numbers are fictitious.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "carddav_tel.h"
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

// --- Fixtures --------------------------------------------------------------

// PhoneBlock (#866): default DAV namespace, "c:" for CardDAV, LF line ends,
// no line break after END:VCARD, a range entry, a block of three numbers and
// the publication contact without TEL.
static const char PHONEBLOCK[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<multistatus xmlns=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:carddav\""
    " xmlns:s=\"http://calendarserver.org/ns/\">"
    "<response><href>https://phoneblock.net/pb-test/contacts/addresses/alice/+49301</href>"
    "<propstat><prop><getetag>\"0123456789ab\"</getetag>"
    "<c:address-data>BEGIN:VCARD\nVERSION:3.0\nUID:+49301\nFN:SPAM: +49301...\n"
    "CATEGORIES:SPAM\nTEL;TYPE=WORK:+493011000\nTEL;TYPE=WORK:+493011001\n"
    "TEL;TYPE=WORK:+493011002\nEND:VCARD</c:address-data></prop>"
    "<status>HTTP/1.1 200 OK</status></propstat></response>"
    "<response><href>https://phoneblock.net/pb-test/contacts/addresses/alice/+4930888*</href>"
    "<propstat><prop><getetag>\"ba9876543210\"</getetag>"
    "<c:address-data>BEGIN:VCARD\nVERSION:3.0\nUID:+4930888*\nFN:SPAM: +4930888*\n"
    "CATEGORIES:SPAM\nTEL;TYPE=WORK:+4930888*\nEND:VCARD</c:address-data></prop>"
    "<status>HTTP/1.1 200 OK</status></propstat></response>"
    "<response><href>https://phoneblock.net/pb-test/contacts/addresses/alice/phoneblock-info</href>"
    "<propstat><prop><getetag>\"aaaaaaaaaaaa\"</getetag>"
    "<c:address-data>BEGIN:VCARD\nVERSION:3.0\nUID:phoneblock-info\n"
    "FN:PhoneBlock: Stand 11.12.2026\nN:PhoneBlock: Stand 11.12.2026;;;;\nEND:VCARD"
    "</c:address-data></prop><status>HTTP/1.1 200 OK</status></propstat></response>"
    "</multistatus>";

static const char *const PHONEBLOCK_TELS[] = {
    "+493011000", "+493011001", "+493011002", "+4930888*", NULL,
};

// Nextcloud (Sabre/DAV): prefixed elements, indentation, CR sent as &#13;,
// groups ("item1.TEL"), quoted parameters with ':' and ';', a folded TEL line,
// a PHOTO of several KB folded at 75 characters, an X-property whose name
// starts with TEL, a vCard 4 style TEL in lower case and a contact without TEL.
static char *nextcloud_fixture(void)
{
    static const char head[] =
        "<?xml version=\"1.0\"?>\n"
        "<d:multistatus xmlns:d=\"DAV:\" xmlns:s=\"http://sabredav.org/ns\""
        " xmlns:card=\"urn:ietf:params:xml:ns:carddav\" xmlns:oc=\"http://owncloud.org/ns\">\n"
        " <d:response>\n"
        "  <d:href>/remote.php/dav/addressbooks/users/alice/spam/a1.vcf</d:href>\n"
        "  <d:propstat>\n"
        "   <d:prop>\n"
        "    <card:address-data>BEGIN:VCARD&#13;\n"
        "VERSION:3.0&#13;\n"
        "PRODID:-//Sabre//Sabre VObject 4.5.4//EN&#13;\n"
        "UID:a1&#13;\n"
        "FN:Werbung &amp; Co&#13;\n"
        "item1.TEL;TYPE=CELL:+49 170 1234567&#13;\n"
        "item1.X-ABLABEL:Mobil&#13;\n"
        "TEL;TYPE=\"WORK,VOICE\";X-NOTE=\"a:b;c\":030 1234567&#13;\n"
        "TEL;TYPE=HOME:+49 30 12&#13;\n"
        " 34 568&#13;\n"
        "TELEX:999&#13;\n"
        "X-TELCO:0301234599&#13;\n"
        "PHOTO;ENCODING=b;TYPE=JPEG:";
    static const char tail[] =
        "&#13;\n"
        "tel;type=fax:+49 (0)30 1234569&#13;\n"
        "END:VCARD&#13;\n"
        "</card:address-data>\n"
        "   </d:prop>\n"
        "   <d:status>HTTP/1.1 200 OK</d:status>\n"
        "  </d:propstat>\n"
        " </d:response>\n"
        " <d:response>\n"
        "  <d:href>/remote.php/dav/addressbooks/users/alice/spam/a2.vcf</d:href>\n"
        "  <d:propstat>\n"
        "   <d:prop>\n"
        "    <card:address-data>BEGIN:VCARD&#13;\nVERSION:3.0&#13;\nUID:a2&#13;\n"
        "FN:Ohne Nummer&#13;\nEND:VCARD&#13;\n</card:address-data>\n"
        "   </d:prop>\n"
        "   <d:status>HTTP/1.1 200 OK</d:status>\n"
        "  </d:propstat>\n"
        " </d:response>\n"
        "</d:multistatus>\n";
    // ~5 KB of base64, folded every 75 characters (RFC 6350), with a fake
    // "TEL:" in the data that must not count: it is never at a line start.
    size_t photo_len = 5000;
    size_t cap = sizeof(head) + photo_len * 2 + sizeof(tail) + 64;
    char *buf = malloc(cap);
    size_t n = 0;
    memcpy(buf, head, sizeof(head) - 1);
    n += sizeof(head) - 1;
    static const char b64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < photo_len; i++) {
        if (i > 0 && i % 75 == 0) {
            memcpy(buf + n, "&#13;\n ", 7);
            n += 7;
        }
        if (i == 300) {
            memcpy(buf + n, "TEL:", 4);
            n += 4;
        }
        buf[n++] = b64[(i * 7) % 64];
    }
    memcpy(buf + n, tail, sizeof(tail));
    return buf;
}

static const char *const NEXTCLOUD_TELS[] = {
    "+49 170 1234567", "030 1234567", "+49 30 1234 568", "+49 (0)30 1234569", NULL,
};

// Radicale: single-quoted XML declaration, default namespace, CardDAV prefix
// "CR", the vCard in a CDATA section with raw CRLF, vCard 4 tel: URIs with
// VALUE=uri and URI parameters, "]]" inside the CDATA, a comment and an
// attribute with '>' in its value.
static const char RADICALE[] =
    "<?xml version='1.0' encoding='utf-8'?>\n"
    "<!-- served by a test double -->"
    "<multistatus xmlns=\"DAV:\" xmlns:CR=\"urn:ietf:params:xml:ns:carddav\">"
    "<response><href>/alice/spam/r1.vcf</href><propstat><prop>"
    "<CR:address-data content-type=\"text/vcard\" note='a>b'><![CDATA[BEGIN:VCARD\r\n"
    "VERSION:4.0\r\n"
    "UID:r1\r\n"
    "FN:Spam ]] Inc\r\n"
    "TEL;VALUE=uri;TYPE=work:tel:+49-30-1234570\r\n"
    "NOTE:a]]]b\r\n"
    "TEL;VALUE=uri:tel:+49-30-1234571;ext=12\r\n"
    "END:VCARD\r\n"
    "]]></CR:address-data></prop><status>HTTP/1.1 200 OK</status></propstat></response>"
    "<response><href>/alice/spam/r2.vcf</href><propstat><prop>"
    "<CR:address-data><![CDATA[BEGIN:VCARD\r\nVERSION:4.0\r\nUID:r2\r\n"
    "TEL:0301234572]]><![CDATA[\r\nEND:VCARD\r\n]]></CR:address-data>"
    "</prop><status>HTTP/1.1 200 OK</status></propstat></response>"
    "</multistatus>";

static const char *const RADICALE_TELS[] = {
    "tel:+49-30-1234570", "tel:+49-30-1234571;ext=12", "0301234572", NULL,
};

// Edge cases: a TEL value longer than the buffer (dropped, counted, the next
// one still read), CR-only line ends, entities in a TEL value, a self-closing
// <address-data/>, TEL text outside <address-data>, and a lone '&'.
static const char EDGES[] =
    "<D:multistatus xmlns:D=\"DAV:\" xmlns:C=\"urn:ietf:params:xml:ns:carddav\">"
    "<D:response><D:href>/x/TEL:+4930999</D:href><D:propstat><D:prop>"
    "<C:address-data/>"
    "<C:address-data>BEGIN:VCARD\rVERSION:3.0\r"
    "TEL:+49301234500000000000000000000000000000000000000000000000000000000000\r"
    "TEL:&#x2B;49&#32;30&#160;1234573\r"
    "NOTE:R&D & more\r"
    "TEL:0301234574\r"
    "END:VCARD\r</C:address-data>"
    "</D:prop></D:propstat></D:response></D:multistatus>";

static const char *const EDGES_TELS[] = {
    "+49 30\xC2\xA0" "1234573", "0301234574", NULL,
};

// --- Harness ---------------------------------------------------------------

typedef struct {
    char got[1024];
    strbuf_t sb;
} collect_t;

static void on_tel(const char *value, void *ctx)
{
    collect_t *c = ctx;
    sb_appendf(&c->sb, "%s|", value);
}

static void expected(const char *const *tels, char *out, size_t cap)
{
    strbuf_t sb = sb_init(out, cap);
    for (int i = 0; tels[i]; i++) sb_appendf(&sb, "%s|", tels[i]);
}

typedef struct {
    collect_t c;
    carddav_tel_t p;
} run_t;

static void run_begin(run_t *r)
{
    memset(&r->c, 0, sizeof(r->c));
    r->c.sb = sb_init(r->c.got, sizeof(r->c.got));
    carddav_tel_init(&r->p, on_tel, &r->c);
}

// Feeds `doc` split at the given positions (ascending, 0-terminated list).
static void feed_chunks(run_t *r, const char *doc, size_t len, size_t chunk)
{
    for (size_t off = 0; off < len; off += chunk) {
        size_t n = len - off < chunk ? len - off : chunk;
        carddav_tel_feed(&r->p, doc + off, n);
    }
    carddav_tel_finish(&r->p);
}

static void check_fixture(const char *name, const char *doc,
                          const char *const *tels, unsigned too_long)
{
    char want[1024];
    expected(tels, want, sizeof(want));
    size_t len = strlen(doc);
    unsigned want_n = 0;
    while (tels[want_n]) want_n++;

    // Whole and in chunks of every size (1 = byte by byte).
    int bad_chunk = 0;
    size_t first_bad = 0;
    for (size_t chunk = 1; chunk <= len; chunk++) {
        run_t r;
        run_begin(&r);
        feed_chunks(&r, doc, len, chunk);
        bool ok = strcmp(r.c.got, want) == 0 && r.p.tels == want_n
               && r.p.too_long == too_long && r.p.saw_multistatus && r.p.saw_end;
        if (!ok) {
            if (!bad_chunk) {
                first_bad = chunk;
                fprintf(stderr, "  %s chunk %zu: got '%s' tels=%u too_long=%u end=%d\n",
                        name, chunk, r.c.got, (unsigned)r.p.tels,
                        (unsigned)r.p.too_long, r.p.saw_end);
            }
            bad_chunk++;
        }
    }
    CHECK(bad_chunk == 0, "%s: %d of %zu chunk sizes wrong (first %zu)",
          name, bad_chunk, len, first_bad);

    // Split in two at every position.
    int bad_split = 0;
    size_t first_split = 0;
    for (size_t at = 0; at <= len; at++) {
        run_t r;
        run_begin(&r);
        carddav_tel_feed(&r.p, doc, at);
        carddav_tel_feed(&r.p, doc + at, len - at);
        carddav_tel_finish(&r.p);
        if (strcmp(r.c.got, want) != 0 || r.p.too_long != too_long || !r.p.saw_end) {
            if (!bad_split) first_split = at;
            bad_split++;
        }
    }
    CHECK(bad_split == 0, "%s: %d of %zu split positions wrong (first %zu)",
          name, bad_split, len + 1, first_split);
}

// --- Further checks --------------------------------------------------------

// An answer cut off mid-stream: no end of the multistatus, so the fetch
// treats it as failed (carddav_sync.c); nothing overflows on the way.
static void test_truncated(void)
{
    size_t len = strlen(PHONEBLOCK);
    int bad = 0;
    for (size_t cut = 0; cut < len; cut++) {
        run_t r;
        run_begin(&r);
        carddav_tel_feed(&r.p, PHONEBLOCK, cut);
        carddav_tel_finish(&r.p);
        if (r.p.saw_end) bad++;
    }
    CHECK(bad == 0, "truncated answer: %d cut positions read as complete", bad);
}

// No multistatus at all (an HTML login page behind a wrong URL).
static void test_not_dav(void)
{
    static const char html[] =
        "<!DOCTYPE html><html><body><p>TEL:+4930123</p>"
        "<address-data>TEL:+493012345</address-data></body></html>";
    run_t r;
    run_begin(&r);
    carddav_tel_feed(&r.p, html, strlen(html));
    carddav_tel_finish(&r.p);
    CHECK(!r.p.saw_multistatus && !r.p.saw_end, "HTML page is no multistatus");
}

// An empty address book: a complete multistatus without responses.
static void test_empty(void)
{
    static const char doc[] =
        "<multistatus xmlns=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:carddav\""
        " xmlns:s=\"http://calendarserver.org/ns/\"></multistatus>";
    run_t r;
    run_begin(&r);
    carddav_tel_feed(&r.p, doc, strlen(doc));
    carddav_tel_finish(&r.p);
    CHECK(r.p.saw_multistatus && r.p.saw_end && r.p.tels == 0,
          "empty address book: complete, no TEL");
}

// A huge single line — a 200 KB PHOTO without folding — and a 1000-character
// TEL line pass through the fixed buffers.
static void test_huge_lines(void)
{
    static const char head[] =
        "<multistatus xmlns=\"DAV:\"><response><propstat><prop>"
        "<address-data xmlns=\"urn:ietf:params:xml:ns:carddav\">BEGIN:VCARD\nPHOTO:";
    static const char mid[] = "\nTEL:";
    static const char tail[] = "\nTEL:+4930 1234575\nEND:VCARD\n</address-data>"
                               "</prop></propstat></response></multistatus>";
    run_t r;
    run_begin(&r);
    carddav_tel_feed(&r.p, head, strlen(head));
    char block[1000];
    memset(block, 'Q', sizeof(block));
    for (int i = 0; i < 200; i++) carddav_tel_feed(&r.p, block, sizeof(block));
    carddav_tel_feed(&r.p, mid, strlen(mid));
    memset(block, '1', sizeof(block));
    carddav_tel_feed(&r.p, block, sizeof(block));
    carddav_tel_feed(&r.p, tail, strlen(tail));
    carddav_tel_finish(&r.p);
    CHECK(strcmp(r.c.got, "+4930 1234575|") == 0 && r.p.too_long == 1 && r.p.saw_end,
          "huge lines: got '%s', too_long %u", r.c.got, (unsigned)r.p.too_long);
}

int main(void)
{
    check_fixture("phoneblock", PHONEBLOCK, PHONEBLOCK_TELS, 0);
    char *nc = nextcloud_fixture();
    check_fixture("nextcloud", nc, NEXTCLOUD_TELS, 0);
    free(nc);
    check_fixture("radicale", RADICALE, RADICALE_TELS, 0);
    check_fixture("edges", EDGES, EDGES_TELS, 1);
    test_truncated();
    test_not_dav();
    test_empty();
    test_huge_lines();
    printf("test_carddav_tel: %d tests, %d failures\n", g_tests, g_failures);
    return g_failures ? 1 : 0;
}
