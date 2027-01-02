#define _GNU_SOURCE
// Exercise the actual SIP BYE builder and response handler with a captured
// transport and platform/config stubs. No ESP-IDF or live PBX is needed.
#include <openssl/evp.h>
#include "../main/sip_register.c"
#include "linux_test_util.h"

static char sent[SIP_TX_BUF_SIZE];
static unsigned sends;
static struct sockaddr_in destination;
static bool fail_send;
static unsigned warnings;
static uint32_t random_value;

const char *config_sip_user(void) { return "776"; }
const char *config_sip_auth_user(void) { return "auth776"; }
const char *config_sip_pass(void) { return "test-password"; }
const char *config_sip_realm(void) { return ""; }
const char *config_contact_host_override(void) { return ""; }
int config_contact_port_override(void) { return 0; }
int config_sip_local_port(void) { return 15060; }
const char *sip_transport_local_ip(const sip_transport_t *t) { (void)t; return "192.168.0.105"; }
const char *sip_transport_via_token(const sip_transport_t *t) { (void)t; return "UDP"; }
const char *sip_transport_uri_param(const sip_transport_t *t) { (void)t; return "udp"; }

int sip_transport_send_to(sip_transport_t *t, const struct sockaddr_in *peer,
                          const void *buf, int len)
{
    (void)t;
    REQUIRE(len > 0 && len < (int)sizeof(sent));
    if (fail_send) return -1;
    memcpy(sent, buf, len);
    sent[len] = '\0';
    destination = *peer;
    sends++;
    return len;
}

int pb_md5(const void *input, size_t len, uint8_t output[16])
{
    unsigned n = 0;
    REQUIRE(EVP_Digest(input, len, output, &n, EVP_md5(), NULL) && n == 16);
    return 0;
}
uint32_t pb_random_u32(void) { return ++random_value; }
uint64_t pb_monotonic_us(void) { return 1000000; }
void pb_log_info(const char *tag, const char *fmt, ...) { (void)tag; (void)fmt; }
void pb_log_warn(const char *tag, const char *fmt, ...) { (void)tag; (void)fmt; warnings++; }
void pb_log_err(const char *tag, const char *fmt, ...) { (void)tag; (void)fmt; }
void announcement_close(announcement_src_t *src) { (void)src; }
void stats_call_ended(uint32_t seq, int64_t duration) { (void)seq; (void)duration; }

static void start(sip_ctx_t *c)
{
    memset(c, 0, sizeof(*c));
    c->dialog = (dialog_t){
        .state = DIALOG_ANSWERED,
        .bye = {
            .call_id = "call-776",
            .remote_uri = "sip:123@192.168.0.250", .from_tag = "remote",
            .our_tag = "local", .contact_uri = "sip:123@192.168.0.250:5060",
            .route = "<sip:192.168.0.250;lr>", .out_cseq = 1,
            .peer = { .sin_family = AF_INET, .sin_port = htons(5060),
                      .sin_addr.s_addr = inet_addr("192.168.0.250") }
        }
    };
    sends = warnings = 0;
    fail_send = false;
    send_bye(c);
    REQUIRE(sends == 1 && c->dialog.state == DIALOG_BYE_SENT);
    REQUIRE(strstr(sent, "CSeq: 2 BYE\r\n") && !strstr(sent, "Authorization:"));
}

static bool response(sip_ctx_t *c, int status, const char *id,
                     unsigned seq, const char *method, const char *branch,
                     const char *headers, const struct sockaddr_in *from)
{
    char msg[2048];
    int len = snprintf(msg, sizeof(msg),
        "SIP/2.0 %d Test\r\nVia: SIP/2.0/UDP 192.168.0.105:15060;"
        "branch=z9hG4bK%s;rport=15060\r\nCall-ID: %s\r\n"
        "CSeq: %u %s\r\n%sContent-Length: 0\r\n\r\n",
        status, branch, id, seq, method, headers);
    REQUIRE(len > 0 && len < (int)sizeof(msg));
    return handle_bye_response(c, msg, len, from);
}

static bool reply(sip_ctx_t *c, int status, const char *headers)
{
    return response(c, status, c->dialog.bye.call_id, c->dialog.bye.out_cseq,
                    "BYE", c->dialog.bye.branch, headers, &destination);
}

int main(void)
{
    static sip_ctx_t c;
    const char *challenge =
        "WWW-Authenticate: Digest realm=\"OpenScape\", nonce=\"nonce1\", "
        "qop=\"auth-int, auth\", opaque=\"opq\", algorithm=MD5\r\n";
    start(&c);
    char original_branch[20];
    snprintf(original_branch, sizeof(original_branch), "%s", c.dialog.bye.branch);
    REQUIRE(reply(&c, 100, ""));
    REQUIRE(c.dialog.state == DIALOG_BYE_SENT && sends == 1);
    REQUIRE(!response(&c, 401, "wrong-call", 2, "BYE", original_branch,
                      challenge, &destination));
    REQUIRE(!response(&c, 401, "call-776", 2, "OPTIONS", original_branch,
                      challenge, &destination));
    REQUIRE(!response(&c, 401, "call-776", 2, "BYE", "wrong-branch",
                      challenge, &destination));
    struct sockaddr_in wrong_peer = destination;
    wrong_peer.sin_port = htons(5061);
    REQUIRE(!response(&c, 401, "call-776", 2, "BYE", original_branch,
                      challenge, &wrong_peer));
    REQUIRE(sends == 1);
    REQUIRE(reply(&c, 401, challenge));
    REQUIRE(sends == 2 && c.dialog.state == DIALOG_BYE_SENT);
    REQUIRE(c.dialog.bye.out_cseq == 3 && strcmp(original_branch, c.dialog.bye.branch));
    REQUIRE(strstr(sent, "BYE sip:123@192.168.0.250:5060 SIP/2.0\r\n"));
    REQUIRE(strstr(sent, "Route: <sip:192.168.0.250;lr>\r\n"));
    REQUIRE(strstr(sent, "Call-ID: call-776\r\n"));
    REQUIRE(strstr(sent, "CSeq: 3 BYE\r\n"));
    REQUIRE(strstr(sent, ";tag=local\r\n") && strstr(sent, ";tag=remote\r\n"));
    REQUIRE(strstr(sent, "Authorization: Digest username=\"auth776\", realm=\"OpenScape\""));
    REQUIRE(strstr(sent, "uri=\"sip:123@192.168.0.250:5060\""));
    REQUIRE(strstr(sent, "qop=auth, nc=00000001") && strstr(sent, "opaque=\"opq\""));
    // Independently calculated MD5 vector. With the deterministic mock RNG,
    // the first BYE branch consumes values 1,2, retry branch 3,4, cnonce 5,6.
    REQUIRE(strstr(sent, "cnonce=\"0500000006000000\""));
    REQUIRE(strstr(sent, "response=\"db4a433a8b65e0a69bb47fd9f617896c\""));
    REQUIRE(!response(&c, 401, "call-776", 2, "BYE", original_branch,
                      challenge, &destination));
    REQUIRE(sends == 2);
    REQUIRE(reply(&c, 200, "") && c.dialog.state == DIALOG_IDLE);

    start(&c);
    REQUIRE(reply(&c, 407, "Proxy-Authenticate: Digest realm=\"r\", nonce=\"n\"\r\n"));
    REQUIRE(strstr(sent, "Proxy-Authorization: Digest") && !strstr(sent, "qop="));
    REQUIRE(strstr(sent, "response=\"1bf671a52a8fa3bcef9e6ec3eec09856\""));
    REQUIRE(reply(&c, 200, "") && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 401, challenge));
    REQUIRE(reply(&c, 401, challenge));
    REQUIRE(sends == 2 && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 401, challenge));
    const char *stale = "WWW-Authenticate: Digest realm=\"r\", nonce=\"fresh\", stale=true\r\n";
    REQUIRE(reply(&c, 401, stale) && sends == 3);
    REQUIRE(strstr(sent, "nonce=\"fresh\""));
    REQUIRE(reply(&c, 401, stale) && sends == 4);
    REQUIRE(reply(&c, 401, stale) && sends == 4 && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 401, "") && sends == 1 && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 401, "WWW-Authenticate: Digest realm=\"r\", nonce=\"n\", algorithm=SHA-256\r\n"));
    REQUIRE(sends == 1 && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 401, "WWW-Authenticate: Digest realm=\"r\", nonce=\"n\", qop=\"auth-int\"\r\n"));
    REQUIRE(sends == 1 && c.dialog.state == DIALOG_IDLE);
    start(&c);
    fail_send = true;
    REQUIRE(reply(&c, 401, challenge) && sends == 1 && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 200, "") && c.dialog.state == DIALOG_IDLE);
    start(&c);
    REQUIRE(reply(&c, 481, "") && c.dialog.state == DIALOG_IDLE && warnings == 0);
    start(&c);
    REQUIRE(reply(&c, 401, "") && warnings == 1);

    // An INVITE can also arrive when the original BYE was already sent.
    for (int status = 401; status <= 407; status += 6) {
        start(&c);
        retire_dialog(&c);
        REQUIRE(c.pending_byes);
        c.dialog.state = DIALOG_ANSWERED;
        snprintf(c.dialog.bye.call_id, sizeof(c.dialog.bye.call_id), "new-call");
        const char *headers = status == 401 ? challenge :
            "Proxy-Authenticate: Digest realm=\"r\", nonce=\"n\"\r\n";
        REQUIRE(response(&c, status, "call-776", 2, "BYE",
                         c.pending_byes->bye.branch, headers, &destination));
        REQUIRE(sends == 2 && strstr(sent, "CSeq: 3 BYE\r\n"));
        REQUIRE(strstr(sent, "Call-ID: call-776\r\n"));
        REQUIRE(strstr(sent, "Route: <sip:192.168.0.250;lr>\r\n"));
        REQUIRE(strstr(sent, status == 401 ? "\r\nAuthorization: Digest" :
                                             "\r\nProxy-Authorization: Digest"));
        REQUIRE(c.pending_byes && c.dialog.state == DIALOG_ANSWERED);
        REQUIRE(response(&c, 200, "call-776", 3, "BYE",
                         c.pending_byes->bye.branch, "", &destination));
        REQUIRE(!c.pending_byes && c.dialog.state == DIALOG_ANSWERED);
        REQUIRE(strcmp(c.dialog.bye.call_id, "new-call") == 0);
    }
    start(&c);
    retire_dialog(&c);
    REQUIRE(c.pending_byes);
    c.dialog.state = DIALOG_ANSWERED;
    expire_pending_byes(&c, c.pending_byes->deadline);
    REQUIRE(!c.pending_byes && c.dialog.state == DIALOG_ANSWERED);
    // Two BYEs in flight: finishing the older one must preserve the newer one.
    start(&c);
    retire_dialog(&c);
    REQUIRE(c.pending_byes);
    c.dialog.bye = c.pending_byes->bye;
    snprintf(c.dialog.bye.call_id, sizeof(c.dialog.bye.call_id), "new-call");
    c.dialog.bye.out_cseq = 1;
    c.dialog.state = DIALOG_ANSWERED;
    send_bye(&c);
    REQUIRE(c.dialog.state == DIALOG_BYE_SENT);
    REQUIRE(response(&c, 481, "call-776", 2, "BYE",
                     c.pending_byes->bye.branch, "", &destination));
    REQUIRE(!c.pending_byes && c.dialog.state == DIALOG_BYE_SENT && warnings == 0);
    REQUIRE(reply(&c, 200, "") && c.dialog.state == DIALOG_IDLE);
    puts("BYE Digest authentication: all tests passed");
    return 0;
}
