#include "webhook_list.h"

#include <string.h>

#include "net_local.h"
#include "strbuf.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

webhook_list_result_t webhook_list_normalize(const char *text, char *out,
                                             int *line)
{
    strbuf_t sb = sb_init(out, WEBHOOK_LIST_CAP);
    int urls = 0;
    *line = 0;
    for (const char *p = text ? text : ""; *p; ) {
        const char *end = strchr(p, '\n');
        if (!end) end = p + strlen(p);
        const char *next = *end ? end + 1 : end;
        ++*line;
        while (p < end && is_blank(*p)) p++;
        while (end > p && is_blank(end[-1])) end--;
        size_t len = (size_t)(end - p);
        if (len) {
            if (++urls > WEBHOOK_MAX_URLS) {
                out[0] = '\0';
                return WEBHOOK_LIST_TOO_MANY;
            }
            char url[WEBHOOK_URL_CAP];
            char host[WEBHOOK_URL_CAP];   // a part of the URL, so it fits
            if (len >= sizeof(url)) {
                out[0] = '\0';
                return WEBHOOK_LIST_BAD_URL;
            }
            memcpy(url, p, len);
            url[len] = '\0';
            if (!netloc_http_url_host(url, host, sizeof(host))) {
                out[0] = '\0';
                return WEBHOOK_LIST_BAD_URL;
            }
            // Fits: at most WEBHOOK_MAX_URLS URLs shorter than WEBHOOK_URL_CAP.
            sb_appendf(&sb, "%s%s", urls > 1 ? " " : "", url);
        }
        p = next;
    }
    *line = 0;
    return WEBHOOK_LIST_OK;
}

bool webhook_list_get(const char *list, int index, char *out, size_t cap)
{
    if (cap) out[0] = '\0';
    if (!list || index < 0) return false;
    const char *p = list;
    for (int i = 0; i < index; i++) {
        p = strchr(p, ' ');
        if (!p) return false;
        p++;
    }
    const char *end = strchr(p, ' ');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    if (len == 0 || len >= cap) return false;
    memcpy(out, p, len);
    out[len] = '\0';
    return true;
}
