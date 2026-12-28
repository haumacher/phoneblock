// Host tests for main/fb_contact.{c,h} (#918): finding contacts by a part of
// their name in a phone book fed in chunks of every size, and adding a number
// to an entry without touching anything else. The entry layout (escaping,
// line breaks inside tags, attribute order) is that of a FRITZ!Box 7490;
// names and numbers are fictitious.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fb_contact.h"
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

// --- Search ----------------------------------------------------------------

#define CONTACT(uid, name) \
    "<contact>\n<category>0</category>\n<person>\n<realName>" name "</realName>\n</person>\n" \
    "<uniqueid>" uid "</uniqueid>\n<telephony>\n<services>\n</services>\n\n" \
    "<number type=\"home\" vanity=\"\" prio=\"1\">0301234567</number>\n</telephony>\n</contact>\n"

// The box's own entry of a handset: it cannot be fetched by its ID.
#define INTERNAL(uid, name, number, more) \
    "<contact><person><realName>" name "</realName></person><uniqueid>" uid "</uniqueid>" \
    "<telephony><number type=\"intern\" prio=\"1\">" number "</number>" more "</telephony></contact>\n"

static const char BOOK[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<phonebooks>\n"
    "<!-- id:0 , name: <contact> -->\n<phonebook owner=\"1\" name=\"Telefonbuch\">\n"
    "<timestamp>1798017288</timestamp>\n"
    CONTACT("11", "Jane Doe")
    CONTACT("12", "MÜLLER &amp; Söhne")
    CONTACT("13", "Max Müller")
    CONTACT("14", "Łukasz Żak")
    CONTACT("15", "ΆΝΝΑ Παπαδοπούλου")
    CONTACT("16", "Юлія Ґудзь")
    "<contact><category /><uniqueid>17</uniqueid><person><realName/></person></contact>\n"
    "<contact><person><realName>No ID Jane</realName></person></contact>\n"
    INTERNAL("20", "Handset Jane (internal)", "**610", "")
    INTERNAL("21", "Handset Jane 2", "\n **611", "<number type=\"memo\">**600</number>")
    INTERNAL("22", "Mixed", "**612", "<number type=\"home\">0301234567</number>")
    INTERNAL("23", "Mixed 2", "0301234567", "<number type=\"intern\">**613</number>")
    INTERNAL("24", "Star code", "*21*0301234567#", "")
    "</phonebook></phonebooks>\n";

typedef struct { char text[2048]; strbuf_t sb; } found_t;

static void on_match(const char *uid, const char *name, void *ctx)
{
    found_t *f = ctx;
    sb_appendf(&f->sb, "%s=%s;", uid, name);
}

static fb_contact_search_t s_search;

static const char *search(const char *book, const char *query, size_t chunk)
{
    static found_t f;
    f.sb = sb_init(f.text, sizeof(f.text));
    f.text[0] = '\0';
    if (!fb_contact_search_init(&s_search, query, on_match, &f)) return "(refused)";
    size_t len = strlen(book);
    for (size_t i = 0; i < len; i += chunk) {
        size_t n = len - i < chunk ? len - i : chunk;
        if (!fb_contact_search_feed(&s_search, book + i, n)) break;
    }
    return f.text;
}

static void test_search(void)
{
    static const struct { const char *query, *want; } cases[] = {
        { "jane",        "11=Jane Doe;" },
        { "  DOE ",      "11=Jane Doe;" },
        { "e d",         "11=Jane Doe;" },
        { "müller",      "12=MÜLLER & Söhne;13=Max Müller;" },
        { "ÜLL",         "12=MÜLLER & Söhne;13=Max Müller;" },
        { "& s",         "12=MÜLLER & Söhne;" },
        { "amp",         "" },
        { "łuk",         "14=Łukasz Żak;" },
        { "ŻAK",         "14=Łukasz Żak;" },
        { "άννα",        "15=ΆΝΝΑ Παπαδοπούλου;" },
        { "ΠΑΠΑ",        "15=ΆΝΝΑ Παπαδοπούλου;" },
        { "юЛІЯ ґ",      "16=Юлія Ґудзь;" },
        { "handset",     "" },
        { "mixed",       "22=Mixed;23=Mixed 2;" },
        { "star",        "24=Star code;" },
        { "Telefonbuch", "" },
        { "0301234567",  "" },
        { "",            "(refused)" },
        { " \t ",        "(refused)" },
        { "123456789012345678901234567890123456789012345678", "(refused)" },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        for (size_t chunk = 1; chunk <= sizeof(BOOK); chunk = chunk < 80 ? chunk + 1 : chunk * 2) {
            const char *got = search(BOOK, cases[i].query, chunk);
            CHECK(strcmp(got, cases[i].want) == 0, "'%s' in chunks of %zu: '%s'",
                  cases[i].query, chunk, got);
        }
        if (cases[i].want[0] != '(') CHECK(s_search.saw_end && !s_search.more, "end seen");
    }
    // Cut short: the caller sees that the end is missing.
    char cut[sizeof(BOOK)];
    memcpy(cut, BOOK, sizeof(BOOK));
    cut[strlen(BOOK) - 30] = '\0';
    search(cut, "jane", 64);
    CHECK(!s_search.saw_end, "a book cut short has no end");
    search("<html><body>403</body></html>", "jane", 64);
    CHECK(!s_search.saw_end, "no phone book at all");
    search("<phonebooks><phonebook owner=\"0\" /></phonebooks>", "jane", 64);
    CHECK(s_search.saw_end && s_search.matches == 0, "an empty book is complete");
}

static void test_search_limit(void)
{
    static char book[8192];
    for (int count = 9; count <= 12; count++) {
        strbuf_t sb = sb_init(book, sizeof(book));
        sb_appendf(&sb, "<phonebooks><phonebook>");
        for (int i = 0; i < count; i++) {
            sb_appendf(&sb, "<contact><person><realName>Jane %d</realName></person>"
                            "<uniqueid>%d</uniqueid></contact>", i, i);
        }
        sb_appendf(&sb, "</phonebook></phonebooks>");
        CHECK(!sb.truncated, "fixture fits");
        search(book, "jane", 100);
        CHECK(s_search.matches == (count < 10 ? count : 10), "%d: %d matches", count, s_search.matches);
        CHECK(s_search.more == (count > 10), "%d: more", count);
    }
}

// A name longer than the buffer is cut at a whole character.
static void test_long_name(void)
{
    static char book[1024];
    for (int pad = 0; pad < 2; pad++) {
        strbuf_t sb = sb_init(book, sizeof(book));
        sb_appendf(&sb, "<phonebook><contact><person><realName>%s", pad ? "x" : "");
        for (int i = 0; i < 80; i++) sb_appendf(&sb, "ü");
        sb_appendf(&sb, "</realName></person><uniqueid>1</uniqueid></contact></phonebook>");
        const char *got = search(book, "ü", 7);
        size_t len = strlen(got);
        CHECK(len > 80 && strncmp(got + len - 3, "ü;", 3) == 0, "cut at a character: %s", got);
    }
    char out[6];
    fb_contact_copy_name(out, sizeof(out), "abcdü");
    CHECK(strcmp(out, "abcd") == 0, "'%s'", out);
    fb_contact_copy_name(out, sizeof(out), "abcü");
    CHECK(strcmp(out, "abcü") == 0, "'%s'", out);
    fb_contact_copy_name(out, sizeof(out), "ab€€");
    CHECK(strcmp(out, "ab€") == 0, "'%s'", out);
}

// --- Adding a number -------------------------------------------------------

#define HEAD "&lt;?xml version=&quot;1.0&quot; encoding=&quot;utf-8&quot;?&gt;&lt;contact&gt;" \
             "&lt;category&gt;1&lt;/category&gt;"
#define PERSON "&lt;person&gt;&lt;realName&gt;M&#xFC;ller &amp;amp; Söhne&lt;/realName&gt;" \
               "&lt;imageURL&gt;/download.lua?path=/var/media/ftp/FRITZ/fonpix/1-1.jpg&lt;/imageURL&gt;" \
               "&lt;/person&gt;"
#define NUMBERS "&lt;number type=&quot;mobile&quot; prio=&quot;0&quot; id=&quot;0&quot;&gt;0171 2345678&lt;/number&gt;" \
                "&lt;number\ntype=&quot;work&quot; quickdial=&quot;7&quot; vanity=&quot;ID&quot;\nprio=&quot;1&quot; " \
                "id=&quot;4&quot;&gt;+49 (30) 1234-567&lt;/number&gt;" \
                "&lt;number type=&quot;home&quot; prio=&quot;0&quot; id=&quot;2&quot;&gt;620@sip.example&lt;/number&gt;"
#define TAIL "&lt;services nid=&quot;2&quot;&gt;&lt;email classifier=&quot;private&quot; id=&quot;8&quot;&gt;" \
             "a@example.org&lt;/email&gt;&lt;email classifier=&quot;work&quot; id=&quot;9&quot;&gt;b@example.org" \
             "&lt;/email&gt;&lt;/services&gt;&lt;setup&gt;&lt;ringTone\nprefix=&quot;0&quot;&gt;17&lt;/ringTone&gt;" \
             "&lt;/setup&gt;&lt;features\ndoorphone=&quot;0&quot; /&gt;&lt;unknown&gt;&lt;![CDATA[&lt;telephony/&gt;]]&gt;" \
             "&lt;/unknown&gt;&lt;mod_time&gt;1797000000&lt;/mod_time&gt;&lt;uniqueid&gt;42&lt;/uniqueid&gt;&lt;/contact&gt;"
#define OPEN_NID(nid) "&lt;telephony\nnid=&quot;" nid "&quot;&gt;"
#define OPEN OPEN_NID("5")
#define CLOSE "&lt;/telephony&gt;"
#define NEW(prio, id) "&lt;number type=&quot;home&quot; prio=&quot;" prio "&quot; id=&quot;" id "&quot;&gt;" \
                      "+49421555&lt;/number&gt;"

static fb_contact_edit_t s_edit;

static fb_contact_result_t add(const char *entry, const char *uid, const char *number)
{
    // An exact-size copy, so that AddressSanitizer catches a read past it.
    size_t len = strlen(entry);
    char *copy = malloc(len ? len : 1);
    memcpy(copy, entry, len);
    fb_contact_result_t r = fb_contact_add_number(copy, len, uid, number, "home", "+49", &s_edit);
    free(copy);
    return r;
}

static void check_edit(const char *entry, const char *want)
{
    static char out[4096];
    fb_contact_result_t r = add(entry, "42", "+49421555");
    CHECK(r == FB_CONTACT_EDIT, "result %d", r);
    snprintf(out, sizeof(out), "%.*s%s%.*s%s%s", (int)s_edit.nid_from, entry, s_edit.nid,
             (int)(s_edit.from - s_edit.nid_to), entry + s_edit.nid_to, s_edit.insert,
             entry + s_edit.to);
    CHECK(strcmp(out, want) == 0, "\n got: %s\nwant: %s", out, want);
}

static void test_add(void)
{
    // Everything around the new number is byte for byte the same, except for
    // the nid, the next free id.
    check_edit(HEAD PERSON OPEN NUMBERS CLOSE TAIL,
               HEAD PERSON OPEN_NID("6") NUMBERS NEW("0", "5") CLOSE TAIL);
    CHECK(strcmp(s_edit.name, "Müller & Söhne") == 0, "name '%s'", s_edit.name);
    // The first number of a contact is its main one.
    check_edit(HEAD PERSON OPEN CLOSE TAIL, HEAD PERSON OPEN_NID("6") NEW("1", "5") CLOSE TAIL);
    // A nid that is behind (or not a number) does not lead to an id used twice.
    check_edit(HEAD PERSON OPEN_NID("3") NUMBERS CLOSE TAIL,
               HEAD PERSON OPEN_NID("6") NUMBERS NEW("0", "5") CLOSE TAIL);
    check_edit(HEAD PERSON OPEN_NID("99") NUMBERS CLOSE TAIL,
               HEAD PERSON OPEN_NID("100") NUMBERS NEW("0", "99") CLOSE TAIL);
    check_edit(HEAD PERSON OPEN_NID("x") NUMBERS CLOSE TAIL,
               HEAD PERSON OPEN_NID("x") NUMBERS NEW("0", "5") CLOSE TAIL);
    check_edit(HEAD PERSON OPEN_NID("") NUMBERS CLOSE TAIL,
               HEAD PERSON OPEN_NID("") NUMBERS NEW("0", "5") CLOSE TAIL);
    check_edit(HEAD PERSON "&lt;telephony\nnid=&quot;0&quot; /&gt;" TAIL,
               HEAD PERSON "&lt;telephony\nnid=&quot;1&quot; &gt;" NEW("1", "0") CLOSE TAIL);
    check_edit(HEAD PERSON TAIL,
               HEAD PERSON "&lt;telephony&gt;" NEW("1", "0") CLOSE TAIL);
    // Without id="…" the count decides.
    check_edit(HEAD "&lt;telephony&gt;&lt;number&gt;110&lt;/number&gt;&lt;number/&gt;" CLOSE TAIL,
               HEAD "&lt;telephony&gt;&lt;number&gt;110&lt;/number&gt;&lt;number/&gt;" NEW("0", "2") CLOSE TAIL);
}

static void test_has_number(void)
{
    static const char entry[] = HEAD PERSON OPEN NUMBERS CLOSE TAIL;
    static const char *const same[] = {
        "01712345678", "+491712345678", "00491712345678", "+49301234567", "0301234567",
    };
    for (size_t i = 0; i < sizeof(same) / sizeof(same[0]); i++) {
        CHECK(add(entry, "42", same[i]) == FB_CONTACT_HAS_NUMBER, "%s is there", same[i]);
        CHECK(strcmp(s_edit.name, "Müller & Söhne") == 0, "the name comes along");
    }
    static const char *const other[] = { "+431712345678", "0171234567", "620", "+4930123456" };
    for (size_t i = 0; i < sizeof(other) / sizeof(other[0]); i++) {
        CHECK(add(entry, "42", other[i]) == FB_CONTACT_EDIT, "%s is not there", other[i]);
    }
}

static void test_unusable(void)
{
    static const char entry[] = HEAD PERSON OPEN NUMBERS CLOSE TAIL;
    // Another contact, or none: writing it would create a new one.
    CHECK(add(entry, "4", "+49421555") == FB_CONTACT_UNUSABLE, "other ID");
    CHECK(add(HEAD PERSON OPEN CLOSE "&lt;/contact&gt;", "42", "+49421555")
          == FB_CONTACT_UNUSABLE, "no ID");
    // A nid behind the place for the number: <telephony> without an end, or twice.
    CHECK(add(HEAD PERSON OPEN TAIL, "42", "+49421555") == FB_CONTACT_UNUSABLE, "not closed");
    CHECK(add(HEAD PERSON "&lt;telephony&gt;" CLOSE OPEN CLOSE TAIL, "42", "+49421555")
          == FB_CONTACT_UNUSABLE, "two of them");
    // Not the escaped form.
    CHECK(add("<contact><uniqueid>42</uniqueid></contact>", "42", "+49421555")
          == FB_CONTACT_UNUSABLE, "plain XML");
    // Cut off anywhere: never an edit.
    static char cut[sizeof(entry)];
    for (size_t len = 0; len < sizeof(entry) - 1; len++) {
        memcpy(cut, entry, len);
        cut[len] = '\0';
        CHECK(add(cut, "42", "+49421555") == FB_CONTACT_UNUSABLE, "cut at %zu", len);
    }
}

// The longest number and type fit into the inserted text.
static void test_longest(void)
{
    static const char entry[] = HEAD PERSON "&lt;telephony /&gt;" TAIL;
    CHECK(fb_contact_add_number(entry, strlen(entry), "42", "+1234567890123456789012345678901",
                                "fax_home", "+49", &s_edit) == FB_CONTACT_EDIT, "fits");
    CHECK(strlen(s_edit.insert) < sizeof(s_edit.insert) - 10, "%zu", strlen(s_edit.insert));
}

int main(void)
{
    test_search();
    test_search_limit();
    test_long_name();
    test_add();
    test_has_number();
    test_unusable();
    test_longest();
    if (g_failures) {
        fprintf(stderr, "%d of %d checks failed\n", g_failures, g_tests);
        return 1;
    }
    printf("OK - all %d fb_contact checks passed\n", g_tests);
    return 0;
}
