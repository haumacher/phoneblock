// Host test for net_exposure.c — which refused web clients count as "from
// the internet" for the once-a-day diagnostic (#476), and its latch. Pure
// libc. Addresses from the documentation ranges (192.0.2.0/24,
// 198.51.100.0/24, 203.0.113.0/24, 2001:db8::/32) stand in for public ones.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "net_exposure.h"

static net_addr_t ip(const char *s)
{
    net_addr_t a;
    assert(netloc_parse_ip(s, &a));
    return a;
}

// Classify a direct client (no forwarding header).
static netloc_client_t direct(const char *peer, const netloc_self_t *self)
{
    net_addr_t a = ip(peer);
    return netloc_classify_client(&a, NULL, NULL, self);
}

static netloc_client_t via_xff(const char *peer, const char *xff,
                               const netloc_self_t *self)
{
    net_addr_t a = ip(peer);
    return netloc_classify_client(&a, xff, NULL, self);
}

static netloc_client_t via_fwd(const char *peer, const char *forwarded,
                               const netloc_self_t *self)
{
    net_addr_t a = ip(peer);
    return netloc_classify_client(&a, NULL, forwarded, self);
}

static void add_v6(netloc_self_t *self, const char *addr, uint8_t prefix_len)
{
    net_addr_t a = ip(addr);
    memcpy(self->v6[self->n_v6].addr, a.bytes, 16);
    self->v6[self->n_v6].prefix_len = prefix_len;
    self->n_v6++;
}

int main(void)
{
    // A dongle on a typical home LAN: private IPv4, link-local IPv6 only
    // (the ESP32 build has no SLAAC, CONFIG_LWIP_IPV6_AUTOCONFIG is off).
    netloc_self_t lan;
    memset(&lan, 0, sizeof(lan));
    lan.have_v4 = true;
    memcpy(lan.v4_addr, (uint8_t[]){192, 168, 178, 20}, 4);
    memcpy(lan.v4_mask, (uint8_t[]){255, 255, 255, 0}, 4);
    add_v6(&lan, "fe80::1234", 64);

    // The same dongle with a global IPv6 address of the home's prefix (the
    // Linux build, or a host with SLAAC).
    netloc_self_t lan6 = lan;
    add_v6(&lan6, "2001:db8:40:1::20", 64);

    // A dongle whose LAN uses a public IPv4 subnet.
    netloc_self_t public_lan;
    memset(&public_lan, 0, sizeof(public_lan));
    public_lan.have_v4 = true;
    memcpy(public_lan.v4_addr, (uint8_t[]){198, 51, 100, 20}, 4);
    memcpy(public_lan.v4_mask, (uint8_t[]){255, 255, 255, 0}, 4);

    // --- Direct clients, IPv4 ---
    assert(direct("192.168.178.33", &lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("10.0.0.7", &lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("172.16.4.4", &lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("127.0.0.1", &lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("169.254.3.3", &lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("203.0.113.7", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(direct("192.0.2.1", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(direct("::ffff:203.0.113.7", &lan) == NETLOC_CLIENT_OUTSIDE);  // dual stack
    // Refused, but not provably the internet.
    assert(direct("100.64.0.1", &lan) == NETLOC_CLIENT_UNKNOWN);   // CGNAT / VPN
    assert(direct("100.127.255.254", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("0.1.2.3", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("224.0.0.1", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("240.0.0.1", &lan) == NETLOC_CLIENT_UNKNOWN);
    // Just outside the CGNAT range is public again.
    assert(direct("100.128.0.1", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(direct("100.63.255.255", &lan) == NETLOC_CLIENT_OUTSIDE);
    // A public address in the dongle's own subnet is a home device.
    assert(direct("198.51.100.33", &public_lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("198.51.101.33", &public_lan) == NETLOC_CLIENT_OUTSIDE);
    // Without any knowledge of the own interfaces.
    assert(direct("203.0.113.7", NULL) == NETLOC_CLIENT_OUTSIDE);
    assert(direct("192.168.1.2", NULL) == NETLOC_CLIENT_LOCAL);

    // --- Direct clients, IPv6 ---
    assert(direct("::1", &lan) == NETLOC_CLIENT_LOCAL);
    assert(direct("fe80::abcd", &lan) == NETLOC_CLIENT_LOCAL);       // link-local
    assert(direct("fd00:1:2::3", &lan) == NETLOC_CLIENT_LOCAL);      // ULA
    // Global addresses while the home's prefix is unknown (no own global
    // address): never blamed on the internet.
    assert(direct("2001:db8:40:1::33", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("2001:db8:ffff::1", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("2001:db8:ffff::1", NULL) == NETLOC_CLIENT_UNKNOWN);
    // With an own global address: the same /64 is local, another subnet of
    // the home's prefix (same /48) is not reported, a foreign one is.
    assert(direct("2001:db8:40:1::33", &lan6) == NETLOC_CLIENT_LOCAL);
    assert(direct("2001:db8:40:2::33", &lan6) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("2001:db8:40:ff00::1", &lan6) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("2001:db8:41:1::33", &lan6) == NETLOC_CLIENT_OUTSIDE);
    assert(direct("2001:db8:ffff::1", &lan6) == NETLOC_CLIENT_OUTSIDE);
    // Non-global IPv6 outside the local ranges (NAT64, multicast).
    assert(direct("64:ff9b::cb00:7107", &lan6) == NETLOC_CLIENT_UNKNOWN);
    assert(direct("ff02::1", &lan6) == NETLOC_CLIENT_UNKNOWN);

    // --- Unavailable peer address ---
    assert(netloc_classify_client(NULL, NULL, NULL, &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(netloc_classify_client(NULL, "203.0.113.7", NULL, &lan) == NETLOC_CLIENT_UNKNOWN);

    // --- Behind a local reverse proxy ---
    assert(via_xff("127.0.0.1", "192.168.178.40", &lan) == NETLOC_CLIENT_LOCAL);
    assert(via_xff("127.0.0.1", "203.0.113.7", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(via_xff("192.168.178.2", "198.51.100.9, 203.0.113.7", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(via_xff("127.0.0.1", "100.64.1.1", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(via_xff("127.0.0.1", "2001:db8:ffff::1", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(via_xff("127.0.0.1", "2001:db8:ffff::1", &lan6) == NETLOC_CLIENT_OUTSIDE);
    // Home Assistant ingress: the supervisor appends the address of HA core,
    // so the rightmost entry is local even for a browser on the internet.
    assert(via_xff("172.30.32.2", "203.0.113.7, 172.30.32.1", &lan) == NETLOC_CLIENT_LOCAL);
    // Unparsable headers fail closed without blaming the internet.
    assert(via_xff("127.0.0.1", "", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(via_xff("127.0.0.1", "unknown", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(via_xff("127.0.0.1", "203.0.113.7, garbage", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(via_fwd("127.0.0.1", "for=192.168.178.40", &lan) == NETLOC_CLIENT_LOCAL);
    assert(via_fwd("127.0.0.1", "for=203.0.113.7;proto=http", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(via_fwd("127.0.0.1", "for=\"[2001:db8:41::1]:4711\"", &lan6) == NETLOC_CLIENT_OUTSIDE);
    assert(via_fwd("127.0.0.1", "for=_hidden", &lan) == NETLOC_CLIENT_UNKNOWN);
    assert(via_fwd("127.0.0.1", "proto=https", &lan) == NETLOC_CLIENT_UNKNOWN);
    // X-Forwarded-For wins over Forwarded.
    {
        net_addr_t peer = ip("127.0.0.1");
        assert(netloc_classify_client(&peer, "192.168.178.40", "for=203.0.113.7", &lan)
               == NETLOC_CLIENT_LOCAL);
        assert(netloc_classify_client(&peer, "203.0.113.7", "for=192.168.178.40", &lan)
               == NETLOC_CLIENT_OUTSIDE);
    }
    // A remote peer's forwarding header is never trusted, either way.
    assert(via_xff("203.0.113.7", "192.168.178.40", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(via_xff("203.0.113.7", "garbage", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(via_fwd("100.64.0.1", "for=203.0.113.7", &lan) == NETLOC_CLIENT_UNKNOWN);

    // --- The once-a-day latch ---
    const uint32_t day = 24 * 60 * 60;
    netloc_latch_t latch = {0};
    assert(netloc_latch_due(&latch, 1000, day));          // first refusal
    assert(!netloc_latch_due(&latch, 1001, day));         // two within 24 h: one message
    assert(!netloc_latch_due(&latch, 1000 + day - 1, day));
    assert(netloc_latch_due(&latch, 1000 + day, day));    // a day later again
    assert(!netloc_latch_due(&latch, 1000 + day + 5, day));
    // The first call fires even at time 0 / any value.
    netloc_latch_t at_zero = {0};
    assert(netloc_latch_due(&at_zero, 0, day));
    assert(!netloc_latch_due(&at_zero, 0, day));
    // Counter wraparound: elapsed time is taken modulo 2^32.
    netloc_latch_t wrap = {0};
    assert(netloc_latch_due(&wrap, UINT32_MAX - 100, day));
    assert(!netloc_latch_due(&wrap, 50, day));             // 151 s later
    assert(!netloc_latch_due(&wrap, day - 102, day));      // 1 s short of a day
    assert(netloc_latch_due(&wrap, day - 101, day));       // exactly a day later

    printf("test_net_exposure: all checks passed\n");
    return 0;
}
