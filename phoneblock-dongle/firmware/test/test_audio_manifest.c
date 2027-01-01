// Host test for the audio channel's manifest (audio_manifest.c, issue #429):
// the format gate, content-addressed paths, the announcement's locale chain,
// and the dialog tiers read from the same manifest (dialog_manifest.c).
#include <stdio.h>
#include <string.h>

#include "audio_manifest.h"
#include "cJSON.h"
#include "dialog_manifest.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do {                                                \
    checks++;                                                           \
    if (!(cond)) {                                                      \
        failures++;                                                     \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                                   \
} while (0)

#define SHA  "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define SHA2 "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210"
#define ASSET(path, sha, bytes) \
    "{\"path\":\"" path "\",\"sha256\":\"" sha "\",\"bytes\":" #bytes "}"

// A channel as scripts/audio-assets.sh publishes it: content-addressed names
// (<kind>-<lang>[-<speaker>-<tier>]-<sha8>), German and English with an
// announcement and a dialog index, French with an announcement only.
static const char *CHANNEL =
    "{\"format\":1,\"assets\":{"
    "\"de\":{\"announcement\":" ASSET("announcement-de-01234567.alaw", SHA, 78762) ","
    "\"announcement_anon\":" ASSET("announcement-anon-de-01234567.alaw", SHA2, 65432) ","
    "\"announcement_rec\":" ASSET("announcement-rec-de-01234567.alaw", SHA, 54321) ","
    "\"dialog\":" ASSET("dialog-de-01234567.json", SHA, 2210) "},"
    "\"en\":{\"announcement\":" ASSET("announcement-en-fedcba98.alaw", SHA2, 70001) ","
    "\"announcement_anon\":" ASSET("announcement-anon-en-fedcba98.alaw", SHA, 60001) ","
    "\"dialog\":" ASSET("dialog-en-fedcba98.json", SHA2, 1100) "},"
    "\"fr\":{\"announcement\":" ASSET("announcement-fr-01234567.alaw", SHA, 80000) "}}}";

// The German index named there.
static const char *DE_INDEX =
    "{\"speakers\":["
    "{\"id\":\"leonie\",\"name\":\"Leonie\",\"gender\":\"female\","
    "\"preview\":\"tts/de/leonie/hello-1.mp3\",\"sets\":["
    ASSET("dialog-de-leonie-s-01234567.bin", SHA, 117995) ","
    ASSET("dialog-de-leonie-m-fedcba98.bin", SHA2, 221243) ","
    ASSET("dialog-de-leonie-l-01234567.bin", SHA, 489075) "]},"
    "{\"id\":\"roger\",\"name\":\"Roger\",\"gender\":\"male\","
    "\"preview\":\"tts/de/roger/hello-1.mp3\",\"sets\":["
    ASSET("dialog-de-roger-s-01234567.bin", SHA, 120000) "]}]}";

static void test_format_gate(void)
{
    cJSON *root = cJSON_Parse(CHANNEL);
    CHECK(root != NULL);
    CHECK(audio_manifest_assets(root) == cJSON_GetObjectItem(root, "assets"));
    cJSON_Delete(root);

    const char *other[] = {
        "{\"format\":2,\"assets\":{}}",          // a later format: not ours
        "{\"format\":0,\"assets\":{}}",
        "{\"format\":\"1\",\"assets\":{}}",
        "{\"format\":1.5,\"assets\":{}}",
        "{\"assets\":{}}",                       // a firmware bundle's manifest
        "{\"version\":\"1.7.0\",\"assets\":{}}",
        "{\"format\":1}", "{\"format\":1,\"assets\":[]}", "[]", "1",
    };
    for (size_t i = 0; i < sizeof(other) / sizeof(other[0]); i++) {
        root = cJSON_Parse(other[i]);
        CHECK(root != NULL);
        CHECK(audio_manifest_assets(root) == NULL);
        cJSON_Delete(root);
    }
    CHECK(audio_manifest_assets(NULL) == NULL);
}

static void test_paths(void)
{
    const char *good[] = { "announcement-de-01234567.alaw", "dialog-de-s-01234567.bin",
                           "a", "sub/dir/f.bin", "x...y", "...", "A_b.C-9" };
    for (size_t i = 0; i < sizeof(good) / sizeof(good[0]); i++)
        CHECK(audio_manifest_path_ok(good[i]));
    const char *bad[] = { NULL, "", "/abs.bin", "a/", "a//b", "..", ".", "../x",
                          "a/../b", "a/./b", "a b", "a?b", "a#b", "a%2e", "a\\b",
                          "https://evil/x", "ü.bin",
                          "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                          "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        CHECK(!audio_manifest_path_ok(bad[i]));
    char max[129];
    memset(max, 'a', 128);
    max[128] = '\0';
    CHECK(audio_manifest_path_ok(max));

    CHECK(audio_manifest_sha_ok(SHA) && audio_manifest_sha_ok(SHA2));
    CHECK(!audio_manifest_sha_ok(NULL) && !audio_manifest_sha_ok("abc") &&
          !audio_manifest_sha_ok(SHA "0") &&
          !audio_manifest_sha_ok("g123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
}

static void test_announcement_chain(void)
{
    cJSON *root = cJSON_Parse(CHANNEL);
    const cJSON *assets = audio_manifest_assets(root);
    audio_asset_t a;

    const char *fr[] = { "fr", "en", "de" };
    CHECK(audio_manifest_announcement(assets, fr, 3, &a));
    CHECK(strcmp(a.lang, "fr") == 0 && strcmp(a.path, "announcement-fr-01234567.alaw") == 0 &&
          strcmp(a.sha256, SHA) == 0 && a.bytes == 80000);

    // A locale without any audio (Italian) falls back to English.
    const char *it[] = { "it", "en", "de" };
    CHECK(audio_manifest_announcement(assets, it, 3, &a));
    CHECK(strcmp(a.lang, "en") == 0 && a.bytes == 70001 && strcmp(a.sha256, SHA2) == 0);
    // Nothing anywhere in the chain.
    const char *xx[] = { "it", "nl" };
    CHECK(!audio_manifest_announcement(assets, xx, 2, &a));
    CHECK(a.lang == NULL && a.path == NULL && a.bytes == 0);
    CHECK(!audio_manifest_announcement(NULL, fr, 3, &a));
    cJSON_Delete(root);

    // Malformed announcements skip their locale; extra fields are fine.
    const char *bad[] = {
        ASSET("../announcement-it.alaw", SHA, 100),     // path escapes the channel
        ASSET("/announcement-it.alaw", SHA, 100),
        ASSET("", SHA, 100),
        ASSET("announcement-it.alaw", "abc", 100),       // short sha
        ASSET("announcement-it.alaw", SHA, 0),           // empty
        ASSET("announcement-it.alaw", SHA, 1.5),
        "{\"sha256\":\"" SHA "\",\"bytes\":100}",
        "\"announcement-it.alaw\"", "[]", "null",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        char json[512];
        snprintf(json, sizeof(json),
                 "{\"it\":{\"announcement\":%s},\"de\":{\"announcement\":"
                 ASSET("announcement-de-01234567.alaw", SHA, 78762) "}}", bad[i]);
        cJSON *as = cJSON_Parse(json);
        CHECK(as != NULL);
        const char *chain[] = { "it", "de" };
        CHECK(audio_manifest_announcement(as, chain, 2, &a) && strcmp(a.lang, "de") == 0);
        cJSON_Delete(as);
    }
    cJSON *as = cJSON_Parse("{\"it\":{\"announcement\":{\"path\":\"a-1.alaw\",\"sha256\":\""
                            SHA "\",\"bytes\":5,\"voice\":\"x\"}}}");
    const char *it1[] = { "it" };
    CHECK(audio_manifest_announcement(as, it1, 1, &a) && a.bytes == 5);
    cJSON_Delete(as);
}

static void test_anonymous_announcement_chain(void)
{
    cJSON *root = cJSON_Parse(CHANNEL);
    const cJSON *assets = audio_manifest_assets(root);
    audio_asset_t a;

    const char *de[] = { "de", "en" };
    CHECK(audio_manifest_announcement_anon(assets, de, 2, &a));
    CHECK(strcmp(a.lang, "de") == 0 &&
          strcmp(a.path, "announcement-anon-de-01234567.alaw") == 0 &&
          strcmp(a.sha256, SHA2) == 0 && a.bytes == 65432);

    // Missing French anonymous audio falls back to English, independently of
    // the French spam announcement in the same locale.
    const char *fr[] = { "fr", "en", "de" };
    CHECK(audio_manifest_announcement_anon(assets, fr, 3, &a));
    CHECK(strcmp(a.lang, "en") == 0 && a.bytes == 60001 &&
          strcmp(a.sha256, SHA) == 0);

    const char *missing[] = { "it", "nl" };
    CHECK(!audio_manifest_announcement_anon(assets, missing, 2, &a));
    CHECK(a.lang == NULL && a.path == NULL && a.bytes == 0);
    cJSON_Delete(root);
}

// The recording notice (#961) has a kind of its own: only German has one
// here, so French falls back past English to it.
static void test_recording_notice_chain(void)
{
    cJSON *root = cJSON_Parse(CHANNEL);
    const cJSON *assets = audio_manifest_assets(root);
    audio_asset_t a;
    const char *fr[] = { "fr", "en", "de" };
    CHECK(audio_manifest_announcement_rec(assets, fr, 3, &a));
    CHECK(strcmp(a.lang, "de") == 0 && a.bytes == 54321 &&
          strcmp(a.path, "announcement-rec-de-01234567.alaw") == 0);
    CHECK(!audio_manifest_announcement_rec(assets, fr, 2, &a));
    CHECK(a.path == NULL);
    cJSON_Delete(root);
}

// The dialog index comes from the same manifest: content-addressed paths,
// missing locales (French has none) fall back along the chain; the index
// then names each speaker's tiers.
static void test_dialog_from_channel(void)
{
    cJSON *root = cJSON_Parse(CHANNEL);
    const cJSON *assets = audio_manifest_assets(root);
    audio_asset_t ix;
    const char *de[] = { "de" };
    CHECK(dialog_manifest_index(assets, de, 1, &ix) &&
          strcmp(ix.path, "dialog-de-01234567.json") == 0 && ix.bytes == 2210);
    const char *fr[] = { "fr", "en", "de" };
    CHECK(dialog_manifest_index(assets, fr, 3, &ix) && strcmp(ix.lang, "en") == 0 &&
          strcmp(ix.sha256, SHA2) == 0);
    const char *fr_de[] = { "fr", "de" };
    CHECK(dialog_manifest_index(assets, fr_de, 2, &ix) && strcmp(ix.lang, "de") == 0);
    cJSON_Delete(root);

    cJSON *index = cJSON_Parse(DE_INDEX);
    dialog_manifest_set_t d;
    CHECK(dialog_index_select(index, "leonie", 131072, &d) == DIALOG_PICK_CHOSEN &&
          strcmp(d.path, "dialog-de-leonie-s-01234567.bin") == 0);
    CHECK(dialog_index_select(index, "leonie", 229376, &d) == DIALOG_PICK_CHOSEN &&
          strcmp(d.path, "dialog-de-leonie-m-fedcba98.bin") == 0 && strcmp(d.sha256, SHA2) == 0);
    CHECK(dialog_index_select(index, "", UINT64_MAX, &d) == DIALOG_PICK_CHOSEN &&
          d.bytes == 489075);
    // Roger has only s: the largest budget takes it.
    CHECK(dialog_index_select(index, "roger", UINT64_MAX, &d) == DIALOG_PICK_CHOSEN &&
          d.bytes == 120000 && strcmp(d.speaker, "roger") == 0);
    // Below Roger's s but above Leonie's: the default's.
    CHECK(dialog_index_select(index, "roger", 119000, &d) == DIALOG_PICK_NO_FIT &&
          d.bytes == 117995 && strcmp(d.speaker, "leonie") == 0);
    cJSON_Delete(index);

    // An index path that would leave the channel makes the locale malformed.
    cJSON *as = cJSON_Parse("{\"it\":{\"dialog\":" ASSET("../x.json", SHA, 1000) "},"
                            "\"de\":{\"dialog\":" ASSET("dialog-de-0.json", SHA, 1000) "}}");
    const char *it[] = { "it", "de" };
    CHECK(dialog_manifest_index(as, it, 2, &ix) && strcmp(ix.lang, "de") == 0);
    cJSON_Delete(as);
}

int main(void)
{
    test_format_gate();
    test_paths();
    test_announcement_chain();
    test_anonymous_announcement_chain();
    test_recording_notice_chain();
    test_dialog_from_channel();
    printf("test_audio_manifest: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
