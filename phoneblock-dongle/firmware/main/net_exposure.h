#pragma once

// Is a refused web client provably on the internet? Pure logic behind the
// "request from the internet refused" diagnostic (#476), next to the
// locality rules of net_local.h. No ESP-IDF dependencies, so it runs under
// the host test harness (test/test_net_exposure.c); web_access.c feeds it
// the peer address and forwarding headers of a request.

#include <stdbool.h>
#include <stdint.h>

#include "net_local.h"

typedef enum {
    // On the home network: served, subject to the access protection.
    NETLOC_CLIENT_LOCAL,
    // Refused, and known to come from the internet: a public IPv4 address,
    // or a global IPv6 address outside the home's prefix.
    NETLOC_CLIENT_OUTSIDE,
    // Refused without proof of an internet client: the peer address is
    // unavailable, a forwarding header cannot be parsed, or the address may
    // still belong to the home or the provider (CGNAT, a global IPv6
    // address while the home's prefix is unknown, special ranges).
    NETLOC_CLIENT_UNKNOWN,
} netloc_client_t;

// The client of a request. `peer` is the immediate TCP peer (NULL when it
// is unavailable). `xff` / `forwarded` are the X-Forwarded-For / Forwarded
// header values (NULL when absent); they count only behind a local peer,
// and X-Forwarded-For wins when both are present. `self` as for
// netloc_is_local(). LOCAL exactly when web_client_is_local() serves.
netloc_client_t netloc_classify_client(const net_addr_t *peer,
                                       const char *xff,
                                       const char *forwarded,
                                       const netloc_self_t *self);

// True iff `a` is not local and provably on the internet: a public IPv4
// unicast address (not CGNAT 100.64.0.0/10, 0.0.0.0/8 or 224.0.0.0/3), or a
// global unicast IPv6 address (2000::/3) when the dongle has a global IPv6
// address itself and `a` shares none of its /48 prefixes. A home delegates
// one prefix of /48 to /64, so a peer in another subnet of the home's prefix
// is not reported; without an own global address the prefix is unknown.
bool netloc_is_outside(const net_addr_t *a, const netloc_self_t *self);

// At most once per interval: true on the first call and whenever at least
// `interval` has passed since the call that last returned true; it then
// restarts the interval. `now` and `interval` in the same unit (seconds on
// the dongle); the difference is taken modulo 2^32, so a wrapping counter is
// fine for intervals shorter than the wrap.
typedef struct {
    bool     fired;
    uint32_t last;
} netloc_latch_t;
bool netloc_latch_due(netloc_latch_t *latch, uint32_t now, uint32_t interval);
