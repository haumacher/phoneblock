// Probe for #476: the exposure classifier composed with address spellings a
// real peer or proxy produces — IPv4 clients seen as v4-mapped IPv6 on a
// dual-stack socket, ports in X-Forwarded-For and Forwarded, quoted IPv6 in
// Forwarded. Documentation ranges only.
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

static netloc_client_t cls(const char *peer, const char *xff, const char *fwd,
                           const netloc_self_t *self)
{
    net_addr_t a = ip(peer);
    return netloc_classify_client(&a, xff, fwd, self);
}

int main(void)
{
    netloc_self_t lan;
    memset(&lan, 0, sizeof(lan));
    lan.have_v4 = true;
    memcpy(lan.v4_addr, (uint8_t[]){192, 168, 178, 20}, 4);
    memcpy(lan.v4_mask, (uint8_t[]){255, 255, 255, 0}, 4);

    // v4-mapped peers classify like the plain IPv4 address.
    assert(cls("::ffff:203.0.113.9", NULL, NULL, &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(cls("::ffff:192.168.178.33", NULL, NULL, &lan) == NETLOC_CLIENT_LOCAL);
    assert(cls("::ffff:100.64.0.5", NULL, NULL, &lan) == NETLOC_CLIENT_UNKNOWN);

    // A v4-mapped local proxy passes the forwarded client on.
    assert(cls("::ffff:127.0.0.1", "203.0.113.7", NULL, &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(cls("::ffff:192.168.178.2", "192.168.178.40", NULL, &lan) == NETLOC_CLIENT_LOCAL);

    // Forwarded with quoted IPv6 and a port, and with a quoted IPv4:port.
    assert(cls("127.0.0.1", NULL, "for=\"203.0.113.7:4711\"", &lan) == NETLOC_CLIENT_OUTSIDE);
    assert(cls("127.0.0.1", NULL, "for=\"192.168.178.40:4711\";proto=http", &lan) == NETLOC_CLIENT_LOCAL);
    assert(cls("127.0.0.1", NULL, "for=192.0.2.60;proto=http, for=\"[fe80::1]:80\"", &lan)
           != NETLOC_CLIENT_OUTSIDE);

    printf("test_net_exposure_probe: all checks passed\n");
    return 0;
}
