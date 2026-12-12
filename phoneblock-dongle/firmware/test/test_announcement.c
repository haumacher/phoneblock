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

    rmdir("./.announcement-test-data");
    puts("test_announcement: custom > localized > none passed");
    return 0;
}
