// The announcements' files when the language changes (i18n_sync.c
// prune_stale()): the downloads of the old language go, the user's own
// recordings stay, although "announcement-rec.alaw" and
// "announcement-anon.alaw" look like the download of a language "rec" or
// "anon" (#847, #961). And when the recording notice is downloaded at all.

#include "../main/i18n_sync.c"

#include <sys/stat.h>

#include "linux_test_util.h"

static void put(const char *name)
{
    char path[300];
    snprintf(path, sizeof(path), "%s/%s", PHONEBLOCK_DATA_DIR, name);
    FILE *f = fopen(path, "wb");
    REQUIRE(f != NULL && fputc('x', f) == 'x' && fclose(f) == 0);
}

// Whether the file was there; it is gone afterwards.
static bool take(const char *name)
{
    char path[300];
    snprintf(path, sizeof(path), "%s/%s", PHONEBLOCK_DATA_DIR, name);
    return unlink(path) == 0;
}

int main(void)
{
    static const char *const KEPT[] = {
        "announcement.alaw", "announcement-anon.alaw", "announcement-rec.alaw",
        "announcement-de.alaw", "announcement-anon-de.alaw", "announcement-rec-de.alaw",
    };
    static const char *const PRUNED[] = {
        "announcement-fr.alaw", "announcement-anon-fr.alaw", "announcement-rec-fr.alaw",
        "announcement-de.alaw.tmp", "announcement-anon-de.alaw.tmp",
        "announcement-rec-de.alaw.tmp",
    };
    enum { KEPT_N = sizeof(KEPT) / sizeof(KEPT[0]),
           PRUNED_N = sizeof(PRUNED) / sizeof(PRUNED[0]) };
    mkdir(PHONEBLOCK_DATA_DIR, 0700);
    for (int i = 0; i < KEPT_N; i++) put(KEPT[i]);
    for (int i = 0; i < PRUNED_N; i++) put(PRUNED[i]);
    prune_stale("de");
    for (int i = 0; i < PRUNED_N; i++) REQUIRE(!take(PRUNED[i]));
    for (int i = 0; i < KEPT_N; i++) REQUIRE(take(KEPT[i]));
    REQUIRE(rmdir(PHONEBLOCK_DATA_DIR) == 0);

    // Only a recorded dialog with the option on needs the notice.
    char config_path[256];
    use_temp_config(config_path, sizeof(config_path));
    config_load();
    for (int i = 0; i < 8; i++) {
        config_update_t u = { .ab_mode = i & 1 ? "dialog" : "announcement",
                              .rec_enabled = i & 2 ? "1" : "0",
                              .rec_notice = i & 4 ? "1" : "0" };
        REQUIRE(config_update(&u) == 0);
        REQUIRE(rec_notice_wanted() == (i == 7));
    }
    unlink(config_path);
    puts("test_i18n_prune_linux: all tests passed");
    return 0;
}
