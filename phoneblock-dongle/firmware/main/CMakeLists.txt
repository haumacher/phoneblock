# Board extras: the logo, spam badge and caller screen on the TFT of the
# LilyGO T-Dongle-S3 (ESP32-S3) and the T-Display V1.1 (classic ESP32),
# each switched on by the "display" setting (board.h). The display renderer
# stays out of the C3's source list (display.h turns the notifications into
# empty inline functions there).
set(_board_srcs)
set(_board_requires)
idf_build_get_property(_target IDF_TARGET)
# The call recordings (#663, call_rec_cfg.h) likewise: the 16 MB S3 only, the
# 4 MB boards carry none of their code, web UI or strings.
if(_target STREQUAL "esp32s3")
    list(APPEND _board_srcs "display.c" "display_model.c" "lcd_font.c" "lcd_logo.c")
    list(APPEND _board_srcs "call_rec.c" "call_rec_mix.c")
    list(APPEND _board_requires esp_lcd esp_driver_spi esp_driver_ledc efuse)
endif()
# The classic ESP32 drives the LilyGO T-Display V1.1 when the user switches
# the display on (#708): the same display code, with the backlight switched by GPIO, so no
# LEDC driver in its full app slot.
if(_target STREQUAL "esp32")
    list(APPEND _board_srcs "display.c" "display_model.c" "lcd_font.c" "lcd_logo.c")
    list(APPEND _board_requires esp_lcd esp_driver_spi)
endif()

idf_component_register(
    SRCS ${_board_srcs} "main.c" "sip_register.c" "sip_response.c" "sip_transport.c" "sip_frame.c" "sip_srv.c" "sip_auth.c" "api.c" "api_fail.c" "api_scan.c" "../core/sip_parse.c" "audio.c" "rtp.c" "rtp_rx.c" "vad.c" "dialog.c" "dialog_manifest.c" "audio_manifest.c" "dialog_store.c" "stats.c" "log_capture.c" "config.c" "hostname.c" "smtp_body.c" "web.c" "web_http_esp32.c" "web_auth.c" "web_access.c" "webhook.c" "webhook_list.c" "net_local.c" "net_exposure.c" "tr064.c" "sip_client_pick.c" "../core/tr064_parse.c" "../core/platform_esp32.c" "announcement.c" "scheduler.c" "sched_time.c" "time_sync.c" "time_sync_tz.c" "mail.c" "mail_calls.c" "mail_html.c"
        "mail_status.c" "mail_i18n.c" "mail_rcpt.c" "name_filter.c" "sync.c" "phone_norm.c" "../core/dial_rules.c" "selftest.c" "firmware_update.c" "ota_manifest.c" "version_cmp.c" "report_queue.c" "http_util.c" "wifi.c" "link_watchdog.c" "status_led.c" "board.c" "board_hw.c" "chip_temp.c" "crashreport.c" "logreport.c" "improv.c" "improv_proto.c" "blocklist_lookup.c" "blocklist_sync.c" "carddav_tel.c" "carddav_list.c" "carddav_props.c" "carddav_sync.c" "carddav_xml.c" "fb_contact.c" "storage.c" "storage_budget.c" "manifest_sig.c" "i18n_sync.c" "heap_guard.c" "heap_guard_low.c" "heap_guard_scan.c" "tls_fragment.c"
    INCLUDE_DIRS "." "../core"
    # index.html is embedded gzipped via a custom command below; the
    # announcement is no longer baked in (issue #460 — downloaded per locale).
    EMBED_FILES "web/ab-logo-bot.svg"
    REQUIRES
        esp_http_client
        esp_http_server
        esp-tls
        mbedtls
        esp_netif
        esp_event
        esp_wifi
        wpa_supplicant
        esp_driver_gpio
        esp_driver_rmt
        esp_driver_uart
        esp_driver_usb_serial_jtag
        esp_driver_tsens
        esp_timer
        esp_app_format
        nvs_flash
        json
        mdns
        app_update
        esp_https_ota
        espcoredump
        protocol_examples_common
        # The storage partition's filesystem on every target (storage.h),
        # the managed component from main/idf_component.yml.
        joltwallet__littlefs
        ${_board_requires}
)

# HTTPS clients ask for 4 KB records (tls_fragment.c, #711; not SMTP/SIP-TLS, #734): esp-tls has
# no hook into its mbedtls_ssl_config, so mbedtls_ssl_setup() is wrapped.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=mbedtls_ssl_setup")

# Bake the ENGLISH web-UI strings into the image as the universal offline
# fallback (most widely understood), stripped (drop the ARB @key metadata, keep
# @@locale) from i18n/l10n/ui/ui_en.arb. web.c serves this at /api/i18n/ui when
# no downloaded pack for the active locale is present; the browser reads it
# same-origin. Embedded gzipped like the SPA below (45 KB -> 14 KB), with the
# same "Content-Encoding: gzip". German is NOT embedded — it is a normal
# downloaded locale like any other (its source ui_de.arb is the translation
# source).
# The strings of the call recordings (status.rec.*, #663) only where they
# exist: the 4 MB boards drop them. Those without a display (the C3) also drop
# the display's (status.system.display.*, #773). _ui_drop is a '|'-separated
# list of key prefixes.
set(_ui_en_arb  "${CMAKE_CURRENT_SOURCE_DIR}/../i18n/l10n/ui/ui_en.arb")
set(_ui_en_json "${CMAKE_CURRENT_BINARY_DIR}/ui_en.json")
set(_ui_en_gz   "${CMAKE_CURRENT_BINARY_DIR}/ui_en.json.gz")
if(_target STREQUAL "esp32s3")
    set(_ui_drop "-")
elseif(_target STREQUAL "esp32")
    set(_ui_drop "status.rec.")
else()
    set(_ui_drop "status.rec.|status.system.display.")
endif()
add_custom_command(
    OUTPUT  "${_ui_en_gz}"
    COMMAND python3 -c "import json,sys;d=json.load(open(sys.argv[1],encoding='utf-8'));p=sys.argv[3];json.dump({k:v for k,v in d.items() if (k=='@@locale' or not k.startswith('@')) and not k.startswith(tuple(p.split('|')))},open(sys.argv[2],'w',encoding='utf-8'),ensure_ascii=False,separators=(',',':'))" "${_ui_en_arb}" "${_ui_en_json}" "${_ui_drop}"
    COMMAND gzip -9 -n -c "${_ui_en_json}" > "${_ui_en_gz}"
    DEPENDS "${_ui_en_arb}"
    COMMENT "Stripping and gzipping ui_en.arb -> ui_en.json.gz (embedded English UI fallback)"
    VERBATIM)
target_add_binary_data(${COMPONENT_LIB} "${_ui_en_gz}" BINARY DEPENDS "${_ui_en_gz}")

# Same for the status-mail strings: bake the ENGLISH mail pack into the image as
# the universal offline fallback, stripped from i18n/l10n/mail/mail_en.arb.
# mail_i18n.c parses this once and uses it whenever the downloaded pack for the
# active ui_lang is missing/invalid. German is NOT compiled in — it is a normal
# downloaded locale (mail_de.arb is the translation source).
set(_mail_en_arb  "${CMAKE_CURRENT_SOURCE_DIR}/../i18n/l10n/mail/mail_en.arb")
set(_mail_en_json "${CMAKE_CURRENT_BINARY_DIR}/mail_en.json")
add_custom_command(
    OUTPUT  "${_mail_en_json}"
    COMMAND python3 -c "import json,sys;d=json.load(open(sys.argv[1],encoding='utf-8'));json.dump({k:v for k,v in d.items() if k=='@@locale' or not k.startswith('@')},open(sys.argv[2],'w',encoding='utf-8'),ensure_ascii=False,separators=(',',':'))" "${_mail_en_arb}" "${_mail_en_json}"
    DEPENDS "${_mail_en_arb}"
    COMMENT "Stripping mail_en.arb -> mail_en.json (embedded English mail fallback)"
    VERBATIM)
target_add_binary_data(${COMPONENT_LIB} "${_mail_en_json}" TEXT DEPENDS "${_mail_en_json}")

# The dashboard SPA (web/index.html) is a self-contained ~204 KB blob whose
# .rodata dominates the app image. Gzip it at build time and embed the .gz
# instead of the raw file (~204 KB -> ~35 KB in flash); handle_root() in web.c
# serves it with "Content-Encoding: gzip". `gzip -9 -n` (no name/timestamp)
# keeps the output reproducible across builds. Regenerated automatically
# whenever web/index.html changes (MAIN_DEPENDENCY on the source).
# Whole-line // comments are dropped first (scripts/strip-js-comments.py,
# #676): they stay in the source but would cost ~18 KB of gzipped flash.
set(strip_js_comments "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/strip-js-comments.py")
set(index_html_src "${CMAKE_CURRENT_SOURCE_DIR}/web/index.html")
set(index_html_stripped "${CMAKE_CURRENT_BINARY_DIR}/index.stripped.html")
set(index_html_gz "${CMAKE_CURRENT_BINARY_DIR}/index.html.gz")
# The loader of the display's part (web/display.js, #773) is dropped where
# there is no display.
if(_target STREQUAL "esp32" OR _target STREQUAL "esp32s3")
    set(_index_drop "")
else()
    set(_index_drop --drop display-ui)
endif()
add_custom_command(
    OUTPUT "${index_html_gz}"
    COMMAND python3 "${strip_js_comments}" "${index_html_src}" "${index_html_stripped}" ${_index_drop}
    COMMAND gzip -9 -n -c "${index_html_stripped}" > "${index_html_gz}"
    MAIN_DEPENDENCY "${index_html_src}"
    DEPENDS "${strip_js_comments}"
    COMMENT "Gzipping dashboard SPA (web/index.html)"
    VERBATIM)
target_add_binary_data(${COMPONENT_LIB} "${index_html_gz}" BINARY
    DEPENDS "${index_html_gz}")

# The call recordings' part of the web UI (web/rec.js, #663), gzipped like the
# SPA, served at /rec.js — on the S3 only (see _board_srcs above).
if(_target STREQUAL "esp32s3")
    set(rec_js_src "${CMAKE_CURRENT_SOURCE_DIR}/web/rec.js")
    set(rec_js_stripped "${CMAKE_CURRENT_BINARY_DIR}/rec.stripped.js")
    set(rec_js_gz "${CMAKE_CURRENT_BINARY_DIR}/rec.js.gz")
    add_custom_command(
        OUTPUT "${rec_js_gz}"
        COMMAND python3 "${strip_js_comments}" "${rec_js_src}" "${rec_js_stripped}"
        COMMAND gzip -9 -n -c "${rec_js_stripped}" > "${rec_js_gz}"
        MAIN_DEPENDENCY "${rec_js_src}"
        DEPENDS "${strip_js_comments}"
        COMMENT "Gzipping the call recordings' web UI (web/rec.js)"
        VERBATIM)
    target_add_binary_data(${COMPONENT_LIB} "${rec_js_gz}" BINARY
        DEPENDS "${rec_js_gz}")
endif()

# The display's part of the web UI (web/display.js, #773): the backlight
# timeout and the wake button, served at /display.js on the boards with a
# display (the T-Dongle-S3 and the classic ESP32).
if(_target STREQUAL "esp32" OR _target STREQUAL "esp32s3")
    set(display_js_src "${CMAKE_CURRENT_SOURCE_DIR}/web/display.js")
    set(display_js_stripped "${CMAKE_CURRENT_BINARY_DIR}/display.stripped.js")
    set(display_js_gz "${CMAKE_CURRENT_BINARY_DIR}/display.js.gz")
    add_custom_command(
        OUTPUT "${display_js_gz}"
        COMMAND python3 "${strip_js_comments}" "${display_js_src}" "${display_js_stripped}"
        COMMAND gzip -9 -n -c "${display_js_stripped}" > "${display_js_gz}"
        MAIN_DEPENDENCY "${display_js_src}"
        DEPENDS "${strip_js_comments}"
        COMMENT "Gzipping the display's web UI (web/display.js)"
        VERBATIM)
    target_add_binary_data(${COMPONENT_LIB} "${display_js_gz}" BINARY
        DEPENDS "${display_js_gz}")
endif()
