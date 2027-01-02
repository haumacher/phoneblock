#define _GNU_SOURCE

// A blocked call is answered before it is listed (sip_register.c, #950): the
// phones ring until the 200 OK, and writing the call list and updating the
// display took up to a second on the T-Dongle-S3. Over a real UDP socket.
//  * When the list is written, the caller already has the 200 OK.
//  * The call is listed with its data and under the number that the recording
//    and the duration use, before handle_invite() returns to the receive loop.
//  * A call that is let through is listed as before and not answered.
//  * A blocked call that comes during another one does not wait for the
//    duration of the first to be written either.

#include <errno.h>
#include <poll.h>

// The SIP side is static: handle_invite() is called as the receive loop does.
#include "../main/sip_register.c"
#include "linux_test_util.h"

static int s_caller = -1;                  // the caller's SIP socket
static struct sockaddr_in s_caller_addr;

static int  s_listed;                      // calls listed since place_call()
static bool s_answered_when_listed;

// Whether the dongle has sent a 200 OK since the last call; takes all
// responses off the socket.
static bool got_200(void)
{
    static char b[4096];
    bool ok = false;
    ssize_t n;
    while ((n = recv(s_caller, b, sizeof(b) - 1, MSG_DONTWAIT)) > 0) {
        b[n] = '\0';
        if (strncmp(b, "SIP/2.0 200 ", 12) == 0) ok = true;
    }
    return ok;
}

// The hook runs on the recording task when a call was just listed.
static void on_listed(uint32_t keep_from)
{
    (void)keep_from;
    s_listed++;
    s_answered_when_listed = got_200();
}

static uint32_t s_ended;                   // the call that ended last
static bool     s_answered_when_ended;

// Runs on the recording task when the duration of a blocked call was written.
static void on_ended(uint32_t seq)
{
    s_ended = seq;
    s_answered_when_ended = s_answered_when_listed || got_200();
}

// Returns whether the call was answered.
static bool place_call(sip_ctx_t *c, const char *from)
{
    static int calls;
    char req[1024];
    int len = snprintf(req, sizeof(req),
        "INVITE sip:dongle@127.0.0.1 SIP/2.0\r\n"
        "Via: SIP/2.0/UDP 127.0.0.1:%d;branch=z9hG4bK950\r\n"
        "From: %s;tag=1\r\n"
        "To: <sip:dongle@127.0.0.1>\r\n"
        "Call-ID: call-950-%d\r\n"
        "CSeq: 1 INVITE\r\n"
        "P-Called-Party-ID: <sip:+493012345601@127.0.0.1>\r\n"
        "Content-Length: 0\r\n\r\n", ntohs(s_caller_addr.sin_port), from, ++calls);
    REQUIRE(len < (int)sizeof(req));
    s_listed = 0;
    s_answered_when_listed = false;
    handle_invite(c, req, len, &s_caller_addr);
    return got_200() || s_answered_when_listed;
}

static void check_blocked(sip_ctx_t *c, const char *from, const char *number,
                          const char *display, pb_assessment_t assessment)
{
    uint32_t before = stats_last_call_seq();
    REQUIRE(place_call(c, from));
    REQUIRE(s_listed == 1);
    REQUIRE(s_answered_when_listed);

    dialog_t *d = &c->dialog;
    REQUIRE(d->state == DIALOG_ANSWERED);
    REQUIRE(d->call_seq != 0 && d->call_seq != before);
    REQUIRE(d->call_seq == stats_last_call_seq());

    stats_call_t call;
    REQUIRE(stats_get_call(d->call_seq, &call));
    REQUIRE(strcmp(call.number, number) == 0);
    REQUIRE(strcmp(call.display, display) == 0);
    REQUIRE(strcmp(call.called, "+493012345601") == 0);
    REQUIRE(call.verdict == VERDICT_SPAM && call.assessment == assessment);
    // The call began before it was answered.
    REQUIRE(call.at_us <= d->answered_at_us);

    uint32_t seq = d->call_seq;
    d->answered_at_us -= 7 * 1000000;      // seven seconds later
    end_answered_call(d);
    REQUIRE(stats_get_call(seq, &call) && call.duration_s == 7);
    dialog_clear(d);
}

// Invalid external numbers and unprefixed internal extensions do not reach
// the number lookup. The real INVITE handling keeps their raw identity.
static void check_unlooked_up(sip_ctx_t *c, const char *from, const char *number,
                              pb_assessment_t expected)
{
    REQUIRE(!place_call(c, from));
    REQUIRE(s_listed == 1);
    REQUIRE(c->dialog.state == DIALOG_PROCEEDING && c->dialog.call_seq == 0);
    stats_call_t call;
    REQUIRE(stats_get_call(stats_last_call_seq(), &call));
    REQUIRE(strcmp(call.number, number) == 0);
    REQUIRE(call.verdict == VERDICT_LEGITIMATE && call.assessment == expected);
    dialog_clear(&c->dialog);
}

int main(void)
{
    char config_path[256], calls_path[300];
    use_temp_config(config_path, sizeof(config_path));
    config_load();
    config_update_t cfg = { .accept_test_calls = "1", .spam_names = "Gewinnspiel" };
    REQUIRE(config_update(&cfg) == 0);
    snprintf(calls_path, sizeof(calls_path), "%s.calls", config_path);
    stats_setup();
    REQUIRE(stats_calls_open(calls_path));
    stats_set_drop_hook(on_listed);

    s_caller = socket(AF_INET, SOCK_DGRAM, 0);
    s_caller_addr = (struct sockaddr_in){ .sin_family = AF_INET,
                                          .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    socklen_t alen = sizeof(s_caller_addr);
    REQUIRE(s_caller >= 0 && bind(s_caller, (struct sockaddr *)&s_caller_addr, alen) == 0);
    REQUIRE(getsockname(s_caller, (struct sockaddr *)&s_caller_addr, &alen) == 0);

    static sip_ctx_t ctx;
    ctx.transport = sip_transport_open("udp", "127.0.0.1", 5060, "", 0);
    REQUIRE(ctx.transport);

    stats_counters_t counters;
    check_blocked(&ctx, "<sip:*123@127.0.0.1>", "*123", "", PB_ASSESS_TEST);
    stats_snapshot_counters(&counters);
    REQUIRE(counters.total_calls == 0);    // a test call does not count
    check_blocked(&ctx, "\"Gewinnspiel Nord\" <sip:+4930701701@127.0.0.1>", "+4930701701",
                  "Gewinnspiel Nord", PB_ASSESS_NAME_PATTERN);
    stats_snapshot_counters(&counters);
    REQUIRE(counters.total_calls == 1 && counters.spam_blocked == 1);

    // A second blocked call while the first is still answered.
    REQUIRE(place_call(&ctx, "<sip:*124@127.0.0.1>"));
    uint32_t first = ctx.dialog.call_seq;
    ctx.dialog.answered_at_us -= 9 * 1000000;
    stats_set_call_listener(on_ended);
    REQUIRE(place_call(&ctx, "<sip:*125@127.0.0.1>"));
    REQUIRE(s_answered_when_listed);
    REQUIRE(s_ended == first && s_answered_when_ended);
    stats_set_call_listener(NULL);
    REQUIRE(ctx.dialog.state == DIALOG_ANSWERED && ctx.dialog.call_seq == first + 1);
    stats_call_t call;
    REQUIRE(stats_get_call(first, &call) && call.duration_s == 9);
    REQUIRE(stats_get_call(first + 1, &call) && call.duration_s == 0);
    dialog_clear(&ctx.dialog);

    // A contact: listed at once, not answered, nothing to end later.
    REQUIRE(!place_call(&ctx, "\"Oma\" <sip:+4930702702@127.0.0.1>"));
    REQUIRE(s_listed == 1);
    REQUIRE(ctx.dialog.state == DIALOG_PROCEEDING && ctx.dialog.call_seq == 0);
    stats_snapshot_counters(&counters);
    REQUIRE(counters.total_calls == 2 && counters.legitimate == 1);
    dialog_clear(&ctx.dialog);

    // PBX mode is configured by the service at startup. Test national and
    // international external numbers, malformed numbers and internal calls
    // of different lengths, without a real PhoneBlock API or PBX.
    REQUIRE(sip_register_set_pbx_access_prefix("0"));
    REQUIRE(!sip_register_set_pbx_access_prefix("0x"));
    check_blocked(&ctx, "\"Gewinnspiel\" <sip:0017612345678@127.0.0.1>",
                  "+4917612345678", "Gewinnspiel", PB_ASSESS_NAME_PATTERN);
    check_blocked(&ctx, "\"Gewinnspiel\" <sip:00031612345678@127.0.0.1>",
                  "+31612345678", "Gewinnspiel", PB_ASSESS_NAME_PATTERN);
    check_blocked(&ctx, "\"Gewinnspiel\" <sip:+31612345678@127.0.0.1>",
                  "+31612345678", "Gewinnspiel", PB_ASSESS_NAME_PATTERN);
    check_unlooked_up(&ctx, "<sip:12@127.0.0.1>", "12", PB_ASSESS_LEGITIMATE);
    check_unlooked_up(&ctx, "<sip:100@127.0.0.1>", "100", PB_ASSESS_LEGITIMATE);
    check_unlooked_up(&ctx, "<sip:12345@127.0.0.1>", "12345", PB_ASSESS_LEGITIMATE);
    check_unlooked_up(&ctx, "<sip:00176abc@127.0.0.1>", "00176abc", PB_ASSESS_LEGITIMATE);
    check_unlooked_up(&ctx, "<sip:+4912345678901234@127.0.0.1>", "+4912345678901234", PB_ASSESS_UNKNOWN);
    check_unlooked_up(&ctx, "<sip:anonymous@127.0.0.1>", "", PB_ASSESS_UNKNOWN);
    check_blocked(&ctx, "<sip:*123@127.0.0.1>", "*123", "", PB_ASSESS_TEST);

    REQUIRE(sip_register_set_pbx_access_prefix(""));
    check_blocked(&ctx, "\"Gewinnspiel\" <sip:0017612345678@127.0.0.1>",
                  "+17612345678", "Gewinnspiel", PB_ASSESS_NAME_PATTERN);
    sip_transport_close(ctx.transport);
    close(s_caller);
    stats_calls_close();
    unlink(calls_path);
    unlink(config_path);
    printf("test_invite_linux: all tests passed\n");
    return 0;
}
