#define _GNU_SOURCE

// What the caller hears after the dongle answered (rtp.c, handle_ack() of
// sip_register.c), received over a real UDP socket. #927: callers missed the
// first one or two seconds of the announcement, because speech was already
// in the first packet. Now 2 s of quiet line noise go first:
//  * the announcement follows complete, first to last byte, in one gapless
//    RTP stream, and the BYE is due only after its end;
//  * a caller who hangs up during the noise ends the stream at once;
//  * the answer bot's first prompt waits as well, later ones do not, and what
//    the caller says during the noise does not count as an answer;
//  * the recording notice (#961) goes between the noise and the first prompt,
//    and nothing before the pause that follows it is recorded.

#include <errno.h>
#include <poll.h>
#include <sys/stat.h>

// The SIP side is static: handle_ack() is called as the receive loop does.
#include "../main/sip_register.c"
#include "announcement.h"
#include "audio.h"
#include "call_rec.h"
#include "dialog_store.h"
#include "linux_test_util.h"

#define LEAD_FRAMES 100     // 2 s of 20 ms, the agreed lead-in
#define MAX_FRAMES  600

typedef struct {
    uint16_t seq;
    uint32_t ts;
    uint32_t ssrc;
    uint8_t  audio[160];
} frame_t;

static frame_t s_frames[MAX_FRAMES];
static int s_caller = -1;                  // the caller's RTP socket
static struct sockaddr_in s_caller_addr;

static int udp_socket(struct sockaddr_in *addr)
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    REQUIRE(sock >= 0);
    *addr = (struct sockaddr_in){ .sin_family = AF_INET,
                                  .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    REQUIRE(bind(sock, (struct sockaddr *)addr, sizeof(*addr)) == 0);
    socklen_t len = sizeof(*addr);
    REQUIRE(getsockname(sock, (struct sockaddr *)addr, &len) == 0);
    return sock;
}

// One packet from the dongle; false after `timeout_ms` of silence.
static bool receive(frame_t *f, int timeout_ms)
{
    struct pollfd p = { .fd = s_caller, .events = POLLIN };
    if (poll(&p, 1, timeout_ms) <= 0) return false;
    uint8_t b[512];
    REQUIRE(recv(s_caller, b, sizeof(b), 0) == 12 + 160);
    REQUIRE(b[0] == 0x80 && b[1] == 8);
    f->seq  = (uint16_t)(b[2] << 8 | b[3]);
    f->ts   = (uint32_t)b[4] << 24 | (uint32_t)b[5] << 16 | (uint32_t)b[6] << 8 | b[7];
    f->ssrc = (uint32_t)b[8] << 24 | (uint32_t)b[9] << 16 | (uint32_t)b[10] << 8 | b[11];
    memcpy(f->audio, b + 12, 160);
    return true;
}

static void wait_stream_end(void)
{
    for (int i = 0; i < 100 && rtp_streaming_active(); i++) usleep(10 * 1000);
    REQUIRE(!rtp_streaming_active());
}

static void check_gapless(int n)
{
    for (int i = 1; i < n; i++) {
        REQUIRE(s_frames[i].seq == (uint16_t)(s_frames[i - 1].seq + 1));
        REQUIRE(s_frames[i].ts == s_frames[i - 1].ts + 160);
        REQUIRE(s_frames[i].ssrc == s_frames[0].ssrc);
    }
}

static int peak(const uint8_t *audio)
{
    int max = 0;
    for (int i = 0; i < 160; i++) {
        int v = alaw_to_pcm(audio[i]);
        if (v < 0) v = -v;
        if (v > max) max = v;
    }
    return max;
}

// Quiet noise: audible as a live line, far below speech, not digital silence.
static bool is_noise(const uint8_t *audio)
{
    bool varies = false;
    for (int i = 1; i < 160; i++) varies = varies || audio[i] != audio[0];
    return varies && peak(audio) < 200;
}

// An answered call whose announcement is `audio`, from its ACK on.
static void ack_announcement(sip_ctx_t *c, const uint8_t *audio, size_t len)
{
    static const char ACK[] = "ACK sip:dongle@127.0.0.1 SIP/2.0\r\n"
                              "Call-ID: call-927\r\n\r\n";
    memset(c, 0, sizeof(*c));
    dialog_t *d = &c->dialog;
    d->state = DIALOG_ANSWERED;
    snprintf(d->call_id, sizeof(d->call_id), "call-927");
    d->rtp_dest = s_caller_addr;
    d->rtp_dest_valid = true;
    // The suppressed-caller slot: its source is opened with the INVITE. From
    // here on both announcements take the same path.
    d->anonymous_announcement = true;
    d->anonymous_source_open = true;
    d->anonymous_source = (announcement_src_t){ .mem = audio, .len = len };
    handle_ack(c, ACK, (int)strlen(ACK), NULL);
    REQUIRE(d->state == DIALOG_STREAMING);
}

static void test_announcement_after_noise(void)
{
    // 2.5 frames, every byte different from its neighbours, loud from the start.
    uint8_t audio[400];
    for (size_t i = 0; i < sizeof(audio); i++) audio[i] = (uint8_t)(0x20 + i % 16);

    static sip_ctx_t ctx;
    int64_t acked = (int64_t)pb_monotonic_us();
    ack_announcement(&ctx, audio, sizeof(audio));

    int n = 0;
    while (n < MAX_FRAMES && receive(&s_frames[n], 500)) n++;
    int64_t last = (int64_t)pb_monotonic_us() - 500 * 1000;
    REQUIRE(n == LEAD_FRAMES + 3);
    check_gapless(n);
    for (int i = 0; i < LEAD_FRAMES; i++) REQUIRE(is_noise(s_frames[i].audio));

    // Complete and unchanged: no noise mixed into it.
    uint8_t heard[480];
    for (int i = 0; i < 3; i++) memcpy(heard + i * 160, s_frames[LEAD_FRAMES + i].audio, 160);
    REQUIRE(memcmp(heard, audio, sizeof(audio)) == 0);
    for (size_t i = sizeof(audio); i < sizeof(heard); i++) REQUIRE(heard[i] == 0xD5);

    // The BYE is due after the last packet, and soon after it.
    int64_t bye = ctx.dialog.bye_at_us;
    REQUIRE(bye > last);
    REQUIRE(bye >= acked + 2050 * 1000 && bye < acked + 2700 * 1000);
    wait_stream_end();
}

static void test_hangup_during_noise(void)
{
    static const uint8_t audio[1600] = { 0x20 };
    static sip_ctx_t ctx;
    ack_announcement(&ctx, audio, sizeof(audio));
    for (int i = 0; i < 10; i++) REQUIRE(receive(&s_frames[i], 500));
    rtp_request_abort();
    int more = 0;
    frame_t f;
    while (receive(&f, 200)) {
        REQUIRE(is_noise(f.audio));
        more++;
    }
    REQUIRE(more <= 2);
    wait_stream_end();
}

static void put_le32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

// A clip set of one clip per phase, `clip_len` bytes of 0x20 + phase.
static void write_clip_set(const char *lang, uint32_t clip_len)
{
    enum { HEADER = 8 + DIALOG_PHASE_COUNT * 9 };
    uint8_t h[HEADER] = { 'P', 'B', 'D', 'S', 1, DIALOG_PHASE_COUNT, HEADER, 0 };
    char path[DIALOG_STORE_PATH_CAP];
    dialog_store_file_path(path, sizeof(path), lang);
    FILE *f = fopen(path, "wb");
    REQUIRE(f != NULL);
    for (int p = 0; p < DIALOG_PHASE_COUNT; p++) {
        h[8 + p] = 1;
        uint8_t *e = h + 8 + DIALOG_PHASE_COUNT + 8 * p;
        put_le32(e, HEADER + (uint32_t)p * clip_len);
        put_le32(e + 4, clip_len);
    }
    REQUIRE(fwrite(h, 1, sizeof(h), f) == sizeof(h));
    for (int p = 0; p < DIALOG_PHASE_COUNT; p++) {
        for (uint32_t i = 0; i < clip_len; i++) fputc(0x20 + p, f);
    }
    REQUIRE(fclose(f) == 0);
}

// The caller's phone: one RTP packet of a loud tone or of silence.
static void caller_sends(int dongle_port, bool loud)
{
    static uint16_t seq;
    uint8_t b[12 + 160] = { 0x80, 8 };
    seq++;
    b[2] = (uint8_t)(seq >> 8);
    b[3] = (uint8_t)seq;
    for (int i = 0; i < 160; i++) b[12 + i] = loud ? (i / 8 % 2 ? 0x20 : 0xA0) : 0xD5;
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons((uint16_t)dongle_port),
                              .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    REQUIRE(sendto(s_caller, b, sizeof(b), 0, (struct sockaddr *)&to, sizeof(to)) > 0);
}

static void test_dialog_after_noise(void)
{
    write_clip_set("de", 320);
    dialog_set_t set;
    REQUIRE(dialog_store_read_file("de", &set));

    // The caller says "Hello?" from 0.4 s to 1.0 s, then listens. That is no
    // answer: the greeting comes at 2 s, then who-is-there after the 3 s the
    // bot waits for a silent caller — not am-aparat, and without new noise.
    rtp_play_dialog(&s_caller_addr, NULL, NULL, &set);
    const int greeting = LEAD_FRAMES, second = LEAD_FRAMES + 2 + 150;
    int n = 0;
    while (n < second + 4) {
        REQUIRE(n < MAX_FRAMES && receive(&s_frames[n], 500));
        caller_sends(config_rtp_port(), n >= 20 && n < 50);
        n++;
    }
    rtp_request_abort();
    wait_stream_end();
    frame_t f;
    while (receive(&f, 100)) {}

    check_gapless(n);
    int first_speech = -1, second_speech = -1;
    for (int i = 0; i < n; i++) {
        if (is_noise(s_frames[i].audio)) continue;
        if (first_speech < 0) first_speech = i;
        else if (i > first_speech + 1 && second_speech < 0) second_speech = i;
    }
    REQUIRE(first_speech == greeting);
    REQUIRE(is_noise(s_frames[greeting + 2].audio));
    // One tick more or less, depending on when the state machine sees the end.
    REQUIRE(second_speech >= second - 2 && second_speech <= second + 2);

    // The whole clip under the noise, and the right one.
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 160; i++) {
            int a = alaw_to_pcm(s_frames[greeting + k].audio[i]);
            int b = alaw_to_pcm(s_frames[second_speech].audio[i]);
            REQUIRE(abs(a - alaw_to_pcm(0x20 + DIALOG_PHASE_HELLO)) < 400);
            REQUIRE(abs(b - alaw_to_pcm(0x20 + DIALOG_PHASE_WHO_IS_THERE)) < 400);
        }
    }
}

#define PAUSE_FRAMES 150    // 3 s between the notice and the recording
#define NOTICE_CODE  0x35   // unlike any clip of write_clip_set()

static const char NOTICE_FILE[] = ANNOUNCEMENT_TEST_DIR "/announcement-rec.alaw";

static void write_notice(size_t len)
{
    announcement_rec_reset();
    REQUIRE(announcement_rec_write_begin(len) == PB_OK);
    uint8_t b = NOTICE_CODE;
    for (size_t i = 0; i < len; i++) REQUIRE(announcement_rec_write_append(&b, 1) == PB_OK);
    REQUIRE(announcement_rec_write_commit() == PB_OK);
}

// A listed spam call answered in dialog mode, from its ACK on.
static uint32_t ack_dialog(sip_ctx_t *c)
{
    static const char ACK[] = "ACK sip:dongle@127.0.0.1 SIP/2.0\r\n"
                              "Call-ID: call-961\r\n\r\n";
    stats_record_call("0301234560", "", NULL, VERDICT_SPAM);
    memset(c, 0, sizeof(*c));
    dialog_t *d = &c->dialog;
    d->state = DIALOG_ANSWERED;
    snprintf(d->call_id, sizeof(d->call_id), "call-961");
    d->rtp_dest = s_caller_addr;
    d->rtp_dest_valid = true;
    d->call_seq = stats_last_call_seq();
    handle_ack(c, ACK, (int)strlen(ACK), NULL);
    REQUIRE(d->state == DIALOG_STREAMING && d->interactive);
    return d->call_seq;
}

// Receives `n` frames from s_frames[from] on; the caller talks loudly
// before frame `loud_until` and is silent from then on.
static void exchange(int from, int n, int loud_until)
{
    for (int i = from; i < from + n; i++) {
        REQUIRE(i < MAX_FRAMES && receive(&s_frames[i], 500));
        caller_sends(config_rtp_port(), i < loud_until);
    }
}

static void hang_up(void)
{
    rtp_request_abort();
    wait_stream_end();
    frame_t f;
    while (receive(&f, 100)) {}
    // The writer finishes the file on its own.
    call_rec_info_t info;
    for (int i = 0; i < 100; i++) {
        call_rec_get_info(&info);
        if (!info.active) return;
        usleep(20 * 1000);
    }
    REQUIRE(!"recording still active");
}

static bool frame_is(const uint8_t *audio, int code)
{
    for (int i = 0; i < 160; i++) {
        if (abs(alaw_to_pcm(audio[i]) - alaw_to_pcm((uint8_t)code)) >= 400) return false;
    }
    return true;
}

static bool recording_active(void)
{
    call_rec_info_t info;
    call_rec_get_info(&info);
    return info.active;
}

static void test_notice_before_recording(void)
{
    static sip_ctx_t ctx;
    const int notice = LEAD_FRAMES, pause = notice + 5, clip = pause + PAUSE_FRAMES;
    const int recorded = 75, n = clip + recorded;
    write_notice(4 * 160 + 80);              // 4.5 frames

    // The caller talks loudly all along until shortly before the recording.
    uint32_t seq = ack_dialog(&ctx);
    exchange(0, clip - 5, clip - 10);
    REQUIRE(!recording_active());
    exchange(clip - 5, n - (clip - 5), 0);
    REQUIRE(recording_active());
    hang_up();

    // On the wire: noise, the notice, noise, the greeting.
    check_gapless(n);
    for (int i = 0; i < n; i++) {
        const uint8_t *a = s_frames[i].audio;
        if (i >= notice && i < notice + 4) REQUIRE(frame_is(a, NOTICE_CODE));
        else if (i == notice + 4) REQUIRE(peak(a) > 1000);
        else if (i == clip || i == clip + 1) REQUIRE(frame_is(a, 0x20 + DIALOG_PHASE_HELLO));
        else REQUIRE(is_noise(a));
    }

    // The recording starts with the greeting: no notice, nothing of what the
    // caller said before. After the greeting it is quiet to the end.
    size_t size = 0;
    int fd = call_rec_open(seq, &size);
    REQUIRE(fd >= 0);
    int frames = (int)(size / 160);
    REQUIRE(size % 160 == 0 && frames >= recorded - 1 && frames <= recorded + 3);
    for (int i = 0; i < frames; i++) {
        uint8_t a[160];
        REQUIRE(read(fd, a, sizeof(a)) == (ssize_t)sizeof(a));
        if (i < 2) REQUIRE(frame_is(a, 0x20 + DIALOG_PHASE_HELLO));
        else REQUIRE(peak(a) < 400);
    }
    close(fd);
}

static void test_hangup_before_recording(void)
{
    static sip_ctx_t ctx;
    write_notice(160);
    uint32_t seq = ack_dialog(&ctx);
    exchange(0, LEAD_FRAMES + 1 + PAUSE_FRAMES - 10, 0);   // late in the pause
    hang_up();
    REQUIRE(call_rec_seconds(seq) == 0);
}

// The caller could not be told: the dialog is held, but not recorded.
static void test_no_recording_without_notice(void)
{
    static sip_ctx_t ctx;

    // Cut short while it plays (the file shrinks after it was opened).
    write_notice(40 * 160);
    uint32_t seq = ack_dialog(&ctx);
    REQUIRE(truncate(NOTICE_FILE, 160) == 0);
    const int clip = LEAD_FRAMES + 2 + PAUSE_FRAMES;
    exchange(0, clip + 60, 0);
    REQUIRE(!recording_active());
    hang_up();
    REQUIRE(call_rec_seconds(seq) == 0);
    bool greeted = false;
    for (int i = clip - 2; i < clip + 3; i++) {
        greeted = greeted || frame_is(s_frames[i].audio, 0x20 + DIALOG_PHASE_HELLO);
    }
    REQUIRE(greeted);

    // None on the device: straight to the greeting.
    announcement_rec_reset();
    seq = ack_dialog(&ctx);
    exchange(0, LEAD_FRAMES + 60, 0);
    REQUIRE(!recording_active());
    hang_up();
    REQUIRE(call_rec_seconds(seq) == 0);
    REQUIRE(frame_is(s_frames[LEAD_FRAMES].audio, 0x20 + DIALOG_PHASE_HELLO));
}

// Option off: recorded from the first packet on, no notice, as before.
static void test_recording_without_option(void)
{
    static sip_ctx_t ctx;
    write_notice(160);
    config_update_t off = { .rec_notice = "0" };
    REQUIRE(config_update(&off) == 0);
    uint32_t seq = ack_dialog(&ctx);
    exchange(0, LEAD_FRAMES + 2, 0);
    REQUIRE(recording_active());
    hang_up();
    REQUIRE(frame_is(s_frames[LEAD_FRAMES].audio, 0x20 + DIALOG_PHASE_HELLO));
    REQUIRE(call_rec_seconds(seq) == 2);
    announcement_rec_reset();
}

int main(void)
{
    char config_path[256], data_dir[256];
    use_temp_config(config_path, sizeof(config_path));
    snprintf(data_dir, sizeof(data_dir), "%s/phoneblock-rtp-XXXXXX",
             getenv("TMPDIR") && getenv("TMPDIR")[0] ? getenv("TMPDIR") : "/tmp");
    REQUIRE(mkdtemp(data_dir) != NULL);
    REQUIRE(setenv("PB_RTP_TEST_DIR", data_dir, 1) == 0);
    config_load();

    // A free RTP port, not the default one: a service may run on this host.
    struct sockaddr_in free_addr;
    close(udp_socket(&free_addr));
    config_update_t port = { .has_rtp_port = true, .rtp_port = ntohs(free_addr.sin_port) };
    REQUIRE(config_update(&port) == 0);

    s_caller = udp_socket(&s_caller_addr);
    test_announcement_after_noise();
    test_hangup_during_noise();
    test_dialog_after_noise();

    char calls_dir[256], calls_path[300], rec_dir[300];
    stats_setup();
    use_temp_calls(calls_dir, sizeof(calls_dir), calls_path, sizeof(calls_path));
    snprintf(rec_dir, sizeof(rec_dir), "%s/rec", calls_dir);
    REQUIRE(call_rec_init(rec_dir));
    REQUIRE(announcement_init() == PB_OK);
    REQUIRE(dialog_store_write_index("de", NULL) == PB_OK);
    config_update_t rec = { .ab_mode = "dialog", .rec_enabled = "1", .rec_notice = "1" };
    REQUIRE(config_update(&rec) == 0);
    test_notice_before_recording();
    test_hangup_before_recording();
    test_no_recording_without_notice();
    test_recording_without_option();
    call_rec_delete_all();
    dialog_store_drop_index();
    rmdir(rec_dir);
    stats_calls_close();
    unlink(calls_path);
    rmdir(calls_dir);
    rmdir(ANNOUNCEMENT_TEST_DIR);

    char path[DIALOG_STORE_PATH_CAP];
    dialog_store_file_path(path, sizeof(path), "de");
    unlink(path);
    rmdir(data_dir);
    unlink(config_path);
    close(s_caller);
    printf("test_rtp_linux: all tests passed\n");
    return 0;
}
