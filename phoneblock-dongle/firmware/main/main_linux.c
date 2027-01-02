#define _POSIX_C_SOURCE 200809L

#include "announcement.h"
#include "api.h"
#include "call_rec.h"   // empty without PB_CALL_RECORDING
#include "config.h"
#include "log_capture.h"
#include "platform.h"
#include "report_queue.h"
#include "scheduler.h"
#include "sip_register.h"
#include "sip_transport.h"
#include "stats.h"
#include "time_sync.h"
#include "version_marker.h"
#include "web.h"
#include "webhook.h"

#include <errno.h>
#include <getopt.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void print_usage(const char *program)
{
    fprintf(stderr,
            "Usage: %s [--config PATH] [--check-config | --probe-sip] "
            "[--web PORT] [--web-bind ADDRESS] [--web-port-file PATH] "
            "[--log-level error|warn|info|debug]\n"
            "The environment variables PHONEBLOCK_WEB_PORT, "
            "PHONEBLOCK_WEB_BIND and PHONEBLOCK_LOG_LEVEL set the defaults "
            "of --web, --web-bind and --log-level. The service logs warnings and "
            "errors only (warn); info adds the complete SIP messages.\n"
            "PHONEBLOCK_ADDITIONAL_NUMBER_PREFIX removes one PBX access "
            "prefix from caller IDs (digits only; unset or empty disables it).\n"
            "PHONEBLOCK_PLATFORM replaces \"Linux\" in the User-Agent, "
            "e.g. \"Linux; HA\" (set by the packaging, not by users).\n",
            program);
}

// Parses a TCP port, 0 meaning any free port.
static bool parse_port(const char *text, uint16_t *port)
{
    char *end = NULL;
    errno = 0;
    unsigned long value = strtoul(text, &end, 10);
    if (errno || end == text || *end || value > UINT16_MAX) return false;
    *port = (uint16_t)value;
    return true;
}

static bool check_config(void)
{
    bool valid = true;
    if (!config_sip_host()[0]) {
        pb_log_err("linux", "SIP host is not configured");
        valid = false;
    }
    if (!config_sip_user()[0]) {
        pb_log_err("linux", "SIP user is not configured");
        valid = false;
    }
    if (!config_sip_pass()[0]) {
        pb_log_err("linux", "SIP password is not configured");
        valid = false;
    }
    if (!config_phoneblock_token()[0]) {
        pb_log_err("linux", "PhoneBlock token is not configured");
        valid = false;
    }
    if (valid) pb_log_info("linux", "configuration is ready");
    return valid;
}

static int probe_sip(void)
{
    const char *host = config_sip_host();
    if (!host[0]) {
        pb_log_err("linux", "SIP host is not configured");
        return EXIT_FAILURE;
    }

    sip_transport_t *transport = sip_transport_open(
        config_sip_transport(), host, config_sip_port(), host,
        config_sip_local_port());
    if (!transport) return EXIT_FAILURE;

    pb_log_info("linux", "SIP transport ready at %s:%d",
                sip_transport_local_ip(transport),
                sip_transport_local_port(transport));
    sip_transport_close(transport);
    return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    const char *config_path = NULL;
    const char *web_bind = NULL;
    const char *web_port_file = NULL;
    bool check = false;
    bool probe = false;
    // Defaults from the environment, so the service's port is one line in
    // /etc/default/phoneblock-dongle (debian/README.md); the options win.
    uint16_t web_port = 8080;
    // The service logs only warnings and errors unless told otherwise: the
    // INFO lines include every SIP message in full, one journal line per
    // header (#851). The SIP code keeps them at INFO for the ESP32, whose
    // live log stream (/api/log/stream) is the field diagnosis tool.
    pb_log_level_t log_level = PB_LOG_WARN;
    bool level_given = false;
    const char *env_level = getenv("PHONEBLOCK_LOG_LEVEL");
    if (env_level && env_level[0]) {
        level_given = true;
    }
    if (level_given && !pb_log_parse_level(env_level, &log_level)) {
        fprintf(stderr, "invalid PHONEBLOCK_LOG_LEVEL: %s "
                "(error, warn, info or debug)\n", env_level);
        return EXIT_FAILURE;
    }
    const char *env_port = getenv("PHONEBLOCK_WEB_PORT");
    if (env_port && env_port[0] && !parse_port(env_port, &web_port)) {
        fprintf(stderr, "invalid PHONEBLOCK_WEB_PORT: %s\n", env_port);
        return EXIT_FAILURE;
    }
    const char *env_prefix = getenv("PHONEBLOCK_ADDITIONAL_NUMBER_PREFIX");
    if (!sip_register_set_pbx_access_prefix(env_prefix)) {
        fprintf(stderr, "invalid PHONEBLOCK_ADDITIONAL_NUMBER_PREFIX: %s "
                "(1-47 digits, or empty to disable)\n", env_prefix);
        return EXIT_FAILURE;
    }
    const char *env_bind = getenv("PHONEBLOCK_WEB_BIND");
    if (env_bind && env_bind[0]) web_bind = env_bind;
    static const struct option options[] = {
        { "config", required_argument, NULL, 'c' },
        { "check-config", no_argument, NULL, 't' },
        { "probe-sip", no_argument, NULL, 'p' },
        { "web", required_argument, NULL, 'w' },
        { "web-bind", required_argument, NULL, 'b' },
        { "web-port-file", required_argument, NULL, 'f' },
        { "log-level", required_argument, NULL, 'l' },
        { "help", no_argument, NULL, 'h' },
        { NULL, 0, NULL, 0 },
    };

    int option;
    while ((option = getopt_long(argc, argv, "c:tpw:b:f:l:h", options, NULL)) != -1) {
        switch (option) {
        case 'c': config_path = optarg; break;
        case 't': check = true; break;
        case 'p': probe = true; break;
        case 'w':
            if (!parse_port(optarg, &web_port)) {
                print_usage(argv[0]);
                return EXIT_FAILURE;
            }
            break;
        case 'b': web_bind = optarg; break;
        case 'f': web_port_file = optarg; break;
        case 'l':
            level_given = true;
            if (!pb_log_parse_level(optarg, &log_level)) {
                fprintf(stderr, "invalid --log-level: %s "
                        "(error, warn, info or debug)\n", optarg);
                return EXIT_FAILURE;
            }
            break;
        case 'h': print_usage(argv[0]); return EXIT_SUCCESS;
        default: print_usage(argv[0]); return EXIT_FAILURE;
        }
    }
    if (optind != argc || (check && probe)) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }
    // --check-config and --probe-sip report their success at INFO.
    if (!level_given && (check || probe)) log_level = PB_LOG_INFO;
    pb_log_set_level(log_level);
    if (config_path && setenv("PHONEBLOCK_CONFIG_FILE", config_path, 1) != 0) {
        perror("setenv PHONEBLOCK_CONFIG_FILE");
        return EXIT_FAILURE;
    }

    // Same order as app_main() in main.c; the ESP32-only steps (NVS/netif
    // init, LED, Wi-Fi, mDNS, OTA rollback, crash-dump upload, heap
    // sentinel) have no Linux counterpart. The log hook mirrors WARN/ERROR
    // into the web UI's log ring (and the log report) like on the ESP32; the
    // console lines still go to the journal.
    stats_setup();
    log_capture_start();
    config_load();

    if (check) return check_config() ? EXIT_SUCCESS : EXIT_FAILURE;
    if (probe) return probe_sip();

    if (announcement_init() != PB_OK) {
        pb_log_err("linux", "announcement storage initialization failed");
        return EXIT_FAILURE;
    }
    // The call list (#589) in the data directory announcement_init() made.
    {
        stats_set_clock(time_sync_now_epoch);
        char calls_path[PB_DATA_PATH_CAP];
        int n = snprintf(calls_path, sizeof(calls_path), "%s/%s",
                         PHONEBLOCK_DATA_DIR, STATS_CALLS_FILE);
        if (n > 0 && (size_t)n < sizeof(calls_path)) {
            stats_calls_open(calls_path);
        } else {
            pb_log_err("linux", "data directory path too long for the call list");
        }
        // The recorded dialog calls (#663), bound to the list's entries.
        n = snprintf(calls_path, sizeof(calls_path), "%s/%s",
                     PHONEBLOCK_DATA_DIR, CALL_REC_DIR_NAME);
        if (n > 0 && (size_t)n < sizeof(calls_path)) call_rec_init(calls_path);
    }
    // The host keeps the wall clock; this only applies the configured
    // timezone (see time_sync_linux.c).
    time_sync_start();

    // Block termination signals before creating workers. They inherit the
    // mask, leaving this thread as the single orderly shutdown point.
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    struct sigaction pipe_action = { .sa_handler = SIG_IGN };
    sigemptyset(&pipe_action.sa_mask);
    if (sigaction(SIGPIPE, &pipe_action, NULL) != 0) {
        pb_log_err("linux", "could not ignore SIGPIPE: %s", strerror(errno));
        return EXIT_FAILURE;
    }
    int signal_error = pthread_sigmask(SIG_BLOCK, &signals, NULL);
    if (signal_error != 0) {
        pb_log_err("linux", "could not block termination signals: %s",
                   strerror(signal_error));
        return EXIT_FAILURE;
    }

    report_queue_start();
    webhook_start();
    phoneblock_api_init();

    // Like the ESP32, keep running when unconfigured: the web UI must be
    // reachable on a fresh install to set things up.
    if (config_phoneblock_token()[0]) {
        pb_log_info("linux", "initial self-test");
        phoneblock_selftest(NULL, false);
    } else {
        pb_log_info("linux", "PhoneBlock token not configured yet");
    }

    if (config_sip_host()[0] && config_sip_user()[0]) {
        sip_register_start();
    } else {
        pb_log_info("linux", "SIP not configured yet");
    }

    // The first start of a new version (after a package update, or a fresh
    // install) fetches that version's language packs within seconds, like
    // the ESP32 after an OTA update, instead of serving the previous
    // version's packs for the first 3 minutes (#721).
    bool version_changed = false;
    {
        char marker[PB_DATA_PATH_CAP];
        int n = snprintf(marker, sizeof(marker), "%s/%s",
                         PHONEBLOCK_DATA_DIR, VERSION_MARKER_FILE);
        if (n > 0 && (size_t)n < sizeof(marker)) {
            bool stored = false;
            version_changed = version_marker_changed(marker, pb_firmware_version(),
                                                     &stored);
            if (version_changed) {
                pb_log_info("linux", "first start of %s, language packs follow soon",
                            pb_firmware_version());
            }
            if (version_changed && !stored) {
                pb_log_warn("linux", "could not save the version marker %s", marker);
            }
        } else {
            pb_log_err("linux", "data directory path too long for the version marker");
        }
    }
    scheduler_start(version_changed);
    web_configure_listener(web_port, web_bind);
    web_start();
    // Without its web UI the service cannot be set up or watched; fail, so
    // systemd reports it (and retries) instead of a silently headless daemon.
    uint16_t port = web_listening_port();
    if (!port) {
        pb_log_err("linux", "web UI could not listen on port %u", web_port);
        _exit(EXIT_FAILURE);
    }
    if (web_port_file) {
        char temp_path[512];
        int temp_length = snprintf(temp_path, sizeof(temp_path), "%s.tmp",
                                   web_port_file);
        if (temp_length < 0 || (size_t)temp_length >= sizeof(temp_path)) {
            pb_log_err("linux", "web port file path too long: %s", web_port_file);
            web_stop();
            return EXIT_FAILURE;
        }
        FILE *port_output = fopen(temp_path, "w");
        bool wrote_port = port_output && fprintf(port_output, "%u\n", port) >= 0;
        if (port_output && fclose(port_output) != 0) wrote_port = false;
        if (!wrote_port || rename(temp_path, web_port_file) != 0) {
            pb_log_err("linux", "could not publish HTTP port to %s", web_port_file);
            remove(temp_path);
            web_stop();
            return EXIT_FAILURE;
        }
    }

    pb_log_info("linux", "service started; waiting for SIGINT or SIGTERM");
    int received_signal = 0;
    int wait_error = sigwait(&signals, &received_signal);
    // _exit(), not return: exit() would run the atexit handlers (OpenSSL's
    // global cleanup among them) under the SIP, RTP, scheduler and report
    // workers, which are still running and may be inside a TLS request.
    // Nothing needs flushing: settings are committed when they change, and
    // the log goes unbuffered to stderr.
    if (wait_error != 0) {
        pb_log_err("linux", "waiting for termination signal failed: %s",
                   strerror(wait_error));
        web_stop();
        _exit(EXIT_FAILURE);
    }
    pb_log_info("linux", "received signal %d; exiting", received_signal);
    web_stop();
    _exit(EXIT_SUCCESS);
}
