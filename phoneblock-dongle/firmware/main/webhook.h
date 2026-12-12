#pragma once

#include <stdbool.h>
#include <stdint.h>

// Call webhook (#644): one HTTP POST per listed call to each of up to
// WEBHOOK_MAX_URLS URLs (#843) the user sets in the web UI, so Home
// Assistant, ioBroker or Node-RED learn about calls without polling
// /api/calls (which a machine client cannot reach at all once the
// PhoneBlock login gate is on). The body is the call as /api/calls lists it
// (web_call_json()).
//
// Deliberately small, since it runs on the ESP32 too: plain http only (no
// TLS next to a running announcement, see report_queue.c), the host must be
// in the home network (web_host_locality()), short timeout, no retry. Calls
// are posted on the report_queue worker; a failure is a WARN in the log
// panel.

// Registers the stats call listener that queues the webhook while a URL
// is configured. Call after report_queue_start().
void webhook_start(void);

// Posts the listed call with this sequence number to every configured URL
// (config_webhook_urls()), one after the other; a failing receiver does not
// keep the others from getting it. Runs on the report_queue worker
// (report_queue_enqueue_webhook()).
void webhook_deliver(uint32_t call_seq);

// What one receiver made of a POST.
typedef enum {
    WEBHOOK_ACCEPTED,      // HTTP 2xx
    WEBHOOK_HTTP_ERROR,    // answered with another status
    WEBHOOK_UNREACHABLE,   // no answer: not resolved, refused, timed out
    WEBHOOK_NOT_LOCAL,     // host outside the home network, not sent
} webhook_result_t;

// Sends a test event (#843) to the configured URL with this 0-based index,
// through the same path as a real call: a sample call in the /api/calls
// format with a fictitious number and "test": true. It is not listed,
// counted or reported. Blocks for at most one request timeout. False when
// there is no URL with this index; otherwise `url` (WEBHOOK_URL_CAP bytes)
// holds it, `result` the outcome and `status` the HTTP status (0: none).
bool webhook_test(int index, char *url, webhook_result_t *result, int *status);
