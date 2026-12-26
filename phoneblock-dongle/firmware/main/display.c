#include "display.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "api.h"
#include "board.h"
#include "config.h"
#include "display_model.h"
#include "lcd_font.h"
#include "lcd_logo.h"
#include "sip_register.h"
#include "time_sync.h"
#include "wifi.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static const char *TAG = "display";

// The boards, in landscape. Each build knows only its own: the S3 build the
// T-Dongle-S3, the classic ESP32 build the T-Display (#708). Pins in
// display.h, where board.c reads them for the status LED's pin check.
typedef struct {
    const char       *name;          // for the log
    spi_host_device_t host;
    int mosi, sclk, cs, dc, rst;
    int backlight;
    bool backlight_active_low;
    // The buttons (#773), -1 where the board has none: active-low, pulled
    // up on the board. They belong to the board, like the display pins, so a
    // new board entry brings its own. Roles are for normal orientation.
    int button_newer, button_older;
    int width, height;
    // Offset of the visible window in the controller's RAM, in the swapped
    // (landscape) axes, per orientation. Turning the image by 180° mirrors
    // both axes, which may move the window to the opposite edge of the RAM.
    int gap_normal_x, gap_normal_y, gap_flipped_x, gap_flipped_y;
    // MADCTL mirroring for the normal orientation: (mirror_x, !mirror_x);
    // the flipped one swaps the two.
    bool mirror_x;
    lcd_rgb_element_order_t rgb_order;
} board_t;

#if CONFIG_IDF_TARGET_ESP32S3
// T-Dongle-S3. Offset of the 80x160
// panel inside the controller's 132x162 RAM: LilyGO's 1/26 for normal; adjust
// the flipped pair if the rotated logo appears shifted on the hardware.
static const board_t k_board = {
    .name = "T-Dongle-S3", .host = SPI2_HOST,
    .mosi = PIN_MOSI, .sclk = PIN_SCLK, .cs = PIN_CS, .dc = PIN_DC, .rst = PIN_RST,
    .backlight = PIN_BACKLIGHT, .backlight_active_low = true,
    .button_newer = PIN_BUTTON_NEWER, .button_older = PIN_BUTTON_OLDER,
    .width = DM_TDONGLE_W, .height = DM_TDONGLE_H,
    .gap_normal_x = 1, .gap_normal_y = 26, .gap_flipped_x = 1, .gap_flipped_y = 26,
    .mirror_x = false, .rgb_order = LCD_RGB_ELEMENT_ORDER_BGR,
};
#else
// LilyGO T-Display V1.1: ST7789V, 135x240. The window offsets
// (40/53 normal, 40/52 rotated) are TFT_eSPI's for this panel in landscape.
// BGR: with RGB, red and blue came out swapped in the hardware test on #727
// (the red logo showed blue, the navy background grey).
static const board_t k_board = {
    .name = "T-Display", .host = SPI3_HOST,
    .mosi = PIN_MOSI, .sclk = PIN_SCLK, .cs = PIN_CS, .dc = PIN_DC, .rst = PIN_RST,
    .backlight = PIN_BACKLIGHT, .backlight_active_low = false,
    .button_newer = PIN_BUTTON_NEWER, .button_older = PIN_BUTTON_OLDER,
    .width = DM_TDISPLAY_W, .height = DM_TDISPLAY_H,
    .gap_normal_x = 40, .gap_normal_y = 53, .gap_flipped_x = 40, .gap_flipped_y = 52,
    .mirror_x = true, .rgb_order = LCD_RGB_ELEMENT_ORDER_BGR,
};
#endif
#define LCD_PCLK_HZ   (40 * 1000 * 1000)

// Backlight. The S3 dims it by PWM instead of switching it off: the logo
// stays readable when someone looks at the Fritz!Box, at a fraction of the
// current and heat. The classic ESP32 build switches it on and off by GPIO
// instead, which keeps the LEDC driver out of its full app slot (#708):
// "dimmed" is dark there.
#if CONFIG_IDF_TARGET_ESP32S3
#define BL_PWM        1
#include "driver/ledc.h"
#define BL_TIMER      LEDC_TIMER_1
#define BL_CHANNEL    LEDC_CHANNEL_1
#define BL_FULL       255
#define BL_DIMMED     24
#else
#define BL_PWM        0
#endif
// The backlight dims after the "display_dim" setting's seconds (60 by
// default) following boot, a call that ended or a button press; "always on"
// never does (not offered on the T-Dongle-S3). The caller screen of an ended
// call stays until then, and the idle screen is drawn right before dimming,
// so a call that ended at once can still be read.
#define NEVER_US INT64_MAX

// The buttons are polled by an esp_timer instead of GPIO interrupts: that
// needs neither gpio_install_isr_service() (nothing else here installs it)
// nor an ISR in IRAM, and the debounce (dm_button_sample()) is just two equal
// samples. 20 ms is far below what a press takes.
#define BUTTON_POLL_US (20LL * 1000)

// The call's fallback end: a legitimate call is declined by the dongle
// after a few seconds (#380) while the other phones keep ringing, and the
// Fritz!Box tells the dongle nothing more about it — so the call counts as
// ended on this timeout unless a CANCEL, the spam call's teardown or the
// next call ends it first. Long enough to cover the ringing phase. Ending
// a call only starts the dim timeout: the caller screen stays.
#define CALL_TIMEOUT_US (60LL * 1000 * 1000)
// Poll connection state once a second without callbacks from other modules.
#define CONNECTION_POLL_US (1000LL * 1000)

// Frames are composed and sent in horizontal strips from one transient
// DMA buffer (5 KB on the T-Dongle-S3, 7.5 KB on the T-Display; freed after
// each frame) instead of a frame buffer (25.6 / 64.8 KB): neither board has
// PSRAM. A full T-Dongle-S3 frame is about 5 ms of transfer on a 40 MHz bus.
#define STRIP_ROWS   16
#define W            (s_mem->layout.width)

// RGB565 with the bytes swapped into the order the panel reads over SPI —
// the encoding scripts/gen-lcd-logo.py uses for the logo.
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define COLOR(r, g, b)  ((uint16_t)((RGB565(r, g, b) << 8) | (RGB565(r, g, b) >> 8)))

#define C_BACKGROUND  COLOR(16, 24, 40)     // the logo's background
#define C_WHITE       COLOR(255, 255, 255)
#define C_BLACK       COLOR(0, 0, 0)
#define C_NUMBER      COLOR(180, 190, 205)  // number below a name
#define C_SPAM        COLOR(220, 30, 30)
#define C_SUSPECT     COLOR(245, 160, 0)
#define C_LEGIT       COLOR(30, 150, 60)
#define C_NEUTRAL     COLOR(70, 80, 100)
#define C_BADGE       COLOR(230, 40, 40)
#define C_WARNING     COLOR(255, 165, 0)

// The larger state, allocated by display_start() only once this dongle
// drives a display: an ESP32 without one carries none of it (#708).
typedef struct {
    // Where things go on the panel (dm_layout(), host-tested): the caller
    // screen is a dark area with the name over the number, or the number
    // alone, and the rating band below it in the class colour; the idle
    // screen is the logo with the spam badge in its empty top-right
    // corner, above the word mark. Set before any drawing.
    dm_layout_t      layout;
    // The call on screen, written by the notifiers under s_state.
    stats_call_t     call;
    // The drawing scratch space, under s_lock: rather here than on the
    // esp_timer task's stack.
    stats_call_t     draw_call;
    dm_call_screen_t screen;
    char             call_time[DM_CALL_TIME_CAP];
    bool             time_failure_logged;
    dm_connection_state_t connection_state;
    dm_connection_t connection;
    // The newest listed calls (at most DM_BADGE_CALLS, newest first) that the
    // buttons page through, refreshed with the badge by
    // display_calls_changed(): reading the call file is no job for the
    // esp_timer task the buttons run on. Under s_state.
    stats_call_t     recent[DM_BADGE_CALLS];
    int              recent_n;
    bool             recent_loaded;
    uint16_t         logo_row[LCD_LOGO_W];  // one decoded logo row
} display_mem_t;
static display_mem_t *s_mem;

// Set once display_start() got the panel up; NULL means "no display", and
// every entry point then does nothing.
static esp_lcd_panel_handle_t s_panel;
static SemaphoreHandle_t s_done;    // given by on_trans_done
static SemaphoreHandle_t s_lock;    // serialises drawing (timer vs. httpd)
static SemaphoreHandle_t s_state;   // guards the call state below (short holds)
static SemaphoreHandle_t s_cache_lock; // serialises snapshots and publication

static esp_timer_handle_t s_redraw_timer;
// Switched off in the settings (display_set_enabled): panel off, backlight
// dark, no drawing. Written under s_lock.
static volatile bool s_off;
// The last successfully applied orientation, under s_lock.
static bool s_flipped;
static esp_timer_handle_t s_dim_timer;
static esp_timer_handle_t s_call_timer;
static esp_timer_handle_t s_connection_timer;
static esp_timer_handle_t s_button_timer;
// The backlight was turned on for the current connection fault. Only the
// esp_timer task touches it (poll_connection, under s_lock).
static bool s_connection_lit;

// The badge's count, recounted by display_calls_changed() in the task that
// changed the list: the call list is a file (#589), and reading it is no
// job for the esp_timer task the drawing runs on (3.5 KB stack, and every
// other timer waits meanwhile).
static int          s_badge;
static bool         s_call_active;       // a call is going on
static bool         s_call_shown;        // the caller screen is wanted: during
                                         // the call and until the dim timer
static uint32_t     s_call_gen;          // bumped per call
static int64_t      s_call_started_us;
static int64_t      s_dim_due_us;        // when the latest dim timer fires
static int          s_page = DM_PAGE_NONE;  // what the buttons paged to (dm_page_press)
// The backlight is at full brightness (not dimmed or dark), under s_state.
static bool s_bl_full;

// What is on the panel (the scratch space is in s_mem). All under s_lock.
static bool             s_drawn_valid;
static bool             s_drawn_call;
static uint32_t         s_drawn_gen;
static int              s_drawn_badge;
static dm_connection_t  s_drawn_connection;
static bool             s_draw_failure_logged;

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t data[16];
} lcd_cmd_t;

#if CONFIG_IDF_TARGET_ESP32S3
// ST7735 power and gamma setup. The panel is driven through ESP-IDF's
// ST7789 driver (reset, sleep-out, pixel format, address window, MADCTL
// are the same commands); these registers are ST7735-specific. Values from
// LilyGO's T-Dongle-S3 init (esp_lcd_st7735.c, MIT).
static const lcd_cmd_t k_st7735_init[] = {
    { 0xB1, 3,  { 0x05, 0x3A, 0x3A } },                          // FRMCTR1
    { 0xB2, 3,  { 0x05, 0x3A, 0x3A } },                          // FRMCTR2
    { 0xB3, 6,  { 0x05, 0x3A, 0x3A, 0x05, 0x3A, 0x3A } },        // FRMCTR3
    { 0xB4, 1,  { 0x03 } },                                      // INVCTR
    { 0xC0, 3,  { 0x62, 0x02, 0x04 } },                          // PWCTR1
    { 0xC1, 1,  { 0xC0 } },                                      // PWCTR2
    { 0xC2, 2,  { 0x0D, 0x00 } },                                // PWCTR3
    { 0xC3, 2,  { 0x8D, 0x6A } },                                // PWCTR4
    { 0xC4, 2,  { 0x8D, 0xEE } },                                // PWCTR5
    { 0xC5, 1,  { 0x0E } },                                      // VMCTR1
    { 0xE0, 16, { 0x10, 0x0E, 0x02, 0x03, 0x0E, 0x07, 0x02, 0x07,
                  0x0A, 0x12, 0x27, 0x37, 0x00, 0x0D, 0x0E, 0x10 } }, // GMCTRP1
    { 0xE1, 16, { 0x10, 0x0E, 0x03, 0x03, 0x0F, 0x06, 0x02, 0x08,
                  0x0A, 0x13, 0x26, 0x36, 0x00, 0x0D, 0x0E, 0x10 } }, // GMCTRN1
};
#endif

#if CONFIG_IDF_TARGET_ESP32
// ST7789V power and gamma setup for the LilyGO T-Display V1.1 (135x240).
// ESP-IDF's ST7789 driver only sets reset, sleep-out, pixel format, address
// window, MADCTL and display-on; with only that, the colours came out
// washed out in the hardware test on #727. Values from the ST7789_Init.h that LilyGO ships for the
// T-Display (TFT_eSPI by Bodmer, FreeBSD licence, i.e. BSD-2-Clause):
// (github.com/Xinyuan-LilyGO/TTGO-T-Display, commit
// 6f89cddcde7152b84f7afc1831b6a1dee1fc3206,
// TFT_eSPI/TFT_Drivers/ST7789_Init.h).
// Copyright (c) 2020 Bodmer (https://github.com/Bodmer). SLPOUT, NORON,
// MADCTL, COLMOD, INVON (see invert_color below), CASET/RASET and DISPON
// are left to the ESP-IDF driver.
static const lcd_cmd_t k_st7789_tdisplay_init[] = {
    { 0xB6, 2,  { 0x0A, 0x82 } },                                // DFC
    { 0xB2, 5,  { 0x0C, 0x0C, 0x00, 0x33, 0x33 } },              // PORCTRL
    { 0xB7, 1,  { 0x35 } },                                      // GCTRL
    { 0xBB, 1,  { 0x28 } },                                      // VCOMS
    { 0xC0, 1,  { 0x0C } },                                      // LCMCTRL
    { 0xC2, 2,  { 0x01, 0xFF } },                                // VDVVRHEN
    { 0xC3, 1,  { 0x10 } },                                      // VRHS
    { 0xC4, 1,  { 0x20 } },                                      // VDVS
    { 0xC6, 1,  { 0x0F } },                                      // FRCTRL2
    { 0xD0, 2,  { 0xA4, 0xA1 } },                                // PWCTRL1
    { 0xE0, 14, { 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x32, 0x44,
                  0x42, 0x06, 0x0E, 0x12, 0x14, 0x17 } },        // PVGAMCTRL
    { 0xE1, 14, { 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x31, 0x54,
                  0x47, 0x0E, 0x1C, 0x17, 0x1B, 0x1E } },        // NVGAMCTRL
};
#endif

// --- backlight --------------------------------------------------------

// Full brightness (true) or dimmed (false; dark on the ESP32 build).
static void set_backlight(bool full)
{
    s_bl_full = full && !s_off;
#if BL_PWM
    uint32_t duty = s_off ? 0 : full ? BL_FULL : BL_DIMMED;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BL_CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BL_CHANNEL);
#else
    bool lit = full && !s_off;
    gpio_set_level(k_board.backlight, lit != k_board.backlight_active_low);
#endif
}

static void redraw(void *arg);
static bool dim_always_on(void);

static void dim_backlight(void *arg)
{
    (void)arg;
    xSemaphoreTake(s_state, portMAX_DELAY);
    // A callback that was already running when a newer timer was armed
    // (brighten_for_a_while) must not cut that hold short.
    bool stale = esp_timer_get_time() < s_dim_due_us - 1000;
    bool calling = s_call_active;
    bool held = s_call_shown && !calling && !stale;
    if (held) s_call_shown = false;
    // Dimmed, the screen is the logo again: the next press starts at the
    // newest call.
    if (!calling && !stale) s_page = DM_PAGE_NONE;
    xSemaphoreGive(s_state);
    if (calling || stale) return;
    // The dimmed screen shows the idle screen, not the held caller.
    if (held) redraw(NULL);
    xSemaphoreTake(s_state, portMAX_DELAY);
    // A call or a new hold may have arrived while drawing the idle screen.
    // With "always on" the hold only ends the caller screen: the light stays.
    if (!s_call_shown && esp_timer_get_time() >= s_dim_due_us - 1000
        && !dim_always_on()) {
        set_backlight(false);
    }
    xSemaphoreGive(s_state);
}

// Whether the light stays on ("always on"). The setting is resolved by
// dm_dim_seconds() for this board, so a stored value it does not offer (a
// forged "always" on the T-Dongle-S3) is the default.
static bool dim_always_on(void)
{
    return dm_dim_seconds(config_display_dim(), DISPLAY_DIM_ALWAYS_OK) == DM_DIM_ALWAYS;
}

// How long a held or paged caller stays on screen, in microseconds: the dim
// timeout. With "always on" the light never dims, but the caller screen
// still goes back to the logo after the default timeout, or it would hide
// the connection warning (#775) for good.
static int64_t dim_after_us(void)
{
    int seconds = dm_dim_seconds(config_display_dim(), DISPLAY_DIM_ALWAYS_OK);
    if (seconds == DM_DIM_ALWAYS) seconds = DM_DIM_DEFAULT_S;
    return (int64_t)seconds * 1000 * 1000;
}

// Publishes the hold until `after_us` from now (caller holds s_state), so a
// dim callback already running cannot cut it short.
static void set_dim_due(int64_t after_us)
{
    s_dim_due_us = after_us == NEVER_US ? NEVER_US
                                        : esp_timer_get_time() + after_us;
}

// Caller holds s_state, serialising the timer with deadline publication.
static void arm_dim_timer(int64_t after_us)
{
    esp_timer_stop(s_dim_timer);
    if (after_us != NEVER_US) esp_timer_start_once(s_dim_timer, after_us);
}

// Full brightness now, dimmed the dim timeout later (unless a call is on
// screen by then; with "always on" the light stays); a held caller screen
// goes back to the idle screen then.
static void brighten_for_a_while(void)
{
    int64_t after = dim_after_us();
    xSemaphoreTake(s_state, portMAX_DELAY);
    // Publish the hold with the light so a dim callback cannot undo it.
    set_backlight(true);
    set_dim_due(after);
    arm_dim_timer(after);
    xSemaphoreGive(s_state);
}

// Sets the backlight up dark: it comes on once the logo is drawn.
static bool backlight_init(void)
{
#if BL_PWM
    ledc_timer_config_t timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .timer_num       = BL_TIMER,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .freq_hz         = 5000,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ledc_channel_config_t channel = {
        .gpio_num   = k_board.backlight,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = BL_CHANNEL,
        .timer_sel  = BL_TIMER,
        .duty       = 0,                    // dark until the logo is drawn
        .flags.output_invert = k_board.backlight_active_low,
    };
    return ledc_timer_config(&timer) == ESP_OK
        && ledc_channel_config(&channel) == ESP_OK;
#else
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << k_board.backlight,
        .mode         = GPIO_MODE_OUTPUT,
    };
    // Level first, so the pin never drives the light on while it turns
    // into an output.
    return gpio_set_level(k_board.backlight, k_board.backlight_active_low) == ESP_OK
        && gpio_config(&io) == ESP_OK;
#endif
}

static bool on_trans_done(esp_lcd_panel_io_handle_t io,
                          esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    (void)io;
    (void)event;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &woken);
    return woken == pdTRUE;
}

// Sets the landscape orientation, normal or rotated by 180°.
// Caller holds s_lock.
static esp_err_t set_orientation(bool flipped)
{
    esp_err_t err = flipped
        ? esp_lcd_panel_set_gap(s_panel, k_board.gap_flipped_x, k_board.gap_flipped_y)
        : esp_lcd_panel_set_gap(s_panel, k_board.gap_normal_x, k_board.gap_normal_y);
    bool mx = k_board.mirror_x != flipped;
    if (err == ESP_OK) err = esp_lcd_panel_swap_xy(s_panel, true);
    if (err == ESP_OK) err = esp_lcd_panel_mirror(s_panel, mx, !mx);
    if (err == ESP_OK) s_flipped = flipped;
    return err;
}

// --- composing strips ---------------------------------------------------

// Expands the run-length encoded logo (lcd_logo.h) row by row.
typedef struct {
    size_t   next;       // index of the next (count, colour) pair
    uint32_t left;       // pixels left in the current run
    uint16_t colour;
    int      row;        // logo row in s_mem->logo_row, -1 before the first
} logo_cursor_t;

// Fills `n` pixels from the logo. False if the runs end early (corrupt
// data); runs beyond one frame are simply never read.
static bool logo_fill(logo_cursor_t *c, uint16_t *out, size_t n)
{
    while (n > 0) {
        if (c->left == 0) {
            if (c->next + 1 >= lcd_logo_rle_len) return false;
            c->left   = lcd_logo_rle[c->next];
            c->colour = lcd_logo_rle[c->next + 1];
            c->next  += 2;
            continue;
        }
        size_t k = c->left < n ? c->left : n;
        for (size_t i = 0; i < k; i++) *out++ = c->colour;
        c->left -= k;
        n -= k;
    }
    return true;
}

// Decodes logo rows up to `row` into s_mem->logo_row. Rows only ever move
// forward within a frame: the scaled rows map onto them in order.
static bool logo_seek(logo_cursor_t *c, int row)
{
    while (c->row < row) {
        if (!logo_fill(c, s_mem->logo_row, LCD_LOGO_W)) return false;
        c->row++;
    }
    return true;
}

// The logo part of `rows` panel rows from y0: the logo scaled by
// logo_num / logo_den (nearest neighbour) at its place, the logo's
// background colour around it.
static bool compose_logo(uint16_t *strip, int y0, int rows, logo_cursor_t *c)
{
    const dm_layout_t *l = &s_mem->layout;
    for (int r = 0; r < rows; r++) {
        uint16_t *out = strip + r * W;
        int ly = y0 + r - l->logo_y;
        if (ly < 0 || ly >= l->logo_h) {
            for (int x = 0; x < W; x++) out[x] = C_BACKGROUND;
            continue;
        }
        if (!logo_seek(c, ly * l->logo_den / l->logo_num)) return false;
        for (int x = 0; x < W; x++) {
            int lx = x - l->logo_x;
            out[x] = lx < 0 || lx >= l->logo_w
                   ? C_BACKGROUND : s_mem->logo_row[lx * l->logo_den / l->logo_num];
        }
    }
    return true;
}

// Draws the set pixels of glyph `index` with its cell's top-left corner at
// (x, y), each as a scale x scale block, clipped per row to the strip
// holding rows y0 .. y0 + STRIP_ROWS - 1 (a scaled glyph may span strips).
static void draw_glyph(uint16_t *strip, int y0, const lcd_font_t *font,
                       int scale, int index, int x, int y, uint16_t fg)
{
    const uint8_t *bits = font->bits + (size_t)index * font->bytes_per_glyph;
    for (int sy = 0; sy < font->h * scale; sy++) {
        int row = y + sy - y0;
        if (row < 0 || row >= STRIP_ROWS) continue;
        int gy = sy / scale;
        for (int sx = 0; sx < font->w * scale; sx++) {
            int col = x + sx;
            if (col < 0 || col >= W) continue;
            int bit = gy * font->w + sx / scale;
            if (bits[bit >> 3] & (0x80 >> (bit & 7))) {
                strip[row * W + col] = fg;
            }
        }
    }
}

// Draws UTF-8 `text` from (x, y) at `scale`; a code point the fonts lack
// shows as '?'.
static void draw_text(uint16_t *strip, int y0, const lcd_font_t *font,
                      int scale, const char *text, int x, int y, uint16_t fg)
{
    if (y + font->h * scale <= y0 || y >= y0 + STRIP_ROWS) return;
    uint32_t cp;
    while ((cp = dm_utf8_next(&text)) != 0) {
        int index = cp == DM_UTF8_INVALID ? -1 : dm_glyph_index(cp);
        if (index < 0) index = dm_glyph_index('?');
        draw_glyph(strip, y0, font, scale, index, x, y, fg);
        x += font->w * scale;
    }
}

// Draws a line centred horizontally with its cell top at y.
static void draw_line(uint16_t *strip, int y0, const dm_line_t *line,
                      int y, uint16_t fg)
{
    if (!line->font || !line->text[0]) return;
    draw_text(strip, y0, line->font, s_mem->layout.text_scale, line->text,
              (W - line->width) / 2, y, fg);
}

// The badge: a pill badge_h high, right-aligned at badge_right, wide
// enough for `text` (a circle for one digit), with the count in white.
static void draw_badge(uint16_t *strip, int y0, const char *text)
{
    const dm_layout_t *l = &s_mem->layout;
    const lcd_font_t *font = &lcd_font_small;
    int text_w = dm_text_width(font, 1, text);
    int w = text_w + 8 > l->badge_h ? text_w + 8 : l->badge_h;
    int x0 = l->badge_right + 1 - w;
    // In doubled coordinates, so the cap centres and the radius (half the
    // height) fall on whole numbers; pixel centres are at odd values.
    int r2 = l->badge_h;
    int left_cx = 2 * x0 + r2;
    int right_cx = 2 * (l->badge_right + 1) - r2;
    int cy = 2 * l->badge_top + r2;
    for (int y = l->badge_top; y < l->badge_top + l->badge_h; y++) {
        int sy = y - y0;
        if (sy < 0 || sy >= STRIP_ROWS) continue;
        int dy = 2 * y + 1 - cy;
        for (int x = x0; x <= l->badge_right; x++) {
            int px = 2 * x + 1;
            int dx = px < left_cx ? left_cx - px : px > right_cx ? px - right_cx : 0;
            if (dx * dx + dy * dy <= r2 * r2) strip[sy * W + x] = C_BADGE;
        }
    }
    draw_text(strip, y0, font, 1, text, x0 + (w - text_w) / 2, l->badge_text_y, C_WHITE);
}

static uint16_t band_colour(dm_class_t cls)
{
    switch (cls) {
        case DM_CLASS_SPAM:    return C_SPAM;
        case DM_CLASS_SUSPECT: return C_SUSPECT;
        case DM_CLASS_LEGIT:   return C_LEGIT;
        default:               return C_NEUTRAL;
    }
}

static void compose_call(uint16_t *strip, int y0, const dm_call_screen_t *scr)
{
    const dm_layout_t *l = &s_mem->layout;
    dm_time_placement_t time = dm_time_placement(l, scr, s_mem->call_time);
    bool show_time = time == DM_TIME_ABOVE;
    uint16_t band = band_colour(scr->cls);
    for (int r = 0; r < STRIP_ROWS; r++) {
        uint16_t c = y0 + r < l->band_y ? C_BACKGROUND : band;
        uint16_t *row = strip + r * W;
        for (int x = 0; x < W; x++) row[x] = c;
    }
    if (scr->named && scr->name2.font) {
        draw_line(strip, y0, &scr->main, l->wrap_y1, C_WHITE);
        draw_line(strip, y0, &scr->name2, l->wrap_y2, C_WHITE);
        draw_line(strip, y0, &scr->sub, l->wrap_number_y, C_NUMBER);
    } else if (scr->named) {
        draw_line(strip, y0, &scr->main, show_time ? l->name_time_y : l->name_y, C_WHITE);
        draw_line(strip, y0, &scr->sub,
                  show_time ? l->name_number_time_y : l->name_number_y, C_NUMBER);
    } else {
        int y = scr->main.font == &lcd_font_large
            ? (show_time ? l->number_large_time_y : l->number_large_y)
            : (show_time ? l->number_small_time_y : l->number_small_y);
        draw_line(strip, y0, &scr->main, y, C_WHITE);
    }
    if (time != DM_TIME_NONE) {
        int width = dm_text_width(&lcd_font_small, l->text_scale, s_mem->call_time);
        draw_text(strip, y0, &lcd_font_small, l->text_scale, s_mem->call_time,
                  (W - width) / 2, show_time ? l->time_y : l->band_text_y,
                  show_time ? (scr->named ? C_NUMBER : C_WHITE)
                      : scr->cls == DM_CLASS_LEGIT || scr->cls == DM_CLASS_SUSPECT
                          ? C_BLACK : C_WHITE);
    }
    draw_line(strip, y0, &scr->band, l->band_text_y,
              scr->cls == DM_CLASS_SUSPECT ? C_BLACK : C_WHITE);
}

static void compose_connection(uint16_t *strip, int y0, dm_connection_t connection)
{
    const dm_layout_t *l = &s_mem->layout;
    int size = l->icon_size;
    for (int r = 0; r < STRIP_ROWS; r++) {
        int iy = y0 + r - l->icon_y;
        for (int x = 0; x < W; x++) {
            int ix = x - l->icon_x;
            uint16_t c = C_BACKGROUND;
            dm_icon_pixel_t pixel = dm_icon_pixel(connection, size, ix, iy);
            if (pixel == DM_ICON_GLYPH) c = C_WHITE;
            else if (pixel == DM_ICON_TRIANGLE) c = C_WARNING;
            else if (pixel == DM_ICON_MARK) c = C_BLACK;
            strip[r * W + x] = c;
        }
    }
}

// Composes and sends the caller, connection indicator, or logo with badge.
// False (nothing logged) on failure.
static bool send_frame(bool call, int badge, dm_connection_t connection)
{
    uint16_t *strip = heap_caps_malloc((size_t)W * STRIP_ROWS * sizeof(uint16_t),
                                       MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!strip) return false;
    char badge_text[8];
    snprintf(badge_text, sizeof(badge_text), "%d", badge);
    logo_cursor_t logo = { .row = -1 };
    bool ok = true;
    int height = s_mem->layout.height;
    for (int y0 = 0; ok && y0 < height; y0 += STRIP_ROWS) {
        // The last strip of a panel whose height is no multiple of
        // STRIP_ROWS (135 on the T-Display) is shorter.
        int rows = height - y0 < STRIP_ROWS ? height - y0 : STRIP_ROWS;
        if (call) {
            compose_call(strip, y0, &s_mem->screen);
        } else if (connection != DM_CONNECTION_OK) {
            compose_connection(strip, y0, connection);
        } else {
            ok = compose_logo(strip, y0, rows, &logo);
            if (ok && badge > 0) draw_badge(strip, y0, badge_text);
        }
        // The transfer runs from the strip buffer by DMA; reuse (or free)
        // it only once the panel IO reports it done.
        ok = ok && esp_lcd_panel_draw_bitmap(s_panel, 0, y0, W,
                                             y0 + rows, strip) == ESP_OK
                && xSemaphoreTake(s_done, pdMS_TO_TICKS(1000)) == pdTRUE;
    }
    free(strip);
    return ok;
}

// Brings the panel up to date with the current state; with `force` even if
// it already shows it (new orientation). Caller holds s_lock.
static bool draw_screen(bool force)
{
    xSemaphoreTake(s_state, portMAX_DELAY);
    bool call = s_call_shown;
    uint32_t gen = s_call_gen;
    if (call) s_mem->draw_call = s_mem->call;
    int badge = call ? 0 : s_badge;
    xSemaphoreGive(s_state);
    dm_connection_t connection = dm_connection_visible(s_mem->connection, call);

    char call_time[DM_CALL_TIME_CAP] = "";
    if (call && s_mem->layout.time_y >= 0) {
        int64_t now_epoch = time_sync_now_epoch();
        int64_t call_epoch = dm_call_epoch(s_mem->draw_call.epoch_s,
            s_mem->draw_call.this_boot ? s_mem->draw_call.at_us : 0,
            now_epoch, esp_timer_get_time());
        if (call_epoch) {
            time_t epoch = (time_t)call_epoch;
            time_t now = (time_t)now_epoch;
            struct tm call_local, now_local;
            time_sync_tz_lock();
            bool converted = (int64_t)epoch == call_epoch
                && localtime_r(&epoch, &call_local);
            bool now_converted = now != 0 && localtime_r(&now, &now_local);
            time_sync_tz_unlock();
            if (converted) {
                dm_format_call_time(call_epoch, &call_local,
                                    now_converted ? &now_local : NULL, call_time);
            }
            bool failed = !converted || (now != 0 && !now_converted);
            if (failed && !s_mem->time_failure_logged) {
                ESP_LOGW(TAG, "cannot convert display time");
                s_mem->time_failure_logged = true;
            } else if (!failed) {
                s_mem->time_failure_logged = false;
            }
        }
    }
    if (!force && s_drawn_valid && s_drawn_call == call
        && (call ? s_drawn_gen == gen && strcmp(call_time, s_mem->call_time) == 0
                 : s_drawn_connection == connection
                   && (connection != DM_CONNECTION_OK || s_drawn_badge == badge))) {
        return true;
    }
    memcpy(s_mem->call_time, call_time, sizeof(call_time));
    if (call) dm_call_screen(&s_mem->draw_call, &s_mem->layout, &s_mem->screen);
    if (!send_frame(call, badge, connection)) {
        s_drawn_valid = false;
        if (!s_draw_failure_logged) {
            s_draw_failure_logged = true;
            ESP_LOGW(TAG, "drawing failed (out of memory or panel error)");
        }
        return false;
    }
    s_drawn_valid = true;
    s_drawn_call  = call;
    s_drawn_gen   = gen;
    s_drawn_badge = badge;
    s_drawn_connection = connection;
    return true;
}

static void redraw(void *arg)
{
    (void)arg;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_panel && !s_off) draw_screen(false);
    xSemaphoreGive(s_lock);
}

static void poll_connection(void *arg)
{
    (void)arg;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    dm_connection_t old = s_mem->connection;
    dm_connection_t next = dm_connection_update(&s_mem->connection_state,
        esp_timer_get_time(), wifi_is_wps_active(), wifi_has_ip(),
        config_phoneblock_token()[0], config_sip_host()[0] && config_sip_user()[0],
        sip_register_is_registered(), api_token_is_valid());
    if (next != old) {
        s_mem->connection = next;
        s_connection_lit = false;
        ESP_LOGI(TAG, "connection display: %s",
                 next == DM_CONNECTION_WIFI ? "wifi lost" :
                 next == DM_CONNECTION_SIP ? "sip lost" :
                 next == DM_CONNECTION_TOKEN ? "token rejected" : "logo");
    }
    xSemaphoreTake(s_state, portMAX_DELAY);
    bool call_shown = s_call_shown;
    xSemaphoreGive(s_state);
    // Light the screen once per fault: when it starts, or, if a call or a
    // held caller screen was shown then, as soon as that screen is gone.
    // Otherwise the icon would first appear on the already dimmed screen.
    if (!s_off && next != DM_CONNECTION_OK && !call_shown && !s_connection_lit) {
        s_connection_lit = true;
        brighten_for_a_while();
    }
    // Skipped when the screen is up to date; retries a failed draw.
    if (!s_off) draw_screen(false);
    xSemaphoreGive(s_lock);
}

// Hands the redraw to the esp_timer task, so a notifier (SIP task, web
// server) never waits for the panel. Notifications arriving while one is
// pending fold into it: the redraw reads the latest state.
static void schedule_redraw(void)
{
    esp_timer_start_once(s_redraw_timer, 1);   // ESP_ERR_INVALID_STATE: already pending
}

// --- buttons ------------------------------------------------------------

// Shows the recent call at `index`, or the logo for DM_PAGE_NONE (or an
// index past the cached calls). The caller holds s_state; the drawing
// follows from the state, in the esp_timer task or by the caller.
static void show_page(int index)
{
    if (index >= 0 && index < s_mem->recent_n) {
        s_mem->call = s_mem->recent[index];
        s_call_shown = true;
        s_call_gen++;
        s_page = index;
    } else {
        s_call_shown = false;
        s_page = DM_PAGE_NONE;
    }
}

// A button's normal-orientation role, or the web UI's wake (`button` NULL).
// From a dark or dimmed display both show the newest listed call (the logo
// if there is none); on a lit one a button pages (dm_page_press()); during a call
// neither changes the screen. Always lights the backlight and restarts the
// dim timeout. Runs in the esp_timer task or the web server's task, never
// from an interrupt; s_lock serialises the whole wake with display switching.
static bool wake(const dm_button_t *button)
{
    if (!s_redraw_timer) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (!s_panel || s_off) {
        xSemaphoreGive(s_lock);
        return false;
    }
    int64_t after = dim_after_us();
    xSemaphoreTake(s_state, portMAX_DELAY);
    bool calling = s_call_active;
    if (!calling) {
        show_page(dm_page_press(s_page, button ? dm_button_oriented(*button, s_flipped)
                                               : DM_BUTTON_NEWER,
                                button && s_bl_full, false, s_mem->recent_n));
    }
    // Keep an old dim callback from interfering with the redraw.
    set_dim_due(NEVER_US);
    arm_dim_timer(NEVER_US);
    xSemaphoreGive(s_state);
    bool drawn = calling || draw_screen(false);
    xSemaphoreTake(s_state, portMAX_DELAY);
    set_backlight(true);
    // Start the hold after drawing, including when a call ended meanwhile.
    int64_t hold = s_call_active ? NEVER_US : after;
    set_dim_due(hold);
    arm_dim_timer(hold);
    xSemaphoreGive(s_state);
    xSemaphoreGive(s_lock);
    return drawn;
}

// Samples the buttons every BUTTON_POLL_US; only started where the board
// has buttons.
static void poll_buttons(void *arg)
{
    (void)arg;
    // Debounce stays attached to each GPIO when the orientation changes.
    static dm_button_state_t newer, older;
    bool press_newer = dm_button_sample(&newer, gpio_get_level(k_board.button_newer) == 0);
    bool press_older = dm_button_sample(&older, gpio_get_level(k_board.button_older) == 0);
    dm_button_t b;
    if (press_newer) { b = DM_BUTTON_NEWER; wake(&b); }
    if (press_older) { b = DM_BUTTON_OLDER; wake(&b); }
}

static bool buttons_start(void)
{
    if (k_board.button_newer < 0 || k_board.button_older < 0) return true;
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << k_board.button_newer) | (1ULL << k_board.button_older),
        .mode         = GPIO_MODE_INPUT,    // pulled up on the board; GPIO 35 has no internal pull
    };
    esp_err_t err = gpio_config(&io);
    if (err == ESP_OK) {
        // A frame drawn in the esp_timer task delays the poll; catching up
        // with back-to-back calls would sample a bounce as a second press.
        esp_timer_create_args_t args = { .callback = poll_buttons, .name = "lcd_btn",
                                         .skip_unhandled_events = true };
        err = esp_timer_create(&args, &s_button_timer);
    }
    if (err == ESP_OK) err = esp_timer_start_periodic(s_button_timer, BUTTON_POLL_US);
    if (err != ESP_OK) ESP_LOGW(TAG, "buttons: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

// --- notifications ------------------------------------------------------

// Every entry point checks s_redraw_timer: it is the last thing
// display_start() sets up, so it is non-NULL only once the panel showed the
// logo — before that, and on a board without a working display, the
// notifications do nothing.

void display_call_started(const stats_call_t *call)
{
    if (!s_redraw_timer) return;
    xSemaphoreTake(s_state, portMAX_DELAY);
    s_mem->call = *call;
    s_call_active = true;
    s_call_shown = true;
    s_page = dm_page_of_call(call);
    // Keep the light on with the caller state against a dim callback.
    set_backlight(true);
    s_call_gen++;
    s_call_started_us = esp_timer_get_time();
    set_dim_due(NEVER_US);
    arm_dim_timer(NEVER_US);
    xSemaphoreGive(s_state);
    esp_timer_stop(s_call_timer);
    esp_timer_start_once(s_call_timer, CALL_TIMEOUT_US);
    schedule_redraw();
}

static void end_call(bool timeout)
{
    xSemaphoreTake(s_state, portMAX_DELAY);
    bool was_active = s_call_active;
    // A timeout that raced with a new call must not end that one.
    if (timeout && esp_timer_get_time() - s_call_started_us < CALL_TIMEOUT_US - 1000) {
        was_active = false;
    }
    if (was_active) {
        s_call_active = false;
        // List changes during the call were not shown (display_calls_changed()
        // leaves the live caller alone): a re-rated caller is redrawn from the
        // list now, a deleted or cleared one leaves the screen.
        // Keep the caller if the cache allocation failed on the last load.
        if (s_mem->recent_loaded && s_page != DM_PAGE_NONE) {
            int index = dm_page_resolve(s_page, s_mem->call.seq,
                                        s_mem->recent, s_mem->recent_n);
            if (index != DM_PAGE_NONE
                && s_mem->recent[index].seq != s_mem->call.seq) {
                index = DM_PAGE_NONE;
            }
            show_page(index);
        }
    }
    xSemaphoreGive(s_state);
    if (!was_active) return;
    if (!timeout) esp_timer_stop(s_call_timer);
    brighten_for_a_while();
    schedule_redraw();
}

static void call_timeout(void *arg)
{
    (void)arg;
    end_call(true);
}

void display_call_ended(void)
{
    if (!s_redraw_timer) return;
    end_call(false);
}

void display_calls_changed(void)
{
    if (!s_redraw_timer) return;
    // Called by stats.c outside its lock, from the task that changed the list.
    // One pass over the file serves the badge and the buttons' call cache;
    // the copy is staged on the heap (it is too big for this task's stack)
    // and published under s_state.
    xSemaphoreTake(s_cache_lock, portMAX_DELAY);
    static bool allocation_failure_logged;
    stats_call_t *stage = malloc(sizeof(s_mem->recent));
    int n = stage ? stats_snapshot_calls(stage, DM_BADGE_CALLS) : 0;
    int badge = stage ? dm_count_listed_spam(stage, n)
                      : stats_count_calls(dm_is_listed_spam, DM_BADGE_CALLS);
    if (!stage && !allocation_failure_logged) {
        ESP_LOGW(TAG, "no memory for the recent calls cache");
        allocation_failure_logged = true;
    } else if (stage) {
        allocation_failure_logged = false;
    }
    xSemaphoreTake(s_state, portMAX_DELAY);
    s_badge = badge;
    if (stage) {
        memcpy(s_mem->recent, stage, sizeof(stats_call_t) * (size_t)n);
    }
    s_mem->recent_n = n;
    s_mem->recent_loaded = stage != NULL;
    // A cleared list takes a held or paged caller off the screen as well.
    if (stage && !s_call_active && s_page != DM_PAGE_NONE) {
        show_page(dm_page_resolve(s_page, s_mem->call.seq, s_mem->recent, n));
    }
    xSemaphoreGive(s_state);
    free(stage);
    xSemaphoreGive(s_cache_lock);
    schedule_redraw();
}

void display_set_flipped(bool flipped)
{
    if (!s_lock) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_panel) {
        esp_err_t err = set_orientation(flipped);
        if (err == ESP_OK) {
            if (!s_off) {
                draw_screen(true);
                // The screen may be dark: the user turns the stick over to see it.
                if (s_redraw_timer) brighten_for_a_while();
            }
            ESP_LOGI(TAG, "orientation %s", flipped ? "flipped" : "normal");
        } else {
            ESP_LOGW(TAG, "orientation: %s", esp_err_to_name(err));
        }
    }
    xSemaphoreGive(s_lock);
}

void display_dim_changed(void)
{
    if (!s_redraw_timer) return;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (!s_off) brighten_for_a_while();
    xSemaphoreGive(s_lock);
}

bool display_wake(void)
{
    return wake(NULL);
}

static bool create_timer(esp_timer_cb_t cb, const char *name, esp_timer_handle_t *out)
{
    esp_timer_create_args_t args = { .callback = cb, .name = name };
    return esp_timer_create(&args, out) == ESP_OK;
}

void display_start(void)
{
    // Callers check the setting; this guards the pins of a chip that cannot
    // take the display (T-Display DC on the PICO-D4's flash, board.c).
    if (!board_display_supported()) {
        ESP_LOGW(TAG, "%s not supported on this chip (a display pin is on its "
                 "flash bus); display off", k_board.name);
        return;
    }

    if (!backlight_init()) {
        ESP_LOGW(TAG, "backlight %s setup failed", BL_PWM ? "PWM" : "GPIO");
        return;
    }

    spi_bus_config_t bus = {
        .mosi_io_num     = k_board.mosi,
        .miso_io_num     = -1,
        .sclk_io_num     = k_board.sclk,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = k_board.width * STRIP_ROWS * (int)sizeof(uint16_t),
    };
    esp_err_t err = spi_bus_initialize(k_board.host, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "spi_bus_initialize: %s", esp_err_to_name(err));
        return;
    }

    s_done = xSemaphoreCreateBinary();
    s_lock = xSemaphoreCreateMutex();
    s_state = xSemaphoreCreateMutex();
    s_cache_lock = xSemaphoreCreateMutex();
    if (!s_done || !s_lock || !s_state || !s_cache_lock) {
        ESP_LOGW(TAG, "cannot create the display's semaphores");
        if (s_done) vSemaphoreDelete(s_done);
        if (s_lock) vSemaphoreDelete(s_lock);
        if (s_state) vSemaphoreDelete(s_state);
        if (s_cache_lock) vSemaphoreDelete(s_cache_lock);
        s_done = NULL;
        s_lock = NULL;
        s_state = NULL;
        s_cache_lock = NULL;
        spi_bus_free(k_board.host);
        return;
    }
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num         = k_board.cs,
        .dc_gpio_num         = k_board.dc,
        .spi_mode            = 0,
        .pclk_hz             = LCD_PCLK_HZ,
        .trans_queue_depth   = 10,
        .on_color_trans_done = on_trans_done,
        .user_ctx            = s_done,
        .lcd_cmd_bits        = 8,
        .lcd_param_bits      = 8,
    };
    err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)k_board.host,
                                   &io_cfg, &io);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "panel io: %s", esp_err_to_name(err));
        return;
    }

    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = k_board.rst,
        .rgb_ele_order  = k_board.rgb_order,
        .bits_per_pixel = 16,
    };
    err = esp_lcd_new_panel_st7789(io, &panel_cfg, &panel);
    if (err == ESP_OK) err = esp_lcd_panel_reset(panel);
    if (err == ESP_OK) err = esp_lcd_panel_init(panel);
#if CONFIG_IDF_TARGET_ESP32S3
    for (size_t i = 0; err == ESP_OK && i < sizeof(k_st7735_init) / sizeof(k_st7735_init[0]); i++) {
        err = esp_lcd_panel_io_tx_param(io, k_st7735_init[i].cmd,
                                        k_st7735_init[i].data,
                                        k_st7735_init[i].len);
    }
#elif CONFIG_IDF_TARGET_ESP32
    size_t n = sizeof(k_st7789_tdisplay_init) / sizeof(k_st7789_tdisplay_init[0]);
    for (size_t i = 0; err == ESP_OK && i < n; i++) {
        err = esp_lcd_panel_io_tx_param(io, k_st7789_tdisplay_init[i].cmd,
                                        k_st7789_tdisplay_init[i].data,
                                        k_st7789_tdisplay_init[i].len);
    }
#endif
    if (err == ESP_OK) err = esp_lcd_panel_invert_color(panel, true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "panel init: %s", esp_err_to_name(err));
        return;
    }

    esp_timer_handle_t redraw_timer = NULL;
    if (!create_timer(dim_backlight, "lcd_dim", &s_dim_timer)
        || !create_timer(call_timeout, "lcd_call", &s_call_timer)
        || !create_timer(redraw, "lcd_draw", &redraw_timer)
        || !create_timer(poll_connection, "lcd_conn", &s_connection_timer)) {
        ESP_LOGW(TAG, "timer setup failed");
        return;
    }

    s_mem = calloc(1, sizeof(*s_mem));
    if (!s_mem) {
        ESP_LOGW(TAG, "no memory for the display state");
        return;
    }
    dm_layout(k_board.width, k_board.height, &s_mem->layout);

    // Published under the lock: from here on display_set_flipped() may
    // redraw, but only after the boot draw below has finished.
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_panel = panel;
    err = set_orientation(config_lcd_flipped());
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "orientation: %s", esp_err_to_name(err));
    }
    // No calls listed yet at boot: the logo, without a badge.
    bool shown = err == ESP_OK && draw_screen(true);
    if (shown) esp_lcd_panel_disp_on_off(panel, true);
    else s_panel = NULL;            // stays dark; no redraws on a broken panel
    xSemaphoreGive(s_lock);
    if (!shown) return;

    // Calls may be shown from now on.
    s_redraw_timer = redraw_timer;
    display_calls_changed();
    brighten_for_a_while();
    err = esp_timer_start_periodic(s_connection_timer, CONNECTION_POLL_US);
    if (err != ESP_OK) ESP_LOGW(TAG, "connection timer: %s", esp_err_to_name(err));
    buttons_start();
    ESP_LOGI(TAG, "%s: logo shown", k_board.name);
}

bool display_was_started(void)
{
    return s_lock != NULL;
}

void display_set_enabled(bool on)
{
    if (!s_lock) {
        // Never brought up (switched off at boot): start it now.
        if (on) display_start();
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (s_panel && on == s_off) {
        xSemaphoreTake(s_state, portMAX_DELAY);
        s_off = !on;
        if (!on) {
            set_dim_due(NEVER_US);
            arm_dim_timer(NEVER_US);
            set_backlight(false);
        }
        xSemaphoreGive(s_state);
        esp_lcd_panel_disp_on_off(s_panel, on);
        if (on) {
            draw_screen(true);
            brighten_for_a_while();
        }
        ESP_LOGI(TAG, "display %s", on ? "on" : "off");
    }
    xSemaphoreGive(s_lock);
}
