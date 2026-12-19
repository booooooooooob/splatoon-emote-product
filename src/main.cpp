#include <cstdint>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <whb/log.h>
#include <whb/log_udp.h>
#include <wups.h>

WUPS_PLUGIN_NAME("Silverlight L-Hold");
WUPS_PLUGIN_DESCRIPTION("UDP multi-hook isolation build");
WUPS_PLUGIN_VERSION("0.1.3");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_LICENSE("GPL");

namespace {
constexpr uint64_t kSplatoonJpnTitleId = 0x0005000010162b00ULL;
bool sUdpReady = false;
uint64_t sLastTitleId = 0;
uint32_t sVpadCalls = 0;
uint32_t sTimeCalls = 0;
} // namespace

INITIALIZE_PLUGIN() {
    sUdpReady = WHBLogUdpInit();
    WHBLogPrintf("[silverlight_lhold] INITIALIZE_PLUGIN udp=%d", sUdpReady ? 1 : 0);
}

DEINITIALIZE_PLUGIN() {
    WHBLogPrintf("[silverlight_lhold] DEINITIALIZE_PLUGIN");
    if (sUdpReady) {
        WHBLogUdpDeinit();
        sUdpReady = false;
    }
}

ON_APPLICATION_START() {
    const uint64_t titleId = OSGetTitleID();
    sLastTitleId = titleId;
    sVpadCalls = 0;
    sTimeCalls = 0;
    WHBLogPrintf("[silverlight_lhold] ON_APPLICATION_START title=0x%016llx match=%d",
                 static_cast<unsigned long long>(titleId),
                 (titleId == kSplatoonJpnTitleId) ? 1 : 0);
}

ON_APPLICATION_ENDS() {
    WHBLogPrintf("[silverlight_lhold] ON_APPLICATION_ENDS prev=0x%016llx",
                 static_cast<unsigned long long>(sLastTitleId));
    sLastTitleId = 0;
    sVpadCalls = 0;
    sTimeCalls = 0;
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    const uint64_t titleId = OSGetTitleID();

    if (titleId != sLastTitleId) {
        sLastTitleId = titleId;
        sVpadCalls = 0;
        WHBLogPrintf("[silverlight_lhold] TITLE_CHANGED(VPAD) title=0x%016llx match=%d ret=%d",
                     static_cast<unsigned long long>(titleId),
                     (titleId == kSplatoonJpnTitleId) ? 1 : 0,
                     ret);
    }

    if (sVpadCalls < 5U || (sVpadCalls % 600U) == 0U || ret <= 0) {
        WHBLogPrintf("[silverlight_lhold] VPADRead chan=%d ret=%d err=%d calls=%u title=0x%016llx",
                     chan,
                     ret,
                     (error != nullptr) ? *error : -999,
                     sVpadCalls,
                     static_cast<unsigned long long>(titleId));
    }
    ++sVpadCalls;
    return ret;
}

DECL_FUNCTION(OSTime, OSGetTime, void) {
    const OSTime now = real_OSGetTime();
    const uint64_t titleId = OSGetTitleID();

    if (titleId != sLastTitleId) {
        sLastTitleId = titleId;
        sTimeCalls = 0;
        WHBLogPrintf("[silverlight_lhold] TITLE_CHANGED(TIME) title=0x%016llx match=%d",
                     static_cast<unsigned long long>(titleId),
                     (titleId == kSplatoonJpnTitleId) ? 1 : 0);
    }

    if (sTimeCalls == 0U || (sTimeCalls % 3000U) == 0U) {
        WHBLogPrintf("[silverlight_lhold] OSGetTime calls=%u title=0x%016llx match=%d",
                     sTimeCalls,
                     static_cast<unsigned long long>(titleId),
                     (titleId == kSplatoonJpnTitleId) ? 1 : 0);
    }
    ++sTimeCalls;
    return now;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
WUPS_MUST_REPLACE(OSGetTime, WUPS_LOADER_LIBRARY_COREINIT, OSGetTime);
