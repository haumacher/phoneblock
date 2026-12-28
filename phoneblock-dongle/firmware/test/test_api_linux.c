#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "api.h"
#include "config.h"
#include "linux_test_util.h"
#include "log_capture.h"
#include "selftest.h"
#include "stats.h"

static int server_fd;

// Reads one request: headers plus the Content-Length body, if any.
static void recv_request(int client, char *request, size_t cap)
{
    size_t got = 0;
    for (;;) {
        ssize_t n = recv(client, request + got, cap - 1 - got, 0);
        REQUIRE(n > 0);
        got += (size_t)n;
        request[got] = '\0';
        const char *end = strstr(request, "\r\n\r\n");
        if (!end) continue;
        const char *length = strstr(request, "Content-Length: ");
        size_t body = length ? (size_t)atoi(length + 16) : 0;
        if (got >= (size_t)(end + 4 - request) + body) return;
    }
}

// One expected request and the canned answer.
typedef struct {
    const char *request_line;   // must occur in the request
    const char *body_part;      // must occur in the request body, or NULL
    const char *status;         // e.g. "200 OK"
    const char *content_type;
    const char *body;
} exchange_t;

static const exchange_t EXCHANGES[] = {
    // The name in the account comes with the self-test. An older server
    // still answers "ok", which leaves the stored name alone.
    { "GET /api/test?format=json ", NULL, "200 OK", "application/json",
      "{\"name\":\"Oma \\\"K\xC3\xB6ln\\\"\"}" },
    { "GET /api/test?format=json ", NULL, "200 OK", "text/plain", "ok" },
    // Renamed: the server's version counts. Refused: nothing changes.
    { "PUT /api/device ", "{\"name\":\" \\\"Garage\\\" \"}", "200 OK", "application/json",
      "{\"name\":\"\\\"Garage\\\"\"}" },
    { "PUT /api/device ", NULL, "404 Not Found", "text/html", "<html></html>" },
    { "GET /api/test?format=json ", NULL, "200 OK", "application/json", "{\"name\":\"\"}" },
    { "GET /api/check-prefix?sha1=", NULL, "200 OK", "application/json",
      "{\"numbers\":[{\"phone\":\"+49301234567\",\"votes\":4,\"label\":\"Loopback\",\"location\":\"Test\"}],\"range10\":[],\"range100\":[]}" },
    { "POST /api/report-call/0049301234567 ", NULL, "204 No Content", "text/plain", "" },
    { "POST /api/rate ", "\"comment\":\"say \\\"hi\\\"\"", "200 OK", "application/json", "{}" },
    { "POST /api/dongle/log ", "W (1) sip: test line", "200 OK", "text/plain", "" },
    { "GET /api/test?format=json ", NULL, "401 Unauthorized", "text/plain", "bad token" },
    // A proxy's error page instead of the server (#532).
    { "GET /api/test?format=json ", NULL, "502 Bad Gateway", "text/html",
      "<!doctype html><html lang=\"en\"><head><title>HTTP Status 502 \xE2\x80\x93 "
      "Bad Gateway</title><style type=\"text/css\">body {font-family:Tahoma,"
      "Arial,sans-serif;}</style></head><body><h1>HTTP Status 502</h1></body></html>" },
};
#define EXCHANGE_COUNT (sizeof(EXCHANGES) / sizeof(EXCHANGES[0]))

static void *serve_test_endpoint(void *unused)
{
    (void)unused;
    for (size_t i = 0; i < EXCHANGE_COUNT; i++) {
        const exchange_t *x = &EXCHANGES[i];
        int client = accept(server_fd, NULL, NULL);
        REQUIRE(client >= 0);
        char request[4096];
        recv_request(client, request, sizeof(request));
        REQUIRE(strstr(request, "Authorization: Bearer linux-api-test") != NULL);
        REQUIRE(strstr(request, "User-Agent: PhoneBlock-Dongle/") != NULL);
        // The Linux build tells itself apart from a dongle (pb_platform_tag()).
        REQUIRE(strstr(request, " (Linux") != NULL);
        REQUIRE(strstr(request, x->request_line) != NULL);
        if (x->body_part) REQUIRE(strstr(request, x->body_part) != NULL);
        char response[512];
        int response_len = snprintf(response, sizeof(response),
            "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
            "Connection: close\r\n\r\n%s", x->status, x->content_type,
            strlen(x->body), x->body);
        REQUIRE(response_len > 0 && (size_t)response_len < sizeof(response));
        REQUIRE(send(client, response, (size_t)response_len, 0) == response_len);
        close(client);
    }
    return NULL;
}

int main(void)
{
    char config_path[256];
    use_temp_config(config_path, sizeof(config_path));
    config_load();

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(server_fd >= 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = 0,
    };
    REQUIRE(bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(listen(server_fd, 1) == 0);
    socklen_t address_len = sizeof(address);
    REQUIRE(getsockname(server_fd, (struct sockaddr *)&address, &address_len) == 0);

    char base_url[64];
    snprintf(base_url, sizeof(base_url), "http://127.0.0.1:%u",
             (unsigned)ntohs(address.sin_port));
    config_update_t update = {
        .phoneblock_base_url = base_url,
        .phoneblock_token = "linux-api-test",
    };
    REQUIRE(config_update(&update) == 0);

    stats_setup();
    log_capture_start();
    phoneblock_api_init();
    pthread_t server_thread;
    REQUIRE(pthread_create(&server_thread, NULL, serve_test_endpoint, NULL) == 0);

    api_phases_t phases = {0};
    REQUIRE(phoneblock_selftest(&phases, false) == PB_SELFTEST_OK);
    REQUIRE(phases.valid);
    REQUIRE(phases.total_us > 0);
    static const char oma[] = "Oma \"K\xC3\xB6ln\"";
    REQUIRE(strcmp(config_device_name(), oma) == 0);
    config_load();
    REQUIRE(strcmp(config_device_name(), oma) == 0);
    REQUIRE(phoneblock_selftest(NULL, false) == PB_SELFTEST_OK);
    REQUIRE(strcmp(config_device_name(), oma) == 0);
    REQUIRE(phoneblock_set_device_name(" \"Garage\" "));
    REQUIRE(strcmp(config_device_name(), "\"Garage\"") == 0);
    REQUIRE(!phoneblock_set_device_name("Keller"));
    REQUIRE(strcmp(config_device_name(), "\"Garage\"") == 0);
    REQUIRE(phoneblock_selftest(NULL, false) == PB_SELFTEST_OK);
    REQUIRE(config_device_name()[0] == '\0');
    pb_check_result_t result;
    REQUIRE(phoneblock_check("+49301234567", &result, NULL) == VERDICT_SPAM);
    REQUIRE(result.direct_votes == 4);
    REQUIRE(strcmp(result.label, "Loopback") == 0);
    REQUIRE(phoneblock_report_call("+49301234567"));
    REQUIRE(phoneblock_rate("+49301234567", "B_MISSED", "say \"hi\""));
    static const char log_body[] = "W (1) sip: test line\n";
    REQUIRE(phoneblock_post_log(log_body, sizeof(log_body) - 1) == 200);
    REQUIRE(api_token_is_valid());
    // A rejected token fails the self-test and flips the token flag.
    // The server answered: an error, even if the caller would retry (#914).
    REQUIRE(phoneblock_selftest(NULL, true) == PB_SELFTEST_REJECTED);
    REQUIRE(!api_token_is_valid());
    // A failure names the URL and shows a body in short: an HTML page by
    // its title, a text quoted (#532).
    stats_error_t errors[4];
    REQUIRE(stats_snapshot_errors(errors, 4) >= 1);
    char expected[2 * STATS_ERROR_MSG_LEN];
    snprintf(expected, sizeof(expected),
             "self-test: HTTP 401 from %s/api/test: \"bad token\"", base_url);
    REQUIRE(strcmp(errors[0].message, expected) == 0);
    REQUIRE(errors[0].level == STATS_LOG_LEVEL_ERROR);
    // A 502 is the server's problem, not the token's.
    REQUIRE(phoneblock_selftest(NULL, false) == PB_SELFTEST_SERVER);
    REQUIRE(stats_snapshot_errors(errors, 4) >= 1);
    snprintf(expected, sizeof(expected),
             "self-test: HTTP 502 from %s/api/test: "
             "HTML page \"HTTP Status 502 \xE2\x80\x93 Bad Gateway\"", base_url);
    REQUIRE(strcmp(errors[0].message, expected) == 0);
    REQUIRE(pthread_join(server_thread, NULL) == 0);

    // Issue #551: a failed call is recorded as its cause, not as a latency.
    // The 401 and 502 above answered, but are no success: HTTP failures,
    // the most recent one recorded.
    stats_counters_t c;
    stats_snapshot_counters(&c);
    REQUIRE(c.last_api_failed);
    REQUIRE(c.last_api_failure.kind == API_FAIL_HTTP);
    REQUIRE(c.last_api_failure.http_status == 502);
    REQUIRE(strcmp(c.last_api_failure.call, "test") == 0);
    int64_t last_ok_us = c.last_api_duration_us;
    REQUIRE(last_ok_us > 0);
    // Nothing listens on port 1: the connection never comes up.
    config_update_t unreachable = { .phoneblock_base_url = "http://127.0.0.1:1" };
    REQUIRE(config_update(&unreachable) == 0);
    REQUIRE(phoneblock_selftest(NULL, false) == PB_SELFTEST_UNREACHABLE);
    stats_snapshot_counters(&c);
    REQUIRE(c.last_api_failed);
    REQUIRE(c.last_api_failure.kind == API_FAIL_CONNECT);
    REQUIRE(c.last_api_failure.detail[0] != '\0');
    REQUIRE(c.last_api_duration_us == last_ok_us);

    // Issue #914: the scheduled self-test is retried once. The first failure
    // is only a warning, so that it sends no status mail (mail.c looks for new
    // errors), but the dashboard may show it. Nothing is uploaded either:
    // even with an unsent error in the ring there is no attempt that fails.
    stats_clear_errors();
    stats_record_error(STATS_LOG_LEVEL_ERROR, "test", "not sent yet");
    REQUIRE(config_crash_report_enabled());
    REQUIRE(!selftest_run(true));
    int n = stats_snapshot_errors(errors, 4);
    REQUIRE(n == 2);
    REQUIRE(errors[0].level == STATS_LOG_LEVEL_WARN);
    REQUIRE(strncmp(errors[0].message, "self-test transport: ", 21) == 0);
    stats_snapshot_counters(&c);
    REQUIRE(c.last_api_failed);
    // The retry fails too: an error, as before.
    stats_clear_errors();
    REQUIRE(!selftest_run(false));
    n = stats_snapshot_errors(errors, 4);
    REQUIRE(n == 2);
    REQUIRE(errors[1].level == STATS_LOG_LEVEL_ERROR);
    REQUIRE(strncmp(errors[1].message, "self-test transport: ", 21) == 0);
    REQUIRE(strncmp(errors[0].message, "log upload transport: ", 22) == 0);

    close(server_fd);
    REQUIRE(config_erase() == 0);
    unlink(config_path);
    unsetenv("PHONEBLOCK_CONFIG_FILE");
    puts("test_api_linux: all tests passed");
    return 0;
}
