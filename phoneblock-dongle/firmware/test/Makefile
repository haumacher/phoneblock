
CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -Werror -O0 -g -I../main -I../core

# api_scan depends on cJSON, which ships with ESP-IDF. We compile it
# in via $(IDF_PATH); no toolchain is needed, only the source files.
# Relax warnings on the third-party cJSON.c only.
IDF_PATH ?= $(HOME)/tools/esp/esp-idf
CJSON_DIR := $(IDF_PATH)/components/json/cJSON

BINS = test_strbuf test_sip_parse test_sip_frame test_sip_srv test_sip_auth test_sip_response test_tr064_parse test_sip_client_pick test_sip_client_pick_probe test_phone_norm test_api_scan test_log_capture test_improv_proto test_blocklist_lookup test_sched_time test_smtp_body test_mail_html test_mail_calls test_mail_rcpt test_name_filter test_version_cmp test_version_marker test_http_util test_net_local test_net_exposure test_net_exposure_probe test_heap_guard test_heap_guard_low test_heap_guard_low_probe test_platform_linux test_log_capture_linux test_time_sync_tz test_ota_manifest test_stats test_stats_small test_display_model test_display_probe test_storage_budget test_storage_sim test_storage_hostfs test_vad test_dialog test_dialog_probe test_audio_manifest \
       test_announcement test_link_proto test_http_util_probe test_hostname test_hostname_probe test_board_hw test_webhook_list test_webhook_list_probe

test_sip_parse: test_sip_parse.c ../core/sip_parse.c ../core/sip_parse.h \
                ../core/dial_rules.c ../core/dial_rules.h \
                ../main/audio.c ../main/audio.h
	$(CC) $(CFLAGS) test_sip_parse.c ../core/sip_parse.c ../core/dial_rules.c ../main/audio.c -o $@

test_sip_frame: test_sip_frame.c ../main/sip_frame.c ../main/sip_frame.h \
                ../core/sip_parse.c ../core/sip_parse.h ../core/dial_rules.c
	$(CC) $(CFLAGS) test_sip_frame.c ../main/sip_frame.c ../core/sip_parse.c ../core/dial_rules.c -o $@

test_announcement: test_announcement.c ../main/announcement.c ../main/announcement.h
	$(CC) $(CFLAGS) -DPHONEBLOCK_DATA_DIR='"./.announcement-test-data"' \
	  test_announcement.c ../main/announcement.c -o $@

test_sip_srv: test_sip_srv.c ../main/sip_srv.c ../main/sip_srv.h
	$(CC) $(CFLAGS) test_sip_srv.c ../main/sip_srv.c -o $@

test_sip_auth: test_sip_auth.c ../main/sip_auth.c ../main/sip_auth.h
	$(CC) $(CFLAGS) test_sip_auth.c ../main/sip_auth.c -o $@

# The status LED setting: spec parsing and pin rules (#730).
test_board_hw: test_board_hw.c ../main/board_hw.c ../main/board_hw.h
	$(CC) $(CFLAGS) -fsanitize=address test_board_hw.c ../main/board_hw.c -o $@

# The host name setting's validator (#714).
test_hostname: test_hostname.c ../main/hostname.c ../main/hostname.h
	$(CC) $(CFLAGS) -fsanitize=address test_hostname.c ../main/hostname.c -o $@

test_hostname_probe: test_hostname_probe.c ../main/hostname.c ../main/hostname.h
	$(CC) $(CFLAGS) -fsanitize=address test_hostname_probe.c ../main/hostname.c -o $@

test_tr064_parse: test_tr064_parse.c ../core/tr064_parse.c ../core/tr064_parse.h
	$(CC) $(CFLAGS) -I../core test_tr064_parse.c ../core/tr064_parse.c -o $@

# Which Fritz!Box IP-phone entry the setup wizard writes (#708).
test_sip_client_pick: test_sip_client_pick.c ../main/sip_client_pick.c ../main/sip_client_pick.h
	$(CC) $(CFLAGS) -fsanitize=address test_sip_client_pick.c ../main/sip_client_pick.c -o $@

test_sip_client_pick_probe: test_sip_client_pick_probe.c ../main/sip_client_pick.c ../main/sip_client_pick.h
	$(CC) $(CFLAGS) -fsanitize=address test_sip_client_pick_probe.c ../main/sip_client_pick.c -o $@

test_phone_norm: test_phone_norm.c ../main/phone_norm.c ../main/phone_norm.h \
                 ../core/dial_rules.c ../core/dial_rules.h
	$(CC) $(CFLAGS) test_phone_norm.c ../main/phone_norm.c ../core/dial_rules.c -o $@

test_log_capture: test_log_capture.c ../main/log_capture.c ../main/log_capture.h
	$(CC) $(CFLAGS) test_log_capture.c ../main/log_capture.c -o $@

test_improv_proto: test_improv_proto.c ../main/improv_proto.c ../main/improv_proto.h
	$(CC) $(CFLAGS) test_improv_proto.c ../main/improv_proto.c -o $@

cjson.o: $(CJSON_DIR)/cJSON.c $(CJSON_DIR)/cJSON.h
	$(CC) -O0 -g -I$(CJSON_DIR) -c $< -o $@

test_api_scan: test_api_scan.c ../main/api_scan.c ../main/api_scan.h cjson.o
	$(CC) $(CFLAGS) -I$(CJSON_DIR) test_api_scan.c ../main/api_scan.c cjson.o -o $@

test_ota_manifest: test_ota_manifest.c ../main/ota_manifest.c ../main/ota_manifest.h ../main/version_cmp.c cjson.o
	$(CC) $(CFLAGS) -I$(CJSON_DIR) test_ota_manifest.c ../main/ota_manifest.c ../main/version_cmp.c cjson.o -o $@

# The device-code link's server answers and state machine (#621). With
# AddressSanitizer: the parsers copy server-chosen strings into fixed fields.
test_link_proto: test_link_proto.c ../main/link_proto.c ../main/link_proto.h cjson.o
	$(CC) $(CFLAGS) -fsanitize=address -I$(CJSON_DIR) test_link_proto.c \
	  ../main/link_proto.c cjson.o -o $@

# The dialog's receive path: A-law decode and the VAD (needs libm).
test_vad: test_vad.c ../main/vad.c ../main/vad.h ../main/audio.c ../main/audio.h
	$(CC) $(CFLAGS) test_vad.c ../main/vad.c ../main/audio.c -lm -o $@

# The dialog state machine, its clip-set index, the manifest selection of a
# clip set (cJSON) and the RTP receive parser.
# The clip store runs against a fresh temp directory (PB_DIALOG_TEST_DIR,
# set by main()), like test_storage_hostfs.
test_dialog: test_dialog.c ../main/dialog.c ../main/dialog.h \
             ../main/dialog_manifest.c ../main/dialog_manifest.h \
             ../main/audio_manifest.c ../main/audio_manifest.h \
             ../main/dialog_store.c ../main/dialog_store.h \
             ../main/rtp_rx.c ../main/rtp_rx.h ../main/vad.h ../main/strbuf.h cjson.o
	$(CC) $(CFLAGS) -fsanitize=address -I$(CJSON_DIR) \
	  -DPHONEBLOCK_DATA_DIR='getenv("PB_DIALOG_TEST_DIR")' \
	  test_dialog.c ../main/dialog.c ../main/dialog_manifest.c ../main/audio_manifest.c \
	  ../main/dialog_store.c ../main/rtp_rx.c cjson.o -o $@

test_dialog_probe: test_dialog_probe.c ../main/dialog.c ../main/dialog.h \
             ../main/dialog_manifest.c ../main/dialog_manifest.h \
             ../main/audio_manifest.c ../main/audio_manifest.h ../main/vad.h \
             ../main/storage_budget.c ../main/storage_budget.h cjson.o
	$(CC) $(CFLAGS) -fsanitize=address -I$(CJSON_DIR) test_dialog_probe.c ../main/dialog.c \
	  ../main/dialog_manifest.c ../main/audio_manifest.c ../main/storage_budget.c cjson.o -o $@

# The audio channel's manifest (audio_manifest.c) and the dialog tiers read
# from it (dialog_manifest.c).
test_audio_manifest: test_audio_manifest.c ../main/audio_manifest.c ../main/audio_manifest.h \
             ../main/dialog_manifest.c ../main/dialog_manifest.h ../main/dialog.c cjson.o
	$(CC) $(CFLAGS) -fsanitize=address -I$(CJSON_DIR) test_audio_manifest.c \
	  ../main/audio_manifest.c ../main/dialog_manifest.c ../main/dialog.c cjson.o -o $@

# The storage partition's size in a partition table (column 5 of its line).
part_size = $(shell awk -F, '$$1 ~ /^storage/ { gsub(/ /, "", $$5); print $$5 }' $(1))

test_storage_budget: test_storage_budget.c ../main/storage_budget.c ../main/storage_budget.h ../main/stats.h \
                     ../partitions.csv ../partitions-c3.csv ../partitions-16mb.csv
	$(CC) $(CFLAGS) -DPART_CLASSIC=$(call part_size,../partitions.csv) \
	  -DPART_C3=$(call part_size,../partitions-c3.csv) \
	  -DPART_S3=$(call part_size,../partitions-16mb.csv) \
	  test_storage_budget.c ../main/storage_budget.c -o $@

# test_storage_sim runs storage.c's LittleFS backend against the littlefs
# core the firmware links — the joltwallet/littlefs component, fetched into
# ../managed_components by the component manager (any idf.py build or
# reconfigure) — on a RAM flash (lfs_host/) with the partition size of
# partitions.csv. The core is third-party code, built once with warnings off;
# storage.c / storage_budget.c are built with ours.
LFS_DIR   := ../managed_components/joltwallet__littlefs/src/littlefs
SIM_PART  := $(call part_size,../partitions.csv)
SIM_FLAGS := -DSIM_PART_SIZE=$(SIM_PART) -Ilfs_host -I$(LFS_DIR)
LFS_CORE  := lfs_core_lfs.o lfs_core_lfs_util.o

$(LFS_DIR)/lfs.c $(LFS_DIR)/lfs_util.c:
	@echo "$@ missing: the littlefs sources come with the managed components;" >&2
	@echo "run 'idf.py reconfigure' (or any idf.py build) in phoneblock-dongle/firmware once." >&2
	@exit 1

lfs_core_%.o: $(LFS_DIR)/%.c lfs_host/lfs_sim_defs.h
	$(CC) -O2 -g -w -Ilfs_host -DLFS_DEFINES=lfs_sim_defs.h -c $< -o $@

test_storage_sim: test_storage_sim.c lfs_host/lfs_sim.c lfs_host/lfs_sim.h \
                  lfs_host/esp_littlefs.h lfs_host/esp_partition.h \
                  ../main/storage.c ../main/storage.h ../main/storage_budget.c \
                  ../main/storage_budget.h ../main/stats.h ../partitions.csv $(LFS_CORE)
	$(CC) $(CFLAGS) $(SIM_FLAGS) -DSTORAGE_UNLINK=sim_vfs_unlink \
	    test_storage_sim.c lfs_host/lfs_sim.c ../main/storage.c \
	    ../main/storage_budget.c $(LFS_CORE) -o $@

# The same simulation on the T-Dongle-S3's partition (partitions-16mb.csv),
# with its 200-call list, the 512 KB community bucket and the call
# recordings (#663) under rec/.
BINS += test_storage_sim_s3
SIM_S3_FLAGS := -DSIM_S3 -DSIM_PART_SIZE=$(call part_size,../partitions-16mb.csv) \
                -Ilfs_host -I$(LFS_DIR)
test_storage_sim_s3: test_storage_sim.c lfs_host/lfs_sim.c lfs_host/lfs_sim.h \
                     lfs_host/esp_littlefs.h lfs_host/esp_partition.h \
                     ../main/storage.c ../main/storage.h ../main/storage_budget.c \
                     ../main/storage_budget.h ../main/stats.h ../partitions-16mb.csv $(LFS_CORE)
	$(CC) $(CFLAGS) $(SIM_S3_FLAGS) -DSTORAGE_UNLINK=sim_vfs_unlink \
	    test_storage_sim.c lfs_host/lfs_sim.c ../main/storage.c \
	    ../main/storage_budget.c $(LFS_CORE) -o $@

# The CardDAV address book as a block list (#765): the streaming TEL
# extractor against answers of several servers split at every position, and
# the run/merge writer of its PBBL file, read back through blocklist_lookup.c.
# With AddressSanitizer: both parse server-chosen input into fixed buffers.
BINS += test_carddav_tel test_carddav_list test_carddav_probe test_carddav_props
# The XML layer under both readers.
CARDDAV_XML := ../main/carddav_xml.c ../main/carddav_xml.h
test_carddav_props: test_carddav_props.c ../main/carddav_props.c ../main/carddav_props.h $(CARDDAV_XML)
	$(CC) $(CFLAGS) -fsanitize=address test_carddav_props.c ../main/carddav_props.c ../main/carddav_xml.c -o $@

test_carddav_tel: test_carddav_tel.c ../main/carddav_tel.c ../main/carddav_tel.h $(CARDDAV_XML)
	$(CC) $(CFLAGS) -fsanitize=address test_carddav_tel.c ../main/carddav_tel.c ../main/carddav_xml.c -o $@

test_carddav_list: test_carddav_list.c ../main/carddav_list.c ../main/carddav_list.h \
                   ../main/carddav_tel.c ../main/carddav_tel.h $(CARDDAV_XML) \
                   ../main/blocklist_lookup.c ../main/blocklist_lookup.h \
                   ../main/phone_norm.c ../main/phone_norm.h ../core/dial_rules.c
	$(CC) $(CFLAGS) -fsanitize=address test_carddav_list.c ../main/carddav_list.c \
	  ../main/carddav_tel.c ../main/carddav_xml.c ../main/blocklist_lookup.c ../main/phone_norm.c \
	  ../core/dial_rules.c -o $@

test_carddav_probe: test_carddav_probe.c ../main/carddav_list.c ../main/carddav_list.h \
                   ../main/carddav_tel.c ../main/carddav_tel.h $(CARDDAV_XML) \
                   ../main/blocklist_lookup.c ../main/blocklist_lookup.h \
                   ../main/phone_norm.c ../main/phone_norm.h ../core/dial_rules.c
	$(CC) $(CFLAGS) -fsanitize=address test_carddav_probe.c ../main/carddav_list.c \
	  ../main/carddav_tel.c ../main/carddav_xml.c ../main/blocklist_lookup.c ../main/phone_norm.c \
	  ../core/dial_rules.c -o $@

# Finding a Fritz!Box contact by name and adding a number to it (#918).
BINS += test_fb_contact
test_fb_contact: test_fb_contact.c ../main/fb_contact.c ../main/fb_contact.h $(CARDDAV_XML) \
                 ../main/phone_norm.c ../main/phone_norm.h ../core/dial_rules.c
	$(CC) $(CFLAGS) -fsanitize=address test_fb_contact.c ../main/fb_contact.c \
	  ../main/carddav_xml.c ../main/phone_norm.c ../core/dial_rules.c -o $@

# The fetch and the lookup order through the real blocklist_sync.c,
# carddav_sync.c, storage.c (hostfs) and config.c, the network faked.
BINS += test_carddav_sync
CARDDAV_SYNC_SRCS := ../main/blocklist_sync.c ../main/carddav_sync.c ../main/carddav_list.c \
                     ../main/carddav_props.c ../main/carddav_xml.c \
                     ../main/carddav_tel.c ../main/blocklist_lookup.c ../main/phone_norm.c \
                     ../core/dial_rules.c ../main/storage.c ../main/config.c ../main/dialog.c \
                     ../main/hostname.c ../core/platform_linux.c ../main/log_capture.c
test_carddav_sync: test_carddav_sync.c linux_test_util.h $(CARDDAV_SYNC_SRCS) \
                   ../main/carddav_sync.h ../main/carddav_list.h ../main/blocklist_sync.h
	$(CC) $(CFLAGS) -fsanitize=address -pthread -DSTORAGE_HOSTFS \
	  -DPHONEBLOCK_DATA_DIR='"./.carddav-test-data"' \
	  test_carddav_sync.c $(CARDDAV_SYNC_SRCS) -o $@

test_blocklist_lookup: test_blocklist_lookup.c ../main/blocklist_lookup.c ../main/blocklist_lookup.h
	$(CC) $(CFLAGS) test_blocklist_lookup.c ../main/blocklist_lookup.c -o $@

test_sched_time: test_sched_time.c ../main/sched_time.c ../main/sched_time.h
	$(CC) $(CFLAGS) test_sched_time.c ../main/sched_time.c -o $@

# The Wi-Fi link watchdog's decision logic (#585), on simulated time.
BINS += test_link_watchdog
test_link_watchdog: test_link_watchdog.c ../main/link_watchdog.c ../main/link_watchdog.h
	$(CC) $(CFLAGS) test_link_watchdog.c ../main/link_watchdog.c -o $@

BINS += test_link_watchdog_probe
test_link_watchdog_probe: test_link_watchdog_probe.c ../main/link_watchdog.c ../main/link_watchdog.h
	$(CC) $(CFLAGS) test_link_watchdog_probe.c ../main/link_watchdog.c -o $@

test_smtp_body: test_smtp_body.c ../main/smtp_body.c ../main/smtp_body.h
	$(CC) $(CFLAGS) test_smtp_body.c ../main/smtp_body.c -o $@

test_mail_html: test_mail_html.c ../main/mail_html.c ../main/mail_html.h \
                ../main/smtp_body.c ../main/smtp_body.h
	$(CC) $(CFLAGS) test_mail_html.c ../main/mail_html.c ../main/smtp_body.c -o $@

test_mail_rcpt: test_mail_rcpt.c ../main/mail_rcpt.c ../main/mail_rcpt.h ../main/strbuf.h
	$(CC) $(CFLAGS) test_mail_rcpt.c ../main/mail_rcpt.c -o $@

test_name_filter: test_name_filter.c ../main/name_filter.c ../main/name_filter.h
	$(CC) $(CFLAGS) test_name_filter.c ../main/name_filter.c -o $@

test_version_cmp: test_version_cmp.c ../main/version_cmp.c ../main/version_cmp.h
	$(CC) $(CFLAGS) test_version_cmp.c ../main/version_cmp.c -o $@

test_version_marker: test_version_marker.c linux_test_util.h ../main/version_marker.c ../main/version_marker.h
	$(CC) $(CFLAGS) test_version_marker.c ../main/version_marker.c -o $@

test_http_util: test_http_util.c linux_test_util.h ../main/http_util.c \
                ../main/http_util.h ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_http_util.c ../main/http_util.c -o $@

test_http_util_probe: test_http_util_probe.c ../main/http_util.c ../main/http_util.h ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_http_util_probe.c ../main/http_util.c -o $@

test_net_local: test_net_local.c ../main/net_local.c ../main/net_local.h
	$(CC) $(CFLAGS) test_net_local.c ../main/net_local.c -o $@

# Which refused web clients count as "from the internet" for the once-a-day
# diagnostic, and its latch (#476).
test_net_exposure: test_net_exposure.c ../main/net_exposure.c ../main/net_exposure.h \
                   ../main/net_local.c ../main/net_local.h
	$(CC) $(CFLAGS) -fsanitize=address test_net_exposure.c ../main/net_exposure.c \
	  ../main/net_local.c -o $@

test_net_exposure_probe: test_net_exposure_probe.c ../main/net_exposure.c ../main/net_exposure.h \
                   ../main/net_local.c ../main/net_local.h
	$(CC) $(CFLAGS) -fsanitize=address test_net_exposure_probe.c ../main/net_exposure.c \
	  ../main/net_local.c -o $@

# The call webhook's receiver list: parsing the multi-line field (#843).
test_webhook_list: test_webhook_list.c ../main/webhook_list.c ../main/webhook_list.h \
                   ../main/net_local.c ../main/net_local.h ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_webhook_list.c ../main/webhook_list.c \
	  ../main/net_local.c -o $@

# Review probe: what the list accepts reads back unsplit (#843).
test_webhook_list_probe: test_webhook_list_probe.c ../main/webhook_list.c ../main/webhook_list.h \
                         ../main/net_local.c ../main/net_local.h ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_webhook_list_probe.c ../main/webhook_list.c \
	  ../main/net_local.c -o $@

test_heap_guard: test_heap_guard.c ../main/heap_guard_scan.c ../main/heap_guard_scan.h
	$(CC) $(CFLAGS) test_heap_guard.c ../main/heap_guard_scan.c -o $@

# The one-time low-heap warning: threshold, latch, message (#770).
test_heap_guard_low: test_heap_guard_low.c ../main/heap_guard_low.c ../main/heap_guard_low.h \
                     ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_heap_guard_low.c ../main/heap_guard_low.c -o $@

test_heap_guard_low_probe: test_heap_guard_low_probe.c ../main/heap_guard_low.c ../main/heap_guard_low.h ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_heap_guard_low_probe.c ../main/heap_guard_low.c -o $@

# test_stats and test_platform_linux link only core/platform_linux.c (libc +
# pthreads); the libcurl/OpenSSL half lives in platform_linux_net.c.
# The call list is a file (#589): the tests run it in a fresh temp directory
# (calls_test_util.h). test_stats_small runs the same checks with the call
# capacity of the 4 MB boards (the host build has the 16 MB / Linux one).
STATS_TEST_DEPS := calls_test_util.h ../main/stats.c ../main/stats.h ../main/api.h \
                   ../main/display.h ../core/platform_linux.c ../core/platform.h \
                   ../main/log_capture.c
STATS_TEST_SRCS := ../main/stats.c ../core/platform_linux.c ../main/log_capture.c

test_stats: test_stats.c ../main/api_fail.c $(STATS_TEST_DEPS)
	$(CC) $(CFLAGS) -fsanitize=address -pthread test_stats.c ../main/api_fail.c $(STATS_TEST_SRCS) -o $@

test_stats_small: test_stats.c ../main/api_fail.c $(STATS_TEST_DEPS)
	$(CC) $(CFLAGS) -fsanitize=address -pthread -DSTATS_CALL_CAPACITY=STATS_CALL_CAPACITY_SMALL \
	  test_stats.c ../main/api_fail.c $(STATS_TEST_SRCS) -o $@

# Which calls the status mail reports (issues #556, #589): all, or only
# blocked ones, since the last mail — on the real call list.
# Review probe of the persistent call list (#589), at the 4 MB boards' capacity.
BINS += test_calls_probe
test_calls_probe: test_calls_probe.c ../main/mail_calls.c ../main/mail_calls.h $(STATS_TEST_DEPS)
	$(CC) $(CFLAGS) -fsanitize=address -pthread -DSTATS_CALL_CAPACITY=STATS_CALL_CAPACITY_SMALL \
	  test_calls_probe.c ../main/mail_calls.c $(STATS_TEST_SRCS) -o $@

# The call recordings (#663): the mix and jitter buffer, the recorder's ring,
# writer, budget and its binding to the real call list.
BINS += test_call_rec
test_call_rec: test_call_rec.c ../main/call_rec.c ../main/call_rec.h ../main/call_rec_cfg.h \
               ../main/call_rec_mix.c ../main/call_rec_mix.h ../main/audio.c \
               ../main/storage_budget.c ../main/storage_budget.h $(STATS_TEST_DEPS)
	$(CC) $(CFLAGS) -fsanitize=address -pthread test_call_rec.c ../main/call_rec.c \
	  ../main/call_rec_mix.c ../main/audio.c ../main/storage_budget.c $(STATS_TEST_SRCS) -o $@

test_mail_calls: test_mail_calls.c ../main/mail_calls.c ../main/mail_calls.h $(STATS_TEST_DEPS)
	$(CC) $(CFLAGS) -fsanitize=address -pthread test_mail_calls.c ../main/mail_calls.c \
	  $(STATS_TEST_SRCS) -o $@

# The display's model (badge rule, caller screen, UTF-8, text fitting) on top
# of the real stats ring and the generated fonts. With AddressSanitizer: the
# UTF-8 decoder and the text fitting must never overrun, whatever the input.
test_display_model: test_display_model.c ../main/display_model.c ../main/display_model.h \
                    ../main/lcd_font.c ../main/lcd_font.h ../main/strbuf.h \
                    ../main/stats.c ../main/stats.h ../main/display.h ../main/api.h \
                    ../core/platform_linux.c ../core/platform.h ../main/log_capture.c \
                    calls_test_util.h
	$(CC) $(CFLAGS) -fsanitize=address -pthread test_display_model.c ../main/display_model.c \
	  ../main/lcd_font.c ../main/stats.c ../core/platform_linux.c ../main/log_capture.c -o $@

test_display_probe: test_display_probe.c ../main/display_model.c ../main/display_model.h \
                    ../main/lcd_font.c ../main/lcd_font.h ../main/strbuf.h \
                    ../main/stats.c ../main/stats.h ../main/display.h ../main/api.h \
                    ../core/platform_linux.c ../core/platform.h ../main/log_capture.c \
                    calls_test_util.h
	$(CC) $(CFLAGS) -fsanitize=address -pthread test_display_probe.c ../main/display_model.c \
	  ../main/lcd_font.c ../main/stats.c ../core/platform_linux.c ../main/log_capture.c -o $@

test_platform_linux: test_platform_linux.c linux_test_util.h \
                     ../core/platform_linux.c ../core/platform.h \
                     ../main/config.c ../main/config.h ../main/dialog.c ../main/dialog.h \
                     ../main/hostname.c ../main/hostname.h \
                     ../main/log_capture.c ../main/log_capture.h
	$(CC) $(CFLAGS) -pthread test_platform_linux.c ../core/platform_linux.c ../main/config.c \
	  ../main/dialog.c ../main/hostname.c ../main/log_capture.c -o $@

test_time_sync_tz: test_time_sync_tz.c linux_test_util.h ../main/time_sync_tz.c \
                   ../main/time_sync.h ../core/platform_linux.c ../core/platform.h
	$(CC) $(CFLAGS) -pthread test_time_sync_tz.c ../main/time_sync_tz.c \
	  ../core/platform_linux.c -o $@

test_log_capture_linux: test_log_capture_linux.c linux_test_util.h \
                        ../main/log_capture_linux.c ../main/log_capture.c \
                        ../main/log_capture.h ../main/stats.c ../main/stats.h \
                        ../main/config.c ../main/config.h ../main/dialog.c \
                        ../main/hostname.c ../main/hostname.h \
                        ../core/platform_linux.c ../core/platform.h
	$(CC) $(CFLAGS) -pthread test_log_capture_linux.c ../main/log_capture_linux.c \
	  ../main/log_capture.c ../main/stats.c ../main/config.c ../main/dialog.c ../main/hostname.c \
	  ../core/platform_linux.c -o $@

# The hostfs backend of storage.c. The data dir is a fresh mkdtemp()
# directory the test publishes in PB_HOSTFS_TEST_DIR.
test_storage_hostfs: test_storage_hostfs.c linux_test_util.h \
                     ../main/storage.c ../main/storage.h \
                     ../core/platform_linux.c ../core/platform.h \
                     ../main/log_capture.c ../main/log_capture.h
	$(CC) $(CFLAGS) -DSTORAGE_HOSTFS \
	  -DPHONEBLOCK_DATA_DIR='getenv("PB_HOSTFS_TEST_DIR")' -pthread \
	  test_storage_hostfs.c ../main/storage.c ../core/platform_linux.c \
	  ../main/log_capture.c -o $@

test_platform_linux_net: test_platform_linux_net.c linux_test_util.h \
                         ../core/platform_linux.c ../core/platform_linux_net.c \
                         ../core/platform.h ../main/log_capture.c
	$(CC) $(CFLAGS) -pthread test_platform_linux_net.c ../core/platform_linux.c ../core/platform_linux_net.c ../main/log_capture.c $(LINUX_NET_LIBS) -o $@

# The library of the firmware modules that the Linux tests link, and the
# service itself, come from ../linux/Makefile, shared with debian/rules
# (#624). Its dependency check applies to these goals.
LINUX_GOALS := test linux-firmware phoneblock_linux test-linux test_sip_digest_linux test_api_linux test_link_linux test_web_http_linux test_web_calls_linux test_web_wifi_linux test_webhook_linux test_web_dialog_linux test_web_rec_linux test_web_i18n_linux test_mail_status_linux test_web_exposure_linux test_web_phonebook_linux test_auth_level_probe_linux test_rtp_linux test_invite_linux test_i18n_prune_linux
include ../linux/Makefile

# The SIP digest response (sip_register.c) against RFC 2617 and long nonces.
test_sip_digest_linux: test_sip_digest_linux.c linux_test_util.h \
                       $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# announcement.c with its files in a directory of the test, ahead of the
# library's, for the Linux tests that upload or play one.
ANNOUNCEMENT_TEST_DIR = "./.announcement-linux-test-data"
announcement_test.o: ../main/announcement.c ../main/announcement.h
	$(CC) $(CFLAGS) -DSTORAGE_HOSTFS -DPHONEBLOCK_DATA_DIR='$(ANNOUNCEMENT_TEST_DIR)' \
	  -c $< -o $@

# Which downloaded announcements a language change removes (#847, #961).
# Includes i18n_sync.c for its static prune_stale().
test_i18n_prune_linux: test_i18n_prune_linux.c linux_test_util.h ../main/i18n_sync.c \
                       $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread -DSTORAGE_HOSTFS $(LINUX_PKG_CFLAGS) \
	  -DPHONEBLOCK_DATA_DIR='"./.i18n-prune-test-data"' $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# The audio after the dongle answered (#927), over a real UDP socket. Includes
# sip_register.c for its static handle_ack(); the clip store runs in a temp
# directory (PB_RTP_TEST_DIR, set by main()).
test_rtp_linux: test_rtp_linux.c linux_test_util.h ../main/sip_register.c ../main/dialog_store.c \
                announcement_test.o $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread -DSTORAGE_HOSTFS $(LINUX_PKG_CFLAGS) \
	  -DPHONEBLOCK_DATA_DIR='getenv("PB_RTP_TEST_DIR")' \
	  -DANNOUNCEMENT_TEST_DIR='$(ANNOUNCEMENT_TEST_DIR)' \
	  $< ../main/dialog_store.c announcement_test.o \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# A blocked call is answered before it is listed (#950). Includes
# sip_register.c for its static handle_invite().
test_invite_linux: test_invite_linux.c linux_test_util.h ../main/sip_register.c \
                   $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_api_linux: test_api_linux.c linux_test_util.h \
                $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# The device-code link (#621): the real web server and poll task against a
# fake of phoneblock.net's /api/link endpoints.
test_link_linux: test_link_linux.c linux_test_util.h \
                 $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_web_calls_linux: test_web_calls_linux.c linux_test_util.h \
                      $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# The once-a-day report of a refused internet client (#476) through the real
# web server and error ring.
test_web_exposure_linux: test_web_exposure_linux.c linux_test_util.h \
                         $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# How the access protection levels (#890) combine with remembered logins,
# logout and mixed settings requests.
test_auth_level_probe_linux: test_auth_level_probe_linux.c linux_test_util.h \
                             $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# Adding a caller to an existing Fritz!Box contact (#918), against a fake box.
test_web_phonebook_linux: test_web_phonebook_linux.c linux_test_util.h \
                          $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_web_wifi_linux: test_web_wifi_linux.c linux_test_util.h \
                     $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# The call recordings (#663) through the real web server; needs the
# installed web assets (rec.js) of the same build.
test_web_rec_linux: test_web_rec_linux.c linux_test_util.h announcement_test.o \
                    $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a phoneblock_linux
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) \
	  -DANNOUNCEMENT_TEST_DIR='$(ANNOUNCEMENT_TEST_DIR)' $< announcement_test.o \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

# The English fallback pack (#721) through the real web server; needs the
# installed web assets (ui_en.json) of the same build.
test_web_i18n_linux: test_web_i18n_linux.c linux_test_util.h \
                     $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a phoneblock_linux
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_web_dialog_linux: test_web_dialog_linux.c linux_test_util.h \
                       $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_webhook_linux: test_webhook_linux.c linux_test_util.h \
                    $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -pthread $(LINUX_PKG_CFLAGS) $< \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_mail_status_linux: test_mail_status_linux.c ../main/mail_status.c \
                        ../main/mail_status.h ../main/mail_calls.c \
                        ../main/mail_html.c ../main/mail_i18n.c ../main/smtp_body.c \
                        ../i18n/l10n/mail/mail_en.arb \
                        $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a
	$(CC) $(CFLAGS) -Ilfs_host -pthread $(LINUX_PKG_CFLAGS) \
	  test_mail_status_linux.c ../main/mail_status.c ../main/mail_calls.c \
	  ../main/mail_html.c ../main/mail_i18n.c ../main/smtp_body.c \
	  $(LINUX_BUILD_DIR)/libphoneblock_firmware_linux.a \
	  $(LINUX_NET_LIBS) -o $@

test_web_http_linux: test_web_http_linux.c linux_test_util.h ../main/web_http.h \
                     ../main/web_http_linux.c
	$(CC) $(CFLAGS) -pthread $(shell pkg-config --cflags libmicrohttpd) \
	  test_web_http_linux.c ../main/web_http_linux.c \
	  $(shell pkg-config --libs libmicrohttpd) -o $@

# strbuf.h is header-only; build its test with AddressSanitizer so any overrun
# of the (malloc'd) destination buffer aborts.
test_strbuf: test_strbuf.c ../main/strbuf.h
	$(CC) $(CFLAGS) -fsanitize=address test_strbuf.c -o $@

# Built with AddressSanitizer: this test exists to catch buffer overruns in
# the SIP response builder, so the sanitizer must be active for it to mean
# anything. sip_response.c / the test define _GNU_SOURCE themselves (memmem).
test_sip_response: test_sip_response.c ../main/sip_response.c ../main/sip_response.h \
                   ../core/sip_parse.c ../core/sip_parse.h ../main/audio.c \
                   ../core/dial_rules.c
	$(CC) $(CFLAGS) -fsanitize=address test_sip_response.c ../main/sip_response.c ../core/sip_parse.c ../core/dial_rules.c ../main/audio.c -o $@

# Everything. `test-host` alone needs no Linux development packages, but then
# the network, API, web server and mail tests are missing.
test: test-host test-linux

test-host: $(BINS)
	@set -e; for b in $(BINS); do echo "→ $$b"; ./$$b; done
	@echo "→ test-signing-roundtrip.sh"; ./test-signing-roundtrip.sh
	@# The web UI's dialog set builder against test_dialog.c's vector (needs node).
	@if command -v node >/dev/null; then echo "→ dialog_set_js_check.js"; node dialog_set_js_check.js; \
	 else echo "→ dialog_set_js_check.js skipped (no node)"; fi
	@# The web UI's status poll pausing in a hidden tab (#573, needs node).
	@if command -v node >/dev/null; then echo "→ poll_visibility_js_check.js"; node poll_visibility_js_check.js; \
	 else echo "→ poll_visibility_js_check.js skipped (no node)"; fi
	@# The Wi-Fi power field is prefilled once, not overwritten by status polls (#794, needs node).
	@if command -v node >/dev/null; then echo "→ wifi_power_js_check.js"; node wifi_power_js_check.js; \
	 else echo "→ wifi_power_js_check.js skipped (no node)"; fi
	@# The call recordings' A-law decode and WAV builder (#663, needs node).
	@if command -v node >/dev/null; then echo "→ rec_js_check.js"; node rec_js_check.js; \
	 else echo "→ rec_js_check.js skipped (no node)"; fi
	@# The display controls and their status loader (#773, needs node).
	@if command -v node >/dev/null; then echo "→ display_js_check.js"; node display_js_check.js; \
	 else echo "→ display_js_check.js skipped (no node)"; fi
	@# The sign-in screen only for the dongle's own 401, not ingress's (#703, needs node).
	@# The webhook field: several URLs, refused lines, test results (#843, needs node).
	@if command -v node >/dev/null; then echo "→ webhook_js_check.js"; node webhook_js_check.js; \
	 else echo "→ webhook_js_check.js skipped (no node)"; fi
	@if command -v node >/dev/null; then echo "→ login_gate_js_check.js"; node login_gate_js_check.js; \
	 else echo "→ login_gate_js_check.js skipped (no node)"; fi
	@# Password fields must not receive saved browser passwords (#792, needs node).
	@if command -v node >/dev/null; then echo "→ password_autofill_js_check.js"; node password_autofill_js_check.js; \
	 else echo "→ password_autofill_js_check.js skipped (no node)"; fi
	@# Only comments are stripped from the embedded web UI (#676, needs node).
	@if command -v node >/dev/null; then echo "→ strip_web_comments_js_check.js"; node strip_web_comments_js_check.js; \
	 else echo "→ strip_web_comments_js_check.js skipped (no node)"; fi
	@# The Fritz!Box wizard polls the 2FA state after the box asks for it (#722, needs node).
	@if command -v node >/dev/null; then echo "→ fritzbox_2fa_js_check.js"; node fritzbox_2fa_js_check.js; \
	 else echo "→ fritzbox_2fa_js_check.js skipped (no node)"; fi
	@# The access protection section is hidden behind Home Assistant ingress (#619, needs node).
	@if command -v node >/dev/null; then echo "→ ingress_ui_js_check.js"; node ingress_ui_js_check.js; \
	 else echo "→ ingress_ui_js_check.js skipped (no node)"; fi
	@# English text instead of raw keys when the served pack lacks a key (#721, needs node).
	@if command -v node >/dev/null; then echo "→ i18n_fallback_js_check.js"; node i18n_fallback_js_check.js; \
	 else echo "→ i18n_fallback_js_check.js skipped (no node)"; fi
	@# Start page and settings page, login on both, the poll on either (#844, needs node).
	@if command -v node >/dev/null; then echo "→ page_split_js_check.js"; node page_split_js_check.js; \
	 else echo "→ page_split_js_check.js skipped (no node)"; fi

# Linux build of the firmware modules plus its network tests; needs the
# extra prerequisites listed in ../linux/Makefile.
LINUX_BINS = test_platform_linux_net test_sip_digest_linux test_api_linux test_link_linux test_web_http_linux test_web_exposure_linux test_web_phonebook_linux test_auth_level_probe_linux test_web_calls_linux test_web_wifi_linux test_webhook_linux test_web_dialog_linux test_web_rec_linux test_web_i18n_linux test_mail_status_linux test_rtp_linux test_invite_linux test_i18n_prune_linux

test-linux: linux-firmware phoneblock_linux $(LINUX_BINS)
	@set -e; for b in $(LINUX_BINS); do echo "→ $$b"; ./$$b; done
	@echo "→ test_linux_web_assets.py"; python3 test_linux_web_assets.py
	@echo "→ test_linux_entrypoint.sh"; ./test_linux_entrypoint.sh
	@echo "→ test_deb_version.sh"; ./test_deb_version.sh

# The Linux build products are removed by the clean:: rule of ../linux/Makefile.
clean::
	rm -f $(BINS) $(LINUX_BINS) cjson.o announcement_test.o $(LFS_CORE) spiffs_core_*.o

.PHONY: linux-firmware phoneblock_linux test test-host test-linux clean
