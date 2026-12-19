#include <cstdint>
#include <whb/log.h>
#include <whb/log_udp.h>
#include <wups.h>
#include <coreinit/title.h>

WUPS_PLUGIN_NAME("Silverlight L-Hold");
WUPS_PLUGIN_DESCRIPTION("UDP log isolation build");
WUPS_PLUGIN_VERSION("0.1.0");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_LICENSE("GPL");

namespace {
constexpr uint64_t kSplatoonJpnTitleId = 0x0005000010162b00ULL;
bool sUdpReady = false;
bool sLoggedTitle = false;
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
    WHBLogPrintf("[silverlight_lhold] ON_APPLICATION_START title=0x%016llx match=%d",
                 static_cast<unsigned long long>(titleId),
                 (titleId == kSplatoonJpnTitleId) ? 1 : 0);
    sLoggedTitle = true;
}

ON_APPLICATION_ENDS() {
    WHBLogPrintf("[silverlight_lhold] ON_APPLICATION_ENDS");
    sLoggedTitle = false;
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    if (!sLoggedTitle) {
        sLoggedTitle = true;
        WHBLogPrintf("[silverlight_lhold] VPADRead first hit title=0x%016llx",
                     static_cast<unsigned long long>(OSGetTitleID()));
    }
    return ret;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
