// Probe for the access protection levels (#890): how "Settings only" behaves
// together with what was there before — remembered logins, logout, mixed
// settings requests, the wizard state. The levels themselves are covered by
// test_web_exposure_linux.c.

#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "config.h"
#include "linux_test_util.h"
#include "stats.h"
#include "web.h"

#define REMEMBERED "00112233445566778899aabbccddeeff"
#define COOKIE "Cookie: other=1; pb_session=" REMEMBERED "\r\n"

static uint16_t s_port;
static char s_resp[65536];

static int call(const char *method, const char *uri, const char *headers, const char *form)
{
    char message[2048];
    int length = snprintf(message, sizeof(message),
        "%s %s HTTP/1.1\r\nHost: localhost\r\n%sConnection: close\r\n"
        "Content-Type: application/x-www-form-urlencoded\r\n"
        "Content-Length: %zu\r\n\r\n%s", method, uri, headers, strlen(form), form);
    REQUIRE(length > 0 && (size_t)length < sizeof(message));
    int client = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_LOOPBACK),
        .sin_port = htons(s_port),
    };
    REQUIRE(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    REQUIRE(send(client, message, (size_t)length, MSG_NOSIGNAL) == length);
    size_t got = 0;
    ssize_t n;
    while (got + 1 < sizeof(s_resp)
            && (n = recv(client, s_resp + got, sizeof(s_resp) - got - 1, 0)) > 0) {
        got += (size_t)n;
    }
    s_resp[got] = '\0';
    close(client);
    int code = 0;
    REQUIRE(sscanf(s_resp, "HTTP/1.%*d %d", &code) == 1);
    return code;
}

static bool has(const char *text) { return strstr(s_resp, text) != NULL; }

int main(void)
{
    char config_path[256], calls_dir[256], calls_path[300];
    use_temp_config(config_path, sizeof(config_path));
    stats_setup();
    config_load();
    use_temp_calls(calls_dir, sizeof(calls_dir), calls_path, sizeof(calls_path));
    web_configure_listener(0, "127.0.0.1");
    web_start();
    s_port = web_listening_port();
    REQUIRE(s_port != 0);

    config_update_t setup = {
        .sip_host = "fritz.example", .sip_user = "dongle", .phoneblock_token = "token",
        .auth_enabled = "1", .auth_user = "owner@example.org",
        .auth_persist = REMEMBERED, .auth_level = CONFIG_AUTH_LEVEL_SETTINGS,
        .auth_readonly = "1",
    };
    REQUIRE(config_update(&setup) == 0);

    // A remembered login among other cookies survives a reload of the
    // configuration and is the full user, but not from outside (#896);
    // without it the same client is a visitor.
    config_load();
    REQUIRE(call("GET", "/api/status", COOKIE, "") == 200);
    REQUIRE(has("\"logged_in\":true") && has("owner@example.org"));
    REQUIRE(call("GET", "/api/status", "X-Forwarded-For: 203.0.113.7\r\n" COOKIE, "") == 403);
    REQUIRE(has("local_only") && !has("owner@example.org"));
    REQUIRE(call("GET", "/api/status", "", "") == 200);
    REQUIRE(has("\"logged_in\":false") && !has("owner@example.org") && !has("fritz.example"));

    // Read-only restricts visitors, not the signed-in user.
    stats_record_call("0301234567", "", NULL, VERDICT_SPAM);
    REQUIRE(call("POST", "/api/calls/clear", "", "") == 401);
    REQUIRE(call("GET", "/api/calls", "", "") == 200 && has("0301234567"));
    REQUIRE(call("POST", "/api/calls/clear", COOKIE, "") == 200);
    REQUIRE(call("GET", "/api/calls", "", "") == 200 && !has("0301234567"));

    // Saving another setting leaves level and flag alone.
    REQUIRE(call("POST", "/api/config", COOKIE, "log_known_calls=0") == 200);
    REQUIRE(config_auth_settings_only() && config_auth_start_readonly());
    // A refused value saves nothing, also not the flag sent with it.
    REQUIRE(call("POST", "/api/config", COOKIE, "auth_readonly=0&auth_level=none") == 400);
    REQUIRE(config_auth_settings_only() && config_auth_start_readonly());
    REQUIRE(call("POST", "/api/config", COOKIE,
                 "auth_level=settings&auth_readonly=0&webhook_url=nonsense") == 400);
    REQUIRE(config_auth_start_readonly());

    // Other spellings of a settings route are not the start page.
    static const char *const odd[] = {
        "/api/errors?x=/api/status", "/api/status/../errors", "//api/errors",
        "/api/status%2f..%2ferrors", "/api/Errors",
    };
    for (size_t i = 0; i < sizeof(odd) / sizeof(odd[0]); i++) {
        int code = call("GET", odd[i], "", "");
        if (code != 401 && code != 404 && code != 400) fprintf(stderr, "%s: %d\n", odd[i], code);
        REQUIRE(code == 401 || code == 404 || code == 400);
    }

    // Without the SIP account the setup is incomplete: login, not a start page.
    config_update_t no_sip = { .sip_user = "" };
    REQUIRE(config_update(&no_sip) == 0);
    REQUIRE(call("GET", "/api/status", "", "") == 401 && has("login_required"));
    config_update_t sip = { .sip_user = "dongle" };
    REQUIRE(config_update(&sip) == 0);

    // Logging out forgets the remembered browser; it is a visitor then, the
    // level stays.
    REQUIRE(call("POST", "/auth/logout", COOKIE, "") == 302);
    config_load();
    REQUIRE(config_auth_settings_only() && config_auth_start_readonly());
    REQUIRE(call("GET", "/api/status", COOKIE, "") == 200);
    REQUIRE(has("\"logged_in\":false") && !has("owner@example.org"));
    REQUIRE(call("POST", "/api/config", COOKIE, "auth_level=settings") == 401);
    REQUIRE(call("GET", "/api/status", "X-Forwarded-For: 203.0.113.7\r\n" COOKIE, "") == 403);

    unlink(calls_path);
    rmdir(calls_dir);
    unlink(config_path);
    printf("test_auth_level_probe_linux: all checks passed\n");
    return 0;
}
