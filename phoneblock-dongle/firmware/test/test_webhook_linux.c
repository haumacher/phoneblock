#define _POSIX_C_SOURCE 200809L

// The call webhook (#644) end to end on the Linux build: a listed call is
// posted, through the report_queue worker, to a receiver on 127.0.0.1 with
// the /api/calls JSON of the call; nothing goes out while no URL is set; a
// host outside the home network is refused with a WARN in the log ring.
// Several receivers (#843): a single URL stored by an older version keeps
// working, each call reaches every receiver even when one is down or
// answers with an error, an invalid list is refused naming the line, and
// the test event reaches one saved receiver, marked "test": true, without
// being listed or counted.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "api.h"
#include "cJSON.h"
#include "config.h"
#include "linux_test_util.h"
#include "log_capture.h"
#include "platform.h"
#include "report_queue.h"
#include "stats.h"
#include "time_sync.h"
#include "web.h"
#include "webhook.h"
#include "webhook_list.h"

static int listener;    // receiver A, answers 204
static int listener_b;  // receiver B, answers 500

// Waits up to `timeout_ms` for one POST on `fd` and answers it with
// `reply`. Returns false when none arrived; otherwise `request` holds
// headers and body.
static bool receive_post_on(int fd, const char *reply, char *request,
                            size_t cap, int timeout_ms)
{
    struct pollfd p = { .fd = fd, .events = POLLIN };
    if (poll(&p, 1, timeout_ms) != 1) return false;
    int client = accept(fd, NULL, NULL);
    REQUIRE(client >= 0);

    size_t got = 0;
    for (;;) {
        ssize_t n = recv(client, request + got, cap - 1 - got, 0);
        REQUIRE(n > 0);
        got += (size_t)n;
        request[got] = '\0';
        const char *end = strstr(request, "\r\n\r\n");
        if (!end) continue;
        const char *length = strstr(request, "Content-Length: ");
        REQUIRE(length != NULL);
        if (got >= (size_t)(end + 4 - request) + (size_t)atoi(length + 16)) break;
    }
    size_t length = strlen(reply);
    REQUIRE(send(client, reply, length, 0) == (ssize_t)length);
    close(client);
    return true;
}

static const char REPLY_204[] =
    "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
static const char REPLY_500[] =
    "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

// Receiver A.
static bool receive_post(char *request, size_t cap, int timeout_ms)
{
    return receive_post_on(listener, REPLY_204, request, cap, timeout_ms);
}

// A listening socket on 127.0.0.1; its port goes to `port`.
static int open_listener(uint16_t *port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(fd >= 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = 0,
    };
    REQUIRE(bind(fd, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(listen(fd, 4) == 0);
    socklen_t address_len = sizeof(address);
    REQUIRE(getsockname(fd, (struct sockaddr *)&address, &address_len) == 0);
    *port = ntohs(address.sin_port);
    return fd;
}

// One request to the dongle's own web server; the response lands in
// `response`.
static void http(uint16_t port, const char *message, char *response, size_t cap)
{
    int client = socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(client >= 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(port),
    };
    REQUIRE(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    size_t length = strlen(message);
    REQUIRE(send(client, message, length, 0) == (ssize_t)length);
    size_t got = 0;
    while (got + 1 < cap) {
        ssize_t n = recv(client, response + got, cap - 1 - got, 0);
        if (n == 0) break;
        REQUIRE(n > 0);
        got += (size_t)n;
    }
    response[got] = '\0';
    close(client);
}

// Posts the URL field the way the web UI does (POST /api/config,
// form-encoded); the answer lands in `response`.
static void post_urls(uint16_t port, const char *encoded_url,
                      char *response, size_t cap)
{
    char message[1024];
    snprintf(message, sizeof(message),
             "POST /api/config HTTP/1.1\r\nHost: localhost\r\n"
             "Content-Type: application/x-www-form-urlencoded\r\n"
             "Content-Length: %zu\r\nConnection: close\r\n\r\nwebhook_url=%s",
             strlen("webhook_url=") + strlen(encoded_url), encoded_url);
    http(port, message, response, cap);
}

// Saves the URL field; it must be accepted.
static void save_url(uint16_t port, const char *encoded_url)
{
    char response[2048];
    post_urls(port, encoded_url, response, sizeof(response));
    REQUIRE(strstr(response, "200 OK") != NULL);
}

// Posts the URL field; it must be refused with a message containing `why`.
static void refuse_url(uint16_t port, const char *encoded_url, const char *why)
{
    char response[2048];
    post_urls(port, encoded_url, response, sizeof(response));
    REQUIRE(strstr(response, "400 Bad Request") != NULL);
    REQUIRE(strstr(response, why) != NULL);
    REQUIRE(strstr(response, "Nothing was saved.") != NULL);
}

// Saves one form field the way the web UI does (POST /api/config).
static void save_field(uint16_t port, const char *field)
{
    char message[512], response[2048];
    snprintf(message, sizeof(message),
             "POST /api/config HTTP/1.1\r\nHost: localhost\r\n"
             "Content-Type: application/x-www-form-urlencoded\r\n"
             "Content-Length: %zu\r\nConnection: close\r\n\r\n%s",
             strlen(field), field);
    http(port, message, response, sizeof(response));
    REQUIRE(strstr(response, "200 OK") != NULL);
}

// GET /api/status, parsed. The caller deletes it.
static cJSON *status_json(uint16_t port)
{
    static char response[16384];
    http(port, "GET /api/status HTTP/1.1\r\nHost: localhost\r\n"
               "Connection: close\r\n\r\n", response, sizeof(response));
    cJSON *root = cJSON_Parse(strstr(response, "\r\n\r\n") + 4);
    REQUIRE(root != NULL);
    return root;
}

// The first URL /api/status reports in "url" (older clients); "urls" lists
// all of them and must start with it. Returns the number of URLs.
static int status_url(uint16_t port, char *out, size_t cap)
{
    cJSON *root = status_json(port);
    cJSON *wh = cJSON_GetObjectItem(root, "webhook");
    cJSON *url = cJSON_GetObjectItem(wh, "url");
    REQUIRE(cJSON_IsString(url));
    snprintf(out, cap, "%s", url->valuestring);
    cJSON *urls = cJSON_GetObjectItem(wh, "urls");
    REQUIRE(cJSON_IsArray(urls));
    int n = cJSON_GetArraySize(urls);
    if (n) REQUIRE(strcmp(cJSON_GetArrayItem(urls, 0)->valuestring, out) == 0);
    else REQUIRE(out[0] == '\0');
    cJSON_Delete(root);
    return n;
}

// URL `i` of "urls" in /api/status.
static void status_url_at(uint16_t port, int i, char *out, size_t cap)
{
    cJSON *root = status_json(port);
    cJSON *urls = cJSON_GetObjectItem(cJSON_GetObjectItem(root, "webhook"), "urls");
    cJSON *url = cJSON_GetArrayItem(urls, i);
    REQUIRE(cJSON_IsString(url));
    snprintf(out, cap, "%s", url->valuestring);
    cJSON_Delete(root);
}

// POST /api/webhook/test on a thread of its own: the web server answers
// only once the receiver has, which the main thread plays.
typedef struct {
    uint16_t port;
    int      index;
    char     response[2048];
} test_request_t;

static void *test_request_thread(void *arg)
{
    test_request_t *t = arg;
    char message[256], field[16];
    snprintf(field, sizeof(field), "index=%d", t->index);
    snprintf(message, sizeof(message),
             "POST /api/webhook/test HTTP/1.1\r\nHost: localhost\r\n"
             "Content-Type: application/x-www-form-urlencoded\r\n"
             "Content-Length: %zu\r\nConnection: close\r\n\r\n%s",
             strlen(field), field);
    http(t->port, message, t->response, sizeof(t->response));
    return NULL;
}

// Sends the test event to saved URL `index`. When `fd` >= 0, that receiver
// gets it (answering `reply`) and its request lands in `request`. Returns
// the endpoint's JSON answer; the caller deletes it.
static cJSON *send_test_event(uint16_t port, int index, int fd,
                              const char *reply, char *request, size_t cap)
{
    test_request_t t = { .port = port, .index = index };
    pthread_t thread;
    REQUIRE(pthread_create(&thread, NULL, test_request_thread, &t) == 0);
    if (fd >= 0) REQUIRE(receive_post_on(fd, reply, request, cap, 5000));
    REQUIRE(pthread_join(thread, NULL) == 0);
    const char *body = strstr(t.response, "\r\n\r\n");
    REQUIRE(body != NULL);
    cJSON *root = cJSON_Parse(body + 4);
    REQUIRE(root != NULL);
    if (strstr(t.response, "200 OK")) {
        cJSON *url = cJSON_GetObjectItem(root, "url");
        char saved[WEBHOOK_URL_CAP];
        status_url_at(port, index, saved, sizeof(saved));
        REQUIRE(cJSON_IsString(url) && strcmp(url->valuestring, saved) == 0);
    }
    return root;
}

static void expect_test_result(cJSON *root, const char *result, int status)
{
    REQUIRE(strcmp(cJSON_GetObjectItem(root, "result")->valuestring, result) == 0);
    REQUIRE(cJSON_GetObjectItem(root, "status")->valueint == status);
    REQUIRE(cJSON_IsBool(cJSON_GetObjectItem(root, "ok")));
    REQUIRE(cJSON_IsTrue(cJSON_GetObjectItem(root, "ok")) == (strcmp(result, "accepted") == 0));
    cJSON_Delete(root);
}

// The test event's body: a call in the /api/calls format, "test": true.
static void expect_test_payload(const char *request)
{
    REQUIRE(strncmp(request, "POST /hook HTTP/1.1\r\n", 21) == 0
            || strncmp(request, "POST /b HTTP/1.1\r\n", 18) == 0);
    REQUIRE(strstr(request, "Content-Type: application/json\r\n") != NULL);
    cJSON *call = cJSON_Parse(strstr(request, "\r\n\r\n") + 4);
    REQUIRE(call != NULL);
    REQUIRE(cJSON_IsTrue(cJSON_GetObjectItem(call, "test")));
    REQUIRE(strcmp(cJSON_GetObjectItem(call, "number")->valuestring,
                   "+493023125000") == 0);
    REQUIRE(strcmp(cJSON_GetObjectItem(call, "assessment")->valuestring, "spam") == 0);
    const char *fields[] = { "age_s", "epoch_s", "display", "label", "location",
                             "direct_votes", "range_votes", "wildcard", "duration_s",
                             "called" };
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
        REQUIRE(cJSON_GetObjectItem(call, fields[i]) != NULL);
    cJSON_Delete(call);
}

// Checks the posted JSON against what was recorded.
static void expect_call(const char *request, const char *number,
                        const char *display, const char *called,
                        const char *assessment, int duration_s)
{
    REQUIRE(strncmp(request, "POST /hook HTTP/1.1\r\n", 21) == 0);
    REQUIRE(strstr(request, "Content-Type: application/json\r\n") != NULL);
    REQUIRE(strstr(request, "User-Agent: PhoneBlock-Dongle/") != NULL);
    cJSON *call = cJSON_Parse(strstr(request, "\r\n\r\n") + 4);
    REQUIRE(call != NULL);
    REQUIRE(strcmp(cJSON_GetObjectItem(call, "number")->valuestring, number) == 0);
    REQUIRE(strcmp(cJSON_GetObjectItem(call, "display")->valuestring, display) == 0);
    REQUIRE(strcmp(cJSON_GetObjectItem(call, "assessment")->valuestring,
                   assessment) == 0);
    REQUIRE(cJSON_GetObjectItem(call, "age_s")->valuedouble >= 0);
    REQUIRE(cJSON_GetObjectItem(call, "epoch_s")->valuedouble > 0);
    REQUIRE(cJSON_GetObjectItem(call, "duration_s")->valueint == duration_s);
    cJSON *own = cJSON_GetObjectItem(call, "called");     // left out when not known (#916)
    REQUIRE(called ? own && strcmp(own->valuestring, called) == 0 : own == NULL);
    REQUIRE(cJSON_GetObjectItem(call, "test") == NULL);   // real events unchanged
    cJSON_Delete(call);
}

static bool error_ring_contains(const char *text)
{
    stats_error_t errors[STATS_MAX_ERRORS];
    int n = stats_snapshot_errors(errors, STATS_MAX_ERRORS);
    for (int i = 0; i < n; i++) {
        if (strstr(errors[i].message, text)) return true;
    }
    return false;
}

int main(void)
{
    char config_path[256], calls_dir[256], calls_path[300];
    use_temp_config(config_path, sizeof(config_path));

    uint16_t port_a, port_b, port_down;
    listener = open_listener(&port_a);
    listener_b = open_listener(&port_b);
    int down = open_listener(&port_down);
    close(down);   // nothing listens there: connection refused
    char url[64], url_b[64];
    snprintf(url, sizeof(url), "http://127.0.0.1:%u/hook", (unsigned)port_a);
    snprintf(url_b, sizeof(url_b), "http://127.0.0.1:%u/b", (unsigned)port_b);

    // A single URL as an older version stored it, before #843.
    FILE *old = fopen(config_path, "w");
    REQUIRE(old != NULL);
    fprintf(old, "[phoneblock]\nwebhook_url=%s\n", url);
    fclose(old);

    stats_setup();
    log_capture_start();
    stats_set_clock(time_sync_now_epoch);   // as main_linux.c
    use_temp_calls(calls_dir, sizeof(calls_dir), calls_path, sizeof(calls_path));
    config_load();

    report_queue_start();
    webhook_start();
    web_configure_listener(0, "127.0.0.1");
    web_start();
    uint16_t web_port = web_listening_port();
    REQUIRE(web_port != 0);
    char request[4096];
    char stored[WEBHOOK_URL_CAP];

    // The older version's URL reads as a list of one and still gets calls.
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 1);
    REQUIRE(strcmp(stored, url) == 0);
    stats_record_call("0301234567", "Test", NULL, VERDICT_LEGITIMATE);
    REQUIRE(receive_post(request, sizeof(request), 5000));
    expect_call(request, "0301234567", "Test", NULL, "legitimate", 0);

    // Off: no URL, no POST.
    save_url(web_port, "");
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 0);
    stats_record_call("0301234567", "Test", NULL, VERDICT_LEGITIMATE);
    REQUIRE(!receive_post(request, sizeof(request), 1000));

    // Saved through the web UI's endpoint and reported back by /api/status.
    char encoded[96];
    snprintf(encoded, sizeof(encoded), "http%%3A%%2F%%2F127.0.0.1%%3A%u%%2Fhook",
             (unsigned)port_a);
    save_url(web_port, encoded);
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 1);
    REQUIRE(strcmp(stored, url) == 0);

    // https is refused on storing, naming the line; the URL stays as it was.
    refuse_url(web_port, "https%3A%2F%2Fhomeassistant.local%2Fhook", "webhook_url line 1");
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 1);
    REQUIRE(strcmp(stored, url) == 0);

    // A legitimate call goes out at once.
    stats_record_call("0301234567", "Test", NULL, VERDICT_LEGITIMATE);
    REQUIRE(receive_post(request, sizeof(request), 5000));
    expect_call(request, "0301234567", "Test", NULL, "legitimate", 0);

    // A spam call is answered: it is posted when it ends, as sip_register.c
    // reports it, with its duration (here a caller who hung up after 4 s).
    stats_record_call("0309876543", "", "+493012345601", VERDICT_SPAM);
    REQUIRE(!receive_post(request, sizeof(request), 1000));
    stats_call_ended(stats_last_call_seq(), 4200000);
    REQUIRE(receive_post(request, sizeof(request), 5000));
    expect_call(request, "0309876543", "", "+493012345601", "spam", 4);

    // Three receivers (#843), with CRLF and a blank line as a browser may
    // send them: B answers 500, the second is down, A accepts.
    char three[512];
    snprintf(three, sizeof(three),
             "http%%3A%%2F%%2F127.0.0.1%%3A%u%%2Fb%%0D%%0A%%0D%%0A"
             "http%%3A%%2F%%2F127.0.0.1%%3A%u%%2Fdown%%0D%%0A"
             "http%%3A%%2F%%2F127.0.0.1%%3A%u%%2Fhook%%0D%%0A",
             (unsigned)port_b, (unsigned)port_down, (unsigned)port_a);
    save_url(web_port, three);
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 3);
    REQUIRE(strcmp(stored, url_b) == 0);
    status_url_at(web_port, 2, stored, sizeof(stored));
    REQUIRE(strcmp(stored, url) == 0);

    // Each call goes to all of them in turn: B's error and the dead one do
    // not keep A from getting it.
    stats_record_call("0301111111", "Drei", "03012345602", VERDICT_LEGITIMATE);
    REQUIRE(receive_post_on(listener_b, REPLY_500, request, sizeof(request), 5000));
    REQUIRE(strstr(request, "\"number\":\"0301111111\"") != NULL);
    REQUIRE(receive_post(request, sizeof(request), 10000));
    expect_call(request, "0301111111", "Drei", "03012345602", "legitimate", 0);
    bool logged = false;
    for (int i = 0; i < 20 && !logged; i++) {
        logged = error_ring_contains("HTTP 500");
        if (!logged) pb_task_sleep_ms(50);
    }
    REQUIRE(logged);

    // Stored space-separated under the old key, which the Linux settings
    // file (one line per key) keeps across a restart.
    config_load();
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 3);
    REQUIRE(strcmp(stored, url_b) == 0);

    // A fourth URL and an invalid line are refused, naming the line, and
    // nothing is saved.
    char four[640];
    snprintf(four, sizeof(four), "%shttp%%3A%%2F%%2F127.0.0.1%%2Ffour", three);
    refuse_url(web_port, four, "webhook_url line 5 (more than 3 URLs)");
    refuse_url(web_port, "http%3A%2F%2Fa%2F1%0Aftp%3A%2F%2Fb%2F2", "webhook_url line 2");
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 3);
    REQUIRE(strcmp(stored, url_b) == 0);

    // The test event: to one saved URL by its index, with the receiver's
    // answer. Not listed, not counted, so no webhook of its own follows.
    stats_calls_info_t calls_before, calls_after;
    stats_calls_info(&calls_before);
    stats_counters_t counters_before, counters_after;
    stats_snapshot_counters(&counters_before);

    expect_test_result(send_test_event(web_port, 0, listener_b, REPLY_500,
                                       request, sizeof(request)), "http", 500);
    expect_test_payload(request);
    expect_test_result(send_test_event(web_port, 1, -1, NULL, NULL, 0),
                       "unreachable", 0);
    expect_test_result(send_test_event(web_port, 2, listener, REPLY_204,
                                       request, sizeof(request)), "accepted", 204);
    expect_test_payload(request);
    cJSON *none = send_test_event(web_port, 3, -1, NULL, NULL, 0);
    REQUIRE(strcmp(cJSON_GetObjectItem(none, "code")->valuestring, "no_url") == 0);
    cJSON_Delete(none);

    stats_calls_info(&calls_after);
    stats_snapshot_counters(&counters_after);
    REQUIRE(calls_after.count == calls_before.count);
    REQUIRE(calls_after.newest_seq == calls_before.newest_seq);
    REQUIRE(counters_after.total_calls == counters_before.total_calls);
    REQUIRE(counters_after.spam_blocked == counters_before.spam_blocked);
    REQUIRE(!receive_post(request, sizeof(request), 500));
    REQUIRE(!receive_post_on(listener_b, REPLY_500, request, sizeof(request), 200));

    // TEST-NET-1 is neither private nor on our subnet: refused before any
    // connection, with the reason in the web UI's log ring.
    save_url(web_port, "http%3A%2F%2F192.0.2.1%2Fhook");
    stats_record_call("0301234567", "Test", NULL, VERDICT_LEGITIMATE);
    bool refused = false;
    for (int i = 0; i < 50 && !refused; i++) {
        pb_task_sleep_ms(100);
        refused = error_ring_contains("not in the home network");
    }
    REQUIRE(refused);
    REQUIRE(!receive_post(request, sizeof(request), 200));
    expect_test_result(send_test_event(web_port, 0, -1, NULL, NULL, 0),
                       "not_local", 0);

    // Empty switches it off again.
    save_url(web_port, "");
    REQUIRE(status_url(web_port, stored, sizeof(stored)) == 0);

    // The other additive /api/status fields of 1.7.0, on the same server.
    // "Only blocked calls" in the mail (issue #556): off by default, saved
    // like the other mail toggles, and saving something else leaves it be.
    cJSON *st = status_json(web_port);
    cJSON *mail = cJSON_GetObjectItem(st, "mail");
    REQUIRE(cJSON_IsFalse(cJSON_GetObjectItem(mail, "spam_only")));
    REQUIRE(cJSON_IsFalse(cJSON_GetObjectItem(mail, "on_spam")));
    // The API failure state (issue #551): no call made yet, no failure.
    cJSON *pb = cJSON_GetObjectItem(st, "phoneblock");
    REQUIRE(cJSON_IsFalse(cJSON_GetObjectItem(pb, "last_api_failed")));
    REQUIRE(cJSON_GetObjectItem(pb, "last_api_error") == NULL);
    REQUIRE(cJSON_IsNumber(cJSON_GetObjectItem(pb, "last_api_ms")));
    // The stable device id (#850): the UUID config_load() minted, the same
    // on every poll.
    cJSON *dev = cJSON_GetObjectItem(st, "device_id");
    REQUIRE(cJSON_IsString(dev));
    REQUIRE(strlen(dev->valuestring) == 36);
    REQUIRE(dev->valuestring[8] == '-' && dev->valuestring[14] == '4');
    REQUIRE(strcmp(dev->valuestring, config_device_id()) == 0);
    cJSON *again = status_json(web_port);
    REQUIRE(strcmp(cJSON_GetObjectItem(again, "device_id")->valuestring,
                   dev->valuestring) == 0);
    cJSON_Delete(again);
    cJSON_Delete(st);
    save_field(web_port, "mail_spam_only=1");
    REQUIRE(config_mail_spam_only());
    save_field(web_port, "mail_on_spam=1");
    st = status_json(web_port);
    mail = cJSON_GetObjectItem(st, "mail");
    REQUIRE(cJSON_IsTrue(cJSON_GetObjectItem(mail, "spam_only")));
    REQUIRE(cJSON_IsTrue(cJSON_GetObjectItem(mail, "on_spam")));
    cJSON_Delete(st);
    save_field(web_port, "mail_spam_only=0");
    REQUIRE(!config_mail_spam_only());

    // A failed API call shows up as its cause.
    api_failure_t failure = { .kind = API_FAIL_CONNECT, .elapsed_us = 10000000 };
    snprintf(failure.detail, sizeof(failure.detail), "%s", "Couldn't connect to server");
    snprintf(failure.call, sizeof(failure.call), "%s", "test");
    api_phases_t phases = { .valid = true, .total_us = 10000000 };
    stats_record_api_result(&phases, &failure);
    st = status_json(web_port);
    pb = cJSON_GetObjectItem(st, "phoneblock");
    REQUIRE(cJSON_IsTrue(cJSON_GetObjectItem(pb, "last_api_failed")));
    REQUIRE(cJSON_GetObjectItem(pb, "last_api_ms")->valuedouble == 0);
    cJSON *error = cJSON_GetObjectItem(pb, "last_api_error");
    REQUIRE(strcmp(cJSON_GetObjectItem(error, "kind")->valuestring, "connect") == 0);
    REQUIRE(strcmp(cJSON_GetObjectItem(error, "call")->valuestring, "test") == 0);
    REQUIRE(strcmp(cJSON_GetObjectItem(error, "detail")->valuestring,
                   "Couldn't connect to server") == 0);
    REQUIRE(cJSON_GetObjectItem(error, "elapsed_ms")->valuedouble == 10000);
    REQUIRE(cJSON_GetObjectItem(error, "ago_s")->valuedouble >= 0);
    cJSON_Delete(st);

    web_stop();
    close(listener);
    close(listener_b);
    unlink(config_path);
    unlink(calls_path);
    rmdir(calls_dir);
    puts("test_webhook_linux: all tests passed");
    return 0;
}
