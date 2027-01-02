#include "sip_auth.h"

#include <string.h>
#include <strings.h>

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static void copy_value(const char *src, size_t src_len, char *dst, size_t dst_cap)
{
    size_t n = src_len < dst_cap - 1 ? src_len : dst_cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

void sip_auth_parse_challenge(const char *header_value, auth_challenge_t *out)
{
    memset(out, 0, sizeof(*out));
    strcpy(out->algorithm, "MD5");

    const char *p = header_value;
    while (*p == ' ') p++;
    if (strncasecmp(p, "Digest", 6) == 0) {
        p += 6;
        while (*p == ' ') p++;
    }

    while (*p) {
        while (*p == ' ' || *p == ',' || *p == '\t') p++;
        if (!*p) break;

        const char *key = p;
        while (*p && *p != '=' && *p != ',') p++;
        size_t key_len = (size_t)(p - key);
        if (*p != '=') {
            // Malformed pair; skip to next comma.
            while (*p && *p != ',') p++;
            continue;
        }
        p++;  // '='

        const char *val;
        size_t val_len;
        if (*p == '"') {
            p++;
            val = p;
            while (*p && *p != '"') p++;
            val_len = (size_t)(p - val);
            if (*p == '"') p++;
        } else {
            val = p;
            while (*p && *p != ',' && *p != ' '
                       && *p != '\r' && *p != '\n') p++;
            val_len = (size_t)(p - val);
        }

        if (key_len == 5 && strncasecmp(key, "realm", 5) == 0) {
            copy_value(val, val_len, out->realm, sizeof(out->realm));
        } else if (key_len == 5 && strncasecmp(key, "nonce", 5) == 0) {
            copy_value(val, val_len, out->nonce, sizeof(out->nonce));
        } else if (key_len == 6 && strncasecmp(key, "opaque", 6) == 0) {
            copy_value(val, val_len, out->opaque, sizeof(out->opaque));
        } else if (key_len == 3 && strncasecmp(key, "qop", 3) == 0) {
            // Select the exact auth token, not a substring of auth-int.
            out->qop_present = true;
            const char *q = val, *end = val + val_len;
            while (q < end) {
                while (q < end && (*q == ' ' || *q == '\t' || *q == ',')) q++;
                const char *start = q;
                while (q < end && *q != ',' && *q != ' ' && *q != '\t') q++;
                if (q - start == 4 && strncasecmp(start, "auth", 4) == 0) {
                    strcpy(out->qop, "auth");
                    break;
                }
            }
        } else if (key_len == 9 && strncasecmp(key, "algorithm", 9) == 0) {
            copy_value(val, val_len, out->algorithm, sizeof(out->algorithm));
        } else if (key_len == 5 && strncasecmp(key, "stale", 5) == 0) {
            // stale=true (case-insensitive, quoted or bare) means the
            // nonce expired but the credentials are fine — retry with the
            // fresh nonce rather than treating the 401 as a rejection.
            out->stale = (val_len == 4 && strncasecmp(val, "true", 4) == 0);
        }
    }

    out->valid = out->realm[0] != '\0' && out->nonce[0] != '\0';
}

const char *sip_auth_effective_realm(const char *override,
                                     const auth_challenge_t *challenge)
{
    if (override && override[0]) return override;
    return challenge->realm;
}

const char *sip_auth_effective_user(const char *override,
                                    const char *identity_user)
{
    if (override && override[0]) return override;
    return identity_user;
}
