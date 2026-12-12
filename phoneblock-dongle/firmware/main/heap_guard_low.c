#include "heap_guard_low.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

bool hg_low_heap_due(bool *warned, size_t min_free, size_t threshold)
{
    if (*warned || min_free >= threshold)
        return false;
    *warned = true;
    return true;
}

void hg_append_notes(strbuf_t *sb, const hg_note_t notes[HG_NOTES],
                     uint32_t next, int64_t now_us)
{
    // Newest first, with each entry's age — this is the attribution: it names
    // what the dongle was doing in the seconds before.
    for (uint32_t k = 1; k <= HG_NOTES; k++) {
        const hg_note_t *n = &notes[(next - k) % HG_NOTES];
        if (!n->what) continue;
        // A note left by another task after `now_us` was read would have a
        // negative age; show it as 0 instead of a wrapped unsigned number.
        int64_t age_us = now_us - n->at_us;
        if (age_us < 0) age_us = 0;
        sb_appendf(sb, " %s@-%llums", n->what,
                   (unsigned long long)(age_us / 1000));
    }
}

void hg_low_heap_format(char *buf, int cap, size_t min_free, size_t free_now,
                        size_t largest, const hg_note_t notes[HG_NOTES],
                        uint32_t next, int64_t now_us)
{
    strbuf_t sb = sb_init(buf, cap);
    sb_appendf(&sb, "heap low: min=%u free=%u largest=%u; recent:",
               (unsigned)min_free, (unsigned)free_now, (unsigned)largest);
    int before = sb.len;
    hg_append_notes(&sb, notes, next, now_us);
    if (sb.len == before)
        sb_appendf(&sb, " none");
}
