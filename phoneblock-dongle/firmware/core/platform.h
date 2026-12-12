#pragma once

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// --- Conventions ---------------------------------------------------------
//
// Result codes. Every fallible function returns int:
//
//   0         success (PB_OK / PB_KV_OK / PB_HTTP_OK / PB_SIG_VALID)
//   positive  completed with a benign domain outcome — key not found,
//             signature mismatch, bad key; not an error
//   negative  failure (PB_FAIL / PB_KV_ERROR / PB_HTTP_ERROR / PB_ERR_*)
//
// Where a failure's cause belongs in the log, the result may carry the
// platform's native code, and the matching companion names it:
// pb_kv_err_name(), pb_http_err_name(), or the `native` out-param of
// pb_ecdsa_p256_verify(). Never compare results against raw backend codes
// (esp_err_t, CURLcode, mbedTLS) directly. Generic operations whose only
// outcomes are "done" or "failed" use the PB_OK/PB_FAIL/PB_ERR_* family.
//
// bool is only for pure questions that cannot fail
// (pb_watchdog_is_subscribed). Functions that produce a value instead of a
// status return it directly and document their sentinel: pb_event_wait_s
// returns 0 on timeout, pb_task_stack_free returns -1 where the platform
// cannot tell, pb_tls_read/write return a byte count or PB_TLS_WANT_*.
//
// Buffers. The caller owns every buffer: output parameters get a capacity
// and, where text is produced, are always NUL-terminated on success; *_len
// out-params report the bytes written or needed. Context objects
// (pb_sha256_t, pb_tls_t, pb_kv_t, pb_event_t, pb_mutex_t) are owned by
// their creator and freed with the matching destroy/close call.
//
// Thread safety. Logging, pb_random_*, pb_monotonic_us, mutexes and events
// are task-safe. pb_http_request opens a fresh connection per call and holds
// no shared state, so concurrent calls are safe. Everything else is
// single-owner: a pb_tls_t connection, a pb_sha256_t context, and a pb_kv_t
// store must not be shared between tasks without external locking.

// --- Logging -----------------------------------------------------------
//
// On ESP-IDF these are the ESP_LOGx macros themselves: they add the
// "I (1234) tag: " prefix and the newline, and main/log_capture.c relies on
// that prefix to mirror WARN/ERROR lines into the web UI's "Protokoll"
// panel. They also keep the compile-time LOG_LOCAL_LEVEL filtering and
// printf format checking. (esp_log_writev() alone does neither prefix nor
// newline.)
#ifdef ESP_PLATFORM
#include "esp_log.h"
#define pb_log_info(tag, ...) ESP_LOGI(tag, __VA_ARGS__)
#define pb_log_warn(tag, ...) ESP_LOGW(tag, __VA_ARGS__)
#define pb_log_err(tag, ...)  ESP_LOGE(tag, __VA_ARGS__)
#define pb_log_debug(tag, ...) ESP_LOGD(tag, __VA_ARGS__)
#else
// Linux prints the same layout as ESP-IDF ("W (<ms>) <tag>: <message>"), so
// console logs of both builds read and grep alike, and the shared parser in
// main/log_capture.c (host-tested) applies unchanged. Feeding WARN/ERROR into
// the web UI's error ring on Linux should not go through that parser, though:
// these functions know level, tag and message already and can hand them to
// the ring directly (stats_record_error() + log_capture_suppressed()). The
// text parser only exists because ESP-IDF's own libraries deliver nothing but
// formatted lines through the vprintf hook.
//
// When stderr is the systemd journal (JOURNAL_STREAM), every output line
// starts with its syslog priority ("<6>"), so journalctl -p, LogLevelMax=
// and rsyslog filters work; the layout is unchanged everywhere else. A CR
// before a line break is dropped (SIP lines end in CRLF).
void pb_log_info(const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
void pb_log_warn(const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
void pb_log_err(const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));
void pb_log_debug(const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

// Console verbosity of the Linux service (PHONEBLOCK_LOG_LEVEL / --log-level
// in main_linux.c), ordered from least to most output. Until it is set the
// level is INFO; the service sets WARN unless configured otherwise. The
// ESP32 has no such switch, there ESP_LOGD is compiled out at the
// firmware's default INFO level. The sink below still sees every INFO,
// WARN and ERROR line whatever the console level is, and never a DEBUG one.
typedef enum {
    PB_LOG_ERROR,
    PB_LOG_WARN,
    PB_LOG_INFO,
    PB_LOG_DEBUG,
} pb_log_level_t;
void pb_log_set_level(pb_log_level_t level);
// Accepts "error", "warn", "warning", "info" and "debug", in any case.
bool pb_log_parse_level(const char *name, pb_log_level_t *level);

// The direct feed described above: once set, every pb_log_* line is also
// handed to `sink` after it was printed (or filtered by the console level),
// with its level letter ('I', 'W' or 'E'), tag and printf arguments. The
// sink decides what to keep and formats only that. log_capture_start()
// (main/log_capture_linux.c) installs it; set it once at startup, before
// other tasks log. The sink must not log itself.
typedef void (*pb_log_sink_t)(char level, const char *tag, const char *fmt,
                              va_list args);
void pb_log_set_sink(pb_log_sink_t sink);

// State directory of the Linux service (announcement, blocklists, language
// packs; the settings file is passed with --config). The ESP32 keeps the
// same files on its storage partition (storage.h).
#ifndef PHONEBLOCK_DATA_DIR
#define PHONEBLOCK_DATA_DIR "/var/lib/phoneblock"
#endif
#endif

// Buffer size for the path of a file in the data directory: the device's
// names are short ("/spiffs/" + a file name of a few dozen characters), a
// Linux data directory can be anywhere. Path builders report a path that does not fit instead
// of truncating it.
#ifdef ESP_PLATFORM
#define PB_DATA_PATH_CAP 64
#else
#define PB_DATA_PATH_CAP 512
#endif

// --- Time, randomness, watchdog -----------------------------------------

uint64_t pb_monotonic_us(void);
const char *pb_firmware_version(void);
// Platform comment for the User-Agent, so the server can tell the dongle
// models and Linux installs apart: the chip family on the ESP32 ("ESP32",
// "ESP32-C3", "ESP32-S3"), on Linux "Linux" or what the PHONEBLOCK_PLATFORM
// environment variable sets, e.g. "Linux; HA" for the Home Assistant app.
const char *pb_platform_tag(void);
uint32_t pb_random_u32(void);
void pb_random_fill(void *out, size_t len);
// One-shot digests: PB_OK on success, PB_FAIL otherwise.
int pb_md5(const void *input, size_t input_len, uint8_t output[16]);
int pb_sha1(const void *input, size_t input_len, uint8_t output[20]);

// ECDSA-P256 verification of a SHA-256 hash against a DER
// SubjectPublicKeyInfo key. Returns PB_SIG_VALID, PB_SIG_BAD_KEY (key not
// parsable or not P-256) or PB_SIG_MISMATCH (signature doesn't verify).
// *native, if given, receives the backend's negative error code for the log
// (printed as "-0x%04x" of its negation): the mbedTLS return value on the
// ESP32 (e.g. -0x4e80 MBEDTLS_ERR_ECP_VERIFY_FAILED), the negated OpenSSL
// reason code on Linux; 0 when the backend reported none.
enum {
    PB_SIG_VALID = 0,
    PB_SIG_BAD_KEY = 1,
    PB_SIG_MISMATCH = 2,
};
int pb_ecdsa_p256_verify(const uint8_t *public_key_der, size_t public_key_len,
                         const uint8_t hash[32], const uint8_t *signature,
                         size_t signature_len, int *native);

typedef struct pb_sha256 pb_sha256_t;
// NULL when the context cannot be created; free with pb_sha256_destroy.
pb_sha256_t *pb_sha256_create(void);
// PB_OK on success, PB_FAIL otherwise (also when the context is finished).
int pb_sha256_update(pb_sha256_t *context, const void *data, size_t length);
int pb_sha256_finish(pb_sha256_t *context, uint8_t output[32]);
void pb_sha256_destroy(pb_sha256_t *context);
// Canonical padded Base64 in and out. PB_OK on success,
// PB_ERR_INVALID_SIZE when dst is too small, PB_FAIL on malformed input.
int pb_base64_encode(unsigned char *dst, size_t dst_len, size_t *output_len,
                     const unsigned char *src, size_t src_len);
int pb_base64_decode(unsigned char *dst, size_t dst_len, size_t *output_len,
                     const unsigned char *src, size_t src_len);
// Pure query: true when the calling task is subscribed to the watchdog.
bool pb_watchdog_is_subscribed(void);
void pb_watchdog_subscribe(void);
void pb_watchdog_reset(void);

// --- Tasks ---------------------------------------------------------------

typedef enum {
    PB_PRIO_BACKGROUND,  // housekeeping work (scheduler)
    PB_PRIO_NORMAL,  // protocol / background work (SIP task)
    PB_PRIO_MEDIA,   // real-time media pacing, above PB_PRIO_NORMAL (RTP)
} pb_task_prio_t;

// Starts fn(arg) as a detached task that ends when fn returns.
//
// stack_bytes is the ESP32 stack budget in bytes, tuned on the hardware.
// The ESP32 implementation passes it straight through (ESP-IDF's FreeRTOS
// counts stack depth in bytes). Linux treats it as a hint only and applies a
// generous floor: frames are 64-bit, glibc/musl and their libraries need far
// more stack, PTHREAD_STACK_MIN differs per target, and musl's default thread
// stack is small — while an unused Linux stack costs only virtual memory.
//
// Returns PB_OK, or PB_FAIL if the task could not be created. There is
// deliberately no handle: a task may finish before the creator could store
// one. Callers that need a "running" flag set it before creating and clear
// it in the task.
int pb_task_create(void (*fn)(void *), void *arg, const char *name,
                   size_t stack_bytes, pb_task_prio_t prio);

typedef struct pb_event pb_event_t;

// A coalescing bit event. wait() returns and clears all pending bits, or 0
// when the timeout expires. A zero timeout polls without blocking.
//
// The timeout is in seconds, not milliseconds: the scheduler waits up to a
// day, and a millisecond count of that converted to FreeRTOS ticks overflows
// 32 bits (#348, see main/ticks_util.h). In seconds even a 24 h wait stays
// far inside uint32_t on both platforms.
pb_event_t *pb_event_create(void);
void pb_event_destroy(pb_event_t *event);
void pb_event_set(pb_event_t *event, uint32_t bits);
uint32_t pb_event_wait_s(pb_event_t *event, uint32_t timeout_s);

typedef struct pb_queue pb_queue_t;

// A fixed-depth FIFO of fixed-size items, copied in and out by value.
// send() never blocks and returns false when the queue is full; receive()
// blocks until an item is available. Safe for one or more producers and
// consumers on different tasks.
pb_queue_t *pb_queue_create(size_t depth, size_t item_size);
bool pb_queue_send(pb_queue_t *queue, const void *item);
void pb_queue_receive(pb_queue_t *queue, void *item);

typedef struct pb_tls pb_tls_t;

enum {
    PB_TLS_WANT_READ = -2,
    PB_TLS_WANT_WRITE = -3,
};

pb_tls_t *pb_tls_connect(const char *host, int port, const char *server_name,
                         uint32_t timeout_ms);
int pb_tls_fd(pb_tls_t *tls);
int pb_tls_pending(pb_tls_t *tls);
int pb_tls_read(pb_tls_t *tls, void *buffer, size_t capacity);
int pb_tls_write(pb_tls_t *tls, const void *buffer, size_t length);
void pb_tls_destroy(pb_tls_t *tls);

typedef struct {
    const char *name;
    const char *value;
} pb_http_header_t;

typedef void (*pb_http_data_fn)(const void *data, size_t length, void *context);

typedef struct {
    uint64_t connect_us;
    uint64_t request_us;
    uint64_t wait_us;
    uint64_t download_us;
    uint64_t total_us;
    bool valid;
} pb_http_timing_t;

typedef struct pb_kv pb_kv_t;

// Results of the pb_kv_* functions: PB_KV_OK, PB_KV_NOT_FOUND, or any other
// value for an error. Errors carry the platform's native code (esp_err_t
// from NVS on the ESP32, where PB_KV_ERROR coincides with ESP_FAIL), so
// logs can name the actual cause via pb_kv_err_name().
enum {
    PB_KV_OK = 0,
    PB_KV_NOT_FOUND = 1,
    PB_KV_ERROR = -1,
};

const char *pb_kv_err_name(int result);

int pb_kv_open(const char *name_space, bool writable, pb_kv_t **store);
void pb_kv_close(pb_kv_t *store);
int pb_kv_get_string(pb_kv_t *store, const char *key,
                     char *value, size_t *value_len);
int pb_kv_get_i32(pb_kv_t *store, const char *key, int32_t *value);
int pb_kv_set_string(pb_kv_t *store, const char *key, const char *value);
int pb_kv_set_i32(pb_kv_t *store, const char *key, int32_t value);
int pb_kv_erase_key(pb_kv_t *store, const char *key);
int pb_kv_erase_all(pb_kv_t *store);
int pb_kv_commit(pb_kv_t *store);

// Result of pb_http_request(): PB_HTTP_OK once a response arrived (whatever
// its status), PB_HTTP_ERROR for bad arguments or a client that could not be
// set up, otherwise the platform's native transport error (esp_err_t such as
// ESP_ERR_HTTP_CONNECT on the ESP32, CURLcode on Linux).
// pb_http_err_name() names any result for logs and user-facing messages;
// pb_http_is_connect_error() tells whether the connection itself failed —
// the case worth a short retry (see tr064.c).
enum {
    PB_HTTP_OK = 0,
    PB_HTTP_ERROR = -1,
};

const char *pb_http_err_name(int result);
bool pb_http_is_connect_error(int result);

// Coarse cause of a failed request, for a user-facing "why did it fail"
// (issue #551: a connection that never came up must not read as a slow
// server). PB_HTTP_FAIL_OTHER for anything not listed, PB_HTTP_OK included.
typedef enum {
    PB_HTTP_FAIL_OTHER = 0,
    PB_HTTP_FAIL_DNS,       // host name could not be resolved
    PB_HTTP_FAIL_CONNECT,   // TCP connection refused or unreachable
    PB_HTTP_FAIL_TLS,       // TLS handshake or certificate check failed
    PB_HTTP_FAIL_TIMEOUT,   // no connection or no answer within the timeout
} pb_http_fail_t;

// Classifies a native transport error: a pb_http_request() result, or on
// the ESP32 also the esp-tls error recorded for the failed connection
// (ESP_ERR_ESP_TLS_* / ESP_ERR_MBEDTLS_*), which tells DNS, TCP and TLS
// apart where the HTTP client only says ESP_ERR_HTTP_CONNECT.
pb_http_fail_t pb_http_fail_class(int result);

enum {
    PB_OK = 0,
    PB_FAIL = -1,
    PB_ERR_NO_MEM = -2,
    PB_ERR_INVALID_ARG = -3,
    PB_ERR_INVALID_SIZE = -4,
};

// Bounded synchronous HTTP request. A nonzero HTTP status is still a
// completed request; transport/setup failures are reported as described
// above. The platform adds no User-Agent of its own: callers pass
// http_util_user_agent() (main/http_util.h) in `headers`, so both builds
// identify as "PhoneBlock-Dongle/<version> [(<platform>)] (<device id>)".
// On the ESP32, HTTPS URLs are verified against the ESP-IDF certificate
// bundle.
int pb_http_request(const char *method, const char *url,
                    const pb_http_header_t *headers, size_t header_count,
                    const void *body, size_t body_len, uint32_t timeout_ms,
                    char *response, size_t response_cap,
                    size_t *response_len, int *http_status,
                    pb_http_data_fn on_data, void *data_context,
                    pb_http_timing_t *timing);

// Pull-style HTTP GET for downloads that are written out while they arrive
// (blocklist, i18n assets). The caller drives the transfer: open sends the
// request and reads the response headers, read hands out the body piece by
// piece, close ends it at any point — so a refusal (bad status, over budget,
// full filesystem) needs no abort protocol. On the ESP32 these are the
// esp_http_client_open / _fetch_headers / _read / _close calls themselves.
typedef struct pb_http_stream pb_http_stream_t;

// Opens a GET of `url` and reads the response headers. Returns PB_HTTP_OK
// with *stream set (close it with pb_http_stream_close() whatever the
// status), or a transport/setup error as for pb_http_request() with *stream
// NULL. *http_status is the response status (0 if none could be read);
// *content_length the announced body size, <= 0 when unknown (chunked).
// `timeout_ms` bounds each network wait, not the whole transfer.
int pb_http_stream_open(const char *url,
                        const pb_http_header_t *headers, size_t header_count,
                        uint32_t timeout_ms, pb_http_stream_t **stream,
                        int *http_status, int64_t *content_length);

// As pb_http_stream_open(), with another method and a request body: the
// CardDAV REPORT of the subscribed address book (#765, carddav_sync.c).
// `method` is any token ("GET", "REPORT", …); `body` (`body_len` bytes, may
// be NULL with 0) is sent in full before the response headers are read, and
// need not outlive the call. The caller passes Content-Type and the like in
// `headers`. pb_http_stream_open() is this call with "GET" and no body.
int pb_http_stream_open_ex(const char *method, const char *url,
                           const pb_http_header_t *headers, size_t header_count,
                           const void *body, size_t body_len,
                           uint32_t timeout_ms, pb_http_stream_t **stream,
                           int *http_status, int64_t *content_length);

// Flags of pb_http_stream_open_flags().
// A redirect (3xx) is handed to the caller instead of being followed, so it
// can check the target first (the address book discovery, carddav_sync.c):
// pb_http_stream_location() tells where it points. Without it the Linux
// client follows redirects itself, while the ESP32 stream never does.
#define PB_HTTP_NO_REDIRECT 0x1u

// As pb_http_stream_open_ex(), with PB_HTTP_* `flags`.
int pb_http_stream_open_flags(const char *method, const char *url,
                              const pb_http_header_t *headers, size_t header_count,
                              const void *body, size_t body_len,
                              uint32_t timeout_ms, unsigned flags,
                              pb_http_stream_t **stream,
                              int *http_status, int64_t *content_length);

// The target of a redirect answer of `stream` (opened with
// PB_HTTP_NO_REDIRECT) as an absolute URL into `out`: scheme, host, port and
// path. false when the answer carries no usable Location or it does not fit.
bool pb_http_stream_location(pb_http_stream_t *stream, char *out, size_t cap);

// Reads up to `capacity` body bytes. Returns the byte count, 0 at the end of
// the body, or a negative value when the transfer failed.
int pb_http_stream_read(pb_http_stream_t *stream, void *buffer,
                        size_t capacity);

// Ends the transfer (also mid-body) and frees the stream. NULL is a no-op.
void pb_http_stream_close(pb_http_stream_t *stream);

// Sleeps at least `ms` milliseconds. On the ESP32 the sleep is rounded to
// whole FreeRTOS ticks (10 ms at the project's 100 Hz): a request below one
// tick becomes a plain yield, so don't build a polling loop on short sleeps.
void pb_task_sleep_ms(uint32_t ms);
void pb_task_yield(void);

// Minimum free stack the calling task has had so far (high-water mark), in
// bytes; -1 where the platform can't tell (Linux).
int pb_task_stack_free(void);

// Fixed-rate pacing without drift (RTP frames). Opaque: FreeRTOS ticks on the
// ESP32 (vTaskDelayUntil, tick-exact), CLOCK_MONOTONIC nanoseconds on Linux.
// Like vTaskDelayUntil, a missed deadline returns immediately and the next
// one still advances by one interval.
typedef struct {
    uint64_t at;
} pb_deadline_t;

void pb_deadline_init(pb_deadline_t *deadline);
void pb_task_delay_until(pb_deadline_t *deadline, uint32_t interval_ms);

// --- Network latency ----------------------------------------------------

// Switches the network link to low latency (true) for real-time two-way
// audio, and back to its normal mode (false). On the ESP32 this turns WiFi
// modem power save off: modem sleep makes the access point buffer downlink
// packets and deliver them in bursts at the DTIM beacons, which delays the
// caller's audio to the dialog's VAD by hundreds of milliseconds. Kept off
// only for the duration of a dialog call, since an always-on radio heats the
// small boards. false restores the mode that was active before the
// matching true. A no-op on Linux.
void pb_net_low_latency(bool enable);

// --- Mutex ---------------------------------------------------------------

typedef struct pb_mutex pb_mutex_t;

pb_mutex_t *pb_mutex_create(void);
void pb_mutex_lock(pb_mutex_t *mutex);
void pb_mutex_unlock(pb_mutex_t *mutex);

// --- Identity ------------------------------------------------------------

// MAC address identifying this device. On Linux: the globally administered
// (burned-in) address with the lowest interface index, skipping loopback.
// Locally administered addresses (Docker bridges, veth, VPN, randomized Wi-Fi
// MACs) only count when no burned-in one exists, so the result doesn't change
// when such interfaces come and go. Returns 0 on success, -1 if none found.
int pb_get_mac(uint8_t mac[6]);
