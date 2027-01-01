#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "announcement.h"
#include "config.h"
#include "i18n_sync.h"
#include "linux_test_util.h"
#include "platform.h"
#include "storage.h"

static const char *s_lang = "de";

const char *config_ui_lang(void)
{
    return s_lang;
}

bool storage_mount(void)
{
    return true;
}

void storage_make_room(size_t bytes, const char *replaces)
{
    (void)bytes;
    (void)replaces;
}

bool i18n_sync_trigger_now(void)
{
    return true;
}

void pb_log_info(const char *tag, const char *fmt, ...)
{
    (void)tag;
    (void)fmt;
}

void pb_log_warn(const char *tag, const char *fmt, ...)
{
    (void)tag;
    (void)fmt;
}

void pb_log_err(const char *tag, const char *fmt, ...)
{
    (void)tag;
    (void)fmt;
}

static void write_bytes(const char *path, const char *bytes)
{
    FILE *f = fopen(path, "wb");
    REQUIRE(f != NULL);
    size_t n = strlen(bytes);
    REQUIRE(fwrite(bytes, 1, n, f) == n);
    REQUIRE(fclose(f) == 0);
}

static void expect_audio(const char *expected)
{
    announcement_src_t src;
    REQUIRE(announcement_anon_open(&src) == PB_OK);
    REQUIRE(src.len == strlen(expected));
    uint8_t bytes[32];
    REQUIRE(announcement_read(&src, bytes, sizeof(bytes)) == strlen(expected));
    REQUIRE(memcmp(bytes, expected, strlen(expected)) == 0);
    announcement_close(&src);
}

static void expect_rec(const char *expected)
{
    announcement_src_t src;
    REQUIRE(announcement_rec_open(&src) == PB_OK);
    REQUIRE(src.len == strlen(expected));
    uint8_t bytes[32];
    REQUIRE(announcement_read(&src, bytes, sizeof(bytes)) == strlen(expected));
    REQUIRE(memcmp(bytes, expected, strlen(expected)) == 0);
    announcement_close(&src);
}

// The recording notice (#961) is a slot of its own beside the other two.
static void test_recording_notice(void)
{
    static const char CUSTOM[] = "./.announcement-test-data/announcement-rec.alaw";
    char localized[PB_DATA_PATH_CAP], spam[PB_DATA_PATH_CAP];
    REQUIRE(announcement_rec_localized_path(localized, sizeof(localized), s_lang));
    REQUIRE(strcmp(localized,
                   "./.announcement-test-data/announcement-rec-de.alaw") == 0);
    REQUIRE(announcement_localized_path(spam, sizeof(spam), s_lang));
    unlink(CUSTOM);
    unlink(localized);

    // The other slots' files are no notice, and the notice is not theirs.
    write_bytes(spam, "spam");
    REQUIRE(!announcement_rec_available());
    REQUIRE(strcmp(announcement_rec_source(), "none") == 0);
    write_bytes(localized, "notice");
    REQUIRE(announcement_rec_available() && announcement_rec_length() == 6);
    REQUIRE(strcmp(announcement_rec_source(), "localized") == 0);
    REQUIRE(announcement_anon_length() == 0 && announcement_length() == 4);

    REQUIRE(announcement_rec_write_begin(ANNOUNCEMENT_REC_MAX_BYTES + 1)
            == PB_ERR_INVALID_ARG);
    expect_rec("notice");

    // An upload takes the localized file's place; until it is complete there
    // is no notice, and the other slots cannot touch it.
    REQUIRE(announcement_rec_write_begin(4) == PB_OK);
    REQUIRE(announcement_rec_write_append((const uint8_t *)"ow", 2) == PB_OK);
    REQUIRE(!announcement_rec_available());
    REQUIRE(announcement_anon_write_append((const uint8_t *)"xx", 2) != PB_OK);
    REQUIRE(announcement_rec_write_append((const uint8_t *)"n!", 2) == PB_OK);
    REQUIRE(announcement_rec_write_commit() == PB_OK);
    REQUIRE(announcement_rec_available() && announcement_rec_is_custom());
    REQUIRE(!announcement_is_custom() && !announcement_anon_is_custom());
    expect_rec("own!");

    // An upload that breaks off leaves no half notice.
    REQUIRE(announcement_rec_write_begin(4) == PB_OK);
    REQUIRE(announcement_rec_write_append((const uint8_t *)"ha", 2) == PB_OK);
    announcement_rec_write_abort();
    REQUIRE(!announcement_rec_available() && !announcement_rec_is_custom());

    // Resetting another slot leaves the notice alone.
    REQUIRE(announcement_rec_write_begin(4) == PB_OK);
    REQUIRE(announcement_rec_write_append((const uint8_t *)"own!", 4) == PB_OK);
    REQUIRE(announcement_rec_write_commit() == PB_OK);
    REQUIRE(announcement_reset() == PB_OK);
    expect_rec("own!");
    REQUIRE(announcement_rec_reset() == PB_OK);
    REQUIRE(!announcement_rec_available());
    REQUIRE(unlink(spam) == 0);
}

int main(void)
{
    char custom[PB_DATA_PATH_CAP];
    char localized[PB_DATA_PATH_CAP];
    REQUIRE(announcement_anon_localized_path(localized, sizeof(localized), s_lang));
    snprintf(custom, sizeof(custom), "./.announcement-test-data/announcement-anon.alaw");
    unlink(custom);
    unlink(localized);
    rmdir("./.announcement-test-data");
    REQUIRE(announcement_init() == PB_OK);
    REQUIRE(announcement_anon_write_begin(ANNOUNCEMENT_ANON_MAX_BYTES + 1)
            == PB_ERR_INVALID_ARG);
    REQUIRE(announcement_write_begin(ANNOUNCEMENT_MAX_BYTES + 1)
            == PB_ERR_INVALID_ARG);

    write_bytes(localized, "local");
    write_bytes(custom, "custom");
    expect_audio("custom");

    REQUIRE(announcement_anon_reset() == PB_OK);
    expect_audio("local");

    REQUIRE(unlink(localized) == 0);
    announcement_src_t src;
    REQUIRE(announcement_anon_open(&src) == PB_OK);
    REQUIRE(src.len == 0);
    announcement_close(&src);

    test_recording_notice();

    rmdir("./.announcement-test-data");
    puts("test_announcement: custom > localized > none passed");
    return 0;
}
