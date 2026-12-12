#define _POSIX_C_SOURCE 200809L

// The once-a-day report of a request from the internet that the gate refused
// (#476), through the real Linux web server, log sink and error ring. The
// test client connects over loopback, so an internet client is simulated the
// way a local reverse proxy forwards one: with X-Forwarded-For. Addresses
// from the documentation ranges stand in for public ones.

#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "config.h"
#include "linux_test_util.h"
#include "log_capture.h"
#include "stats.h"
#include "web.h"

static const char k_report[] = "request from the internet refused: "
                               "check the port forwarding in your router";

static void request(uint16_t port, const char *headers,
                    char *response, size_t capacity)
{
    char message[512];
    int length = snprintf(message, sizeof(message),
        "GET /api/status HTTP/1.1\r\nHost: localhost\r\n%s"
        "Connection: close\r\n\r\n", headers);
    REQUIRE(length > 0 && (size_t)length < sizeof(message));

    int client = socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(client >= 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(port),
    };
    REQUIRE(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(send(client, message, (size_t)length, 0) == length);

    size_t received = 0;
    while (received + 1 < capacity) {
        ssize_t count = recv(client, response + received,
                             capacity - received - 1, 0);
        if (count == 0) break;
        REQUIRE(count > 0);
        received += (size_t)count;
    }
    response[received] = '\0';
    close(client);
    REQUIRE(received > 0);
}

// Number of ERROR entries with the report text; no ring entry may carry the
// client's address.
static int reports(void)
{
    static stats_error_t errs[STATS_MAX_ERRORS];
    int n = stats_snapshot_errors(errs, STATS_MAX_ERRORS);
    int found = 0;
    for (int i = 0; i < n; i++) {
        REQUIRE(strstr(errs[i].message, "203.0.113") == NULL);
        REQUIRE(strstr(errs[i].message, "/api/status") == NULL);
        if (errs[i].level == STATS_LOG_LEVEL_ERROR
                && strcmp(errs[i].tag, "web_auth") == 0
                && strcmp(errs[i].message, k_report) == 0) {
            found++;
        }
    }
    return found;
}

int main(void)
{
    char config_path[256];
    use_temp_config(config_path, sizeof(config_path));
    stats_setup();
    config_load();
    log_capture_start();

    web_configure_listener(0, "127.0.0.1");
    web_start();
    uint16_t port = web_listening_port();
    REQUIRE(port != 0);

    char response[8192];
    static const char internet[] = "X-Forwarded-For: 203.0.113.7\r\n";

    // Access protection on: remote access is intended, nothing is reported.
    config_update_t on = { .auth_enabled = "1" };
    REQUIRE(config_update(&on) == 0);
    request(port, internet, response, sizeof(response));
    REQUIRE(strstr(response, "401 Unauthorized") != NULL);
    REQUIRE(reports() == 0);

    config_update_t off = { .auth_enabled = "0" };
    REQUIRE(config_update(&off) == 0);

    // A local client is served.
    request(port, "", response, sizeof(response));
    REQUIRE(strstr(response, "200 OK") != NULL);
    // Behind Home Assistant ingress the rightmost entry is HA core: local.
    request(port, "X-Ingress-Path: /api/hassio_ingress/abc\r\n"
                  "X-Forwarded-For: 203.0.113.7, 172.30.32.1\r\n",
            response, sizeof(response));
    REQUIRE(strstr(response, "200 OK") != NULL);
    REQUIRE(reports() == 0);

    // Refused, but not provably from the internet: no report.
    request(port, "X-Forwarded-For: garbage\r\n", response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    request(port, "Forwarded: for=_hidden\r\n", response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    request(port, "X-Forwarded-For: 100.64.0.1\r\n", response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    REQUIRE(reports() == 0);

    // A client from the internet is refused and reported, once a day only.
    request(port, internet, response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    REQUIRE(reports() == 1);
    request(port, internet, response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    request(port, "Forwarded: for=203.0.113.8\r\n", response, sizeof(response));
    REQUIRE(strstr(response, "403 Forbidden") != NULL);
    REQUIRE(reports() == 1);

    unlink(config_path);
    printf("test_web_exposure_linux: all checks passed\n");
    return 0;
}
