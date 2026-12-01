#pragma once

#include <stdbool.h>

#include "stats.h"

#include "display_cfg.h"

// The board's TFT: on the ESP32-S3 build the LilyGO T-Dongle-S3's 0.96"
// ST7735 (160x80), always; on the classic ESP32 build the LilyGO T-Display
// V1.1's 1.14" ST7789 (240x135), when the user picked it in the web UI
// (#708; default: no display, and then nothing below touches a pin). Built
// for IDF_TARGET=esp32s3 and esp32 (display.c, display_model.c, lcd_*.c,
// see main/CMakeLists.txt); on the ESP32-C3 image and the Linux daemon the
// notifications below are empty inline functions, so the callers in
// stats.c / sip_register.c need no #if and those builds carry none of it.
//
// Screens (layout in display_model.h, drawing in display.c):
//   idle  — the PhoneBlock logo, with a red badge counting the blocked spam
//           calls currently in the call list (hidden while 0; clearing the
//           list in the web UI clears it).
//   call  — the incoming caller, like a phone in the room: name and number,
//           or the number with its PhoneBlock rating. Shown from the
//           screening decision on. When the call ends for the dongle
//           (CANCEL, the spam call's teardown) or a 60 s fallback timeout
//           runs out, it stays, so a call that ended at once (a fax, another
//           phone picking up) can still be read; it goes back to the logo
//           when the backlight dims after the set time. A new call replaces it.
// The backlight is full while a call is shown and for the dim timeout (the
// "display_dim" setting, 60 s by default) after boot or a call, dimmed
// otherwise (off on the T-Display, which switches it by GPIO). The
// T-Display's two buttons (#773) bring it back and page through the recent
// calls (lower: older, upper: newer, relative to the image); the web UI can
// wake it and show the newest call. Button drawing
// runs in the esp_timer task; the web wake handler draws synchronously.
// Other notifications schedule drawing. Failures are
// logged once and leave the display as it is — the dongle works without it
// (the board also exists without a display).

#if DISPLAY_PRESENT

// The board's wiring. The status LED must keep off these pins while the
// display is on (board.c).
#if CONFIG_IDF_TARGET_ESP32S3
// T-Dongle-S3, as in LilyGO's factory firmware.
#define PIN_MOSI      3
#define PIN_SCLK      5
#define PIN_CS        4
#define PIN_DC        2
#define PIN_RST       1
#define PIN_BACKLIGHT 38    // active-low
// No buttons: the dongle has no free one.
#define PIN_BUTTON_NEWER (-1)
#define PIN_BUTTON_OLDER (-1)
#define DISPLAY_BUTTON_MASK 0ULL
// The dimmed backlight still shows the logo, and full brightness all the
// time means heat (#606): "always on" is not offered.
#define DISPLAY_DIM_ALWAYS_OK 0
#else
// T-Display V1.1, as in LilyGO's TTGO-T-Display examples.
#define PIN_MOSI      19
#define PIN_SCLK      18
#define PIN_CS        5
#define PIN_DC        16    // the flash on chips with embedded flash (board.c)
#define PIN_RST       23
#define PIN_BACKLIGHT 4     // active-high
// Normal orientation (assumed USB right): GPIO 0 lower, GPIO 35 upper.
// Both are active-low with a board pull-up; GPIO 35 has no internal pull.
#define PIN_BUTTON_NEWER 35
#define PIN_BUTTON_OLDER 0
// GPIO 35 is input-only (and forbidden for the LED anyway): counting it
// would make board_display_fits() refuse the board.
#define DISPLAY_BUTTON_MASK (1ULL << PIN_BUTTON_OLDER)
// Dimmed is dark here, so keeping it lit all the time is a plain choice.
#define DISPLAY_DIM_ALWAYS_OK 1
#endif
// The pins the status LED must keep off, the buttons' included.
#define DISPLAY_PIN_MASK ((1ULL << PIN_MOSI) | (1ULL << PIN_SCLK) | (1ULL << PIN_CS) \
                          | (1ULL << PIN_DC) | (1ULL << PIN_RST) \
                          | (1ULL << PIN_BACKLIGHT) | DISPLAY_BUTTON_MASK)

// Brings the panel up and shows the logo. Called only where the display is
// on (board_effective()).
void display_start(void);

// Turns the display upside down (true) or back to normal and redraws the
// current screen. Called by the web UI after the setting was stored; does
// nothing if the display did not come up.
void display_set_flipped(bool flipped);

// Switches the display on or off at run time (the "display" setting,
// board.h). Starts it if it was never brought up; off leaves the panel
// dark until switched on again.
void display_set_enabled(bool on);

// Whether display_start() ran in this boot. Its pins then stay the
// display's even while it is switched off: SPI and backlight are
// routed once, and a status LED borrowing a pin would cut that routing
// (board.c refuses it until the next restart).
bool display_was_started(void);

// The "display_dim" setting changed (config_display_dim()): the backlight
// comes on and the new timeout runs from now. Does nothing without a display.
void display_dim_changed(void);

// Wakes the display like a button press does: the backlight on, the newest
// listed call (the logo if there is none), the dim timeout restarted. While
// a call is on only the backlight is touched. Returns false if no display
// is running or the screen could not be drawn.
bool display_wake(void);

// A new incoming call was screened; `call` is its entry as the call list
// would show it (copied). Replaces any call on screen.
void display_call_started(const stats_call_t *call);

// The call on screen ended for the dongle. Its caller screen stays, with
// the backlight full, until the backlight dims.
void display_call_ended(void);

// The call list changed (entry added or dropped, re-rated, cleared): the
// badge is recounted.
void display_calls_changed(void);

#else

static inline void display_call_started(const stats_call_t *call) { (void)call; }
static inline void display_call_ended(void) {}
static inline void display_calls_changed(void) {}

#endif
