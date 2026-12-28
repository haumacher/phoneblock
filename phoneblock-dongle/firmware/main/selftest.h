#pragma once

#include <stdbool.h>

// Daily token health-check. Re-runs phoneblock_selftest() once every
// 24 h (driven by the shared scheduler task — see scheduler.c), so a
// token that gets revoked or rotated long after setup shows up in the
// dashboard's error list (via stats_record_error) before the next real
// call. Also flushes any new WARN/ERROR log lines to the server.
//
// The boot-time check stays a synchronous phoneblock_selftest() call
// from app_main, and the manual web-UI test button keeps hitting
// phoneblock_selftest() directly.

// One scheduled self-test pass: token check + log-report flush. Skips
// when no PhoneBlock token is configured. Called by the scheduler,
// which retries once when the server was unreachable. `will_retry`
// says that this pass is the one before that retry: Its failure is
// then only a warning, and the flush is left to the retry. Returns
// false if the server was unreachable, true otherwise. An error
// answer also counts as reached, because a retry would not change it.
bool selftest_run(bool will_retry);
