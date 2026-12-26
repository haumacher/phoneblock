#include "webhook.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "config.h"
#include "http_util.h"
#include "net_local.h"
#include "platform.h"
#include "report_queue.h"
#include "stats.h"
#include "time_sync.h"
#include "web.h"
#include "web_access.h"
#include "webhook_list.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static const char *TAG = "webhook";

// The receiver is in the home network and only has to accept the POST:
// a few seconds are plenty, and the worker also sends the spam reports.
#define WEBHOOK_TIMEOUT_MS 3000

static void on_call_listed(uint32_t seq)
{
    if (config_webhook_urls()[0]) report_queue_enqueue_webhook(seq);
}

void webhook_start(void)
{
    stats_set_call_listener(on_call_listed);
}

// The receiver's answer does not matter beyond its status.
static void discard_body(const void *data, size_t length, void *context)
{
    (void)data;
    (void)length;
    (void)context;
}

// The call as /api/calls lists it, plus "test": true for a test event.
// NULL when out of memory; the caller frees it.
static char *call_body(const stats_call_t *call, bool test)
{
    cJSON *json = web_call_json(call, (int64_t)pb_monotonic_us(),
                                time_sync_now_epoch());
    if (json && test) cJSON_AddBoolToObject(json, "test", true);
    char *body = json ? cJSON_PrintUnformatted(json) : NULL;
    cJSON_Delete(json);
    if (!body) pb_log_warn(TAG, "not sent: out of memory");
    return body;
}

// Posts `body` to one receiver; real and test events alike. A failure is
// a WARN in the log panel; `what` names the event in the log.
static webhook_result_t post_one(const char *url, const char *body,
                                 const char *what, int *status)
{
    *status = 0;
    char host[WEBHOOK_URL_CAP];   // a part of the URL, so it fits
    if (!netloc_http_url_host(url, host, sizeof(host))) {
        pb_log_warn(TAG, "not sent: %s is not a plain http URL", url);
        return WEBHOOK_UNREACHABLE;
    }
    switch (web_host_locality(host)) {
        case WEB_HOST_LOCAL:
            break;
        case WEB_HOST_REMOTE:
            pb_log_warn(TAG, "not sent: %s is not in the home network", host);
            return WEBHOOK_NOT_LOCAL;
        case WEB_HOST_UNRESOLVED:
            pb_log_warn(TAG, "not sent: cannot resolve %s", host);
            return WEBHOOK_UNREACHABLE;
    }

    const pb_http_header_t headers[] = {
        { "Content-Type", "application/json" },
        { "User-Agent",   http_util_user_agent() },
    };
    int result = pb_http_request("POST", url, headers,
                                 sizeof(headers) / sizeof(headers[0]),
                                 body, strlen(body), WEBHOOK_TIMEOUT_MS,
                                 NULL, 0, NULL, status, discard_body, NULL,
                                 NULL);
    if (result != PB_HTTP_OK) {
        pb_log_warn(TAG, "POST to %s failed: %s", host, pb_http_err_name(result));
        return WEBHOOK_UNREACHABLE;
    }
    if (*status < 200 || *status >= 300) {
        pb_log_warn(TAG, "POST to %s: HTTP %d", host, *status);
        return WEBHOOK_HTTP_ERROR;
    }
    pb_log_info(TAG, "%s posted to %s (HTTP %d)", what, host, *status);
    return WEBHOOK_ACCEPTED;
}

void webhook_deliver(uint32_t call_seq)
{
    if (!config_webhook_urls()[0]) return;

    stats_call_t call;
    if (!stats_get_call(call_seq, &call)) {
        pb_log_info(TAG, "call %u left the list before it was posted",
                    (unsigned)call_seq);
        return;
    }

    // A spam call is posted when it has ended (stats_call_ended()), but
    // after the caller's BYE the stream may still be stopping; posting next
    // to it would compete for the heap like the spam report would.
    if (call.verdict == VERDICT_SPAM) report_queue_wait_stream_end();

    char *body = call_body(&call, false);
    if (!body) return;
    char what[24];
    snprintf(what, sizeof(what), "call %u", (unsigned)call_seq);
    // One receiver after the other, each copied on its own (the worker's
    // stack is small, and the web UI may change the setting meanwhile). A
    // failing receiver does not keep the others from getting the call.
    char url[WEBHOOK_URL_CAP];
    for (int i = 0; webhook_list_get(config_webhook_urls(), i, url, sizeof(url)); i++) {
        int status;
        post_one(url, body, what, &status);
    }
    free(body);
}

bool webhook_test(int index, char *url, webhook_result_t *result, int *status)
{
    if (!webhook_list_get(config_webhook_urls(), index, url, WEBHOOK_URL_CAP))
        return false;
    // A sample call in the format of a real one: a spam call from a number
    // reserved for film and TV (Bundesnetzagentur), never listed, counted
    // or reported.
    stats_call_t call;
    memset(&call, 0, sizeof(call));
    call.epoch_s    = time_sync_now_epoch();
    call.at_us      = (int64_t)pb_monotonic_us();
    call.this_boot  = true;
    snprintf(call.number, sizeof(call.number), "%s", "+493023125000");
    snprintf(call.called, sizeof(call.called), "%s", "+493023125001");
    call.verdict    = VERDICT_SPAM;
    call.assessment = PB_ASSESS_SPAM;
    call.direct_votes = 10;
    char *body = call_body(&call, true);
    if (!body) {
        *result = WEBHOOK_UNREACHABLE;
        *status = 0;
        return true;
    }
    *result = post_one(url, body, "test event", status);
    free(body);
    return true;
}
