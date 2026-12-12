#include "net_exposure.h"

#include <string.h>

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static bool is_v4_mapped(const uint8_t b[16])
{
    static const uint8_t prefix[12] = {0,0,0,0,0,0,0,0,0,0,0xff,0xff};
    return memcmp(b, prefix, 12) == 0;
}

static bool is_v6_global(const uint8_t b[16])
{
    return (b[0] & 0xe0) == 0x20;   // 2000::/3
}

bool netloc_is_outside(const net_addr_t *a, const netloc_self_t *self)
{
    if (!a || netloc_is_local(a, self)) return false;

    if (is_v4_mapped(a->bytes)) {
        const uint8_t *v4 = a->bytes + 12;
        if (v4[0] == 0) return false;                             // 0.0.0.0/8
        if (v4[0] == 100 && (v4[1] & 0xc0) == 64) return false;   // CGNAT, VPNs
        if (v4[0] >= 224) return false;                           // multicast, reserved
        return true;
    }

    if (!is_v6_global(a->bytes) || !self) return false;
    bool have_global = false;
    for (int i = 0; i < self->n_v6; i++) {
        if (!is_v6_global(self->v6[i].addr)) continue;
        have_global = true;
        if (memcmp(a->bytes, self->v6[i].addr, 6) == 0) return false;   // same /48
    }
    return have_global;
}

// The locality of a client address: LOCAL, OUTSIDE or UNKNOWN.
static netloc_client_t classify(const net_addr_t *a, const netloc_self_t *self)
{
    if (netloc_is_local(a, self)) return NETLOC_CLIENT_LOCAL;
    return netloc_is_outside(a, self) ? NETLOC_CLIENT_OUTSIDE
                                      : NETLOC_CLIENT_UNKNOWN;
}

netloc_client_t netloc_classify_client(const net_addr_t *peer,
                                       const char *xff,
                                       const char *forwarded,
                                       const netloc_self_t *self)
{
    if (!peer) return NETLOC_CLIENT_UNKNOWN;

    // A remote immediate peer: forwarding headers are never trusted.
    netloc_client_t verdict = classify(peer, self);
    if (verdict != NETLOC_CLIENT_LOCAL) return verdict;

    // A local proxy forwarded a client: its address decides, and a header
    // that cannot be parsed fails closed without blaming the internet.
    net_addr_t client;
    if (xff) {
        if (!netloc_xff_rightmost(xff, &client)) return NETLOC_CLIENT_UNKNOWN;
        return classify(&client, self);
    }
    if (forwarded) {
        if (!netloc_forwarded_last(forwarded, &client)) return NETLOC_CLIENT_UNKNOWN;
        return classify(&client, self);
    }
    return NETLOC_CLIENT_LOCAL;
}

bool netloc_latch_due(netloc_latch_t *latch, uint32_t now, uint32_t interval)
{
    if (latch->fired && (uint32_t)(now - latch->last) < interval) return false;
    latch->fired = true;
    latch->last = now;
    return true;
}
