#include "selftest.h"

#include <string.h>

#include "api.h"
#include "config.h"
#include "logreport.h"
#include "platform.h"

// Must be last: bans unsafe string APIs for the rest of this file.
#include "banned_apis.h"

static const char *TAG = "selftest";

bool selftest_run(bool will_retry)
{
    // Skip until the device is provisioned; an unconfigured dongle has
    // no token to validate.
    if (strlen(config_phoneblock_token()) == 0) return true;
    pb_log_info(TAG, "scheduled token self-test");
    pb_selftest_t result = phoneblock_selftest(NULL, will_retry);
    bool reached = result != PB_SELFTEST_UNREACHABLE;
    // The upload would fail the same way, and log that at ERROR.
    if (!reached && will_retry) return false;
    // Piggyback the daily wakeup: ship any new WARN/ERROR log lines so a
    // running-but-misbehaving dongle (e.g. one that lost SIP registration
    // without crashing) becomes visible server-side instead of only on
    // the local web UI. No-op when there's nothing new or the user opted
    // out.
    logreport_flush();
    return reached;
}
