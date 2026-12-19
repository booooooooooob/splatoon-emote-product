#include "coords_reader.hpp"

#include <atomic>
#include <cstdio>
#include <cstdint>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <notifications/notifications.h>
#include <vpad/input.h>
#include <whb/log.h>
#include <whb/log_udp.h>
#include <wups.h>

WUPS_PLUGIN_NAME("Silverlight L-Hold");
WUPS_PLUGIN_DESCRIPTION("Splatoon JPN CoordsReader probe via VPADRead + Notifications");
WUPS_PLUGIN_VERSION("0.1.14");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_LICENSE("GPL");

namespace {
constexpr uint64_t kSplatoonJpnTitleId = 0x0005000010162b00ULL;

std::atomic<bool> sUdpReady{false};
std::atomic<bool> sNotifyReady{false};
std::atomic<uint32_t> sVpadCalls{0};
std::atomic<uint32_t> sVpadSplatoonCalls{0};
std::atomic<uint32_t> sLPressedCount{0};
std::atomic<uint32_t> sCoordOkCount{0};
std::atomic<uint32_t> sCoordFailCount{0};

uint32_t sPrevVpadHold = 0;
OSTime sLastNotifyTime = 0;
OSTime sLastPeriodicProbeTime = 0;
bool sHasLastCoordState = false;
bool sLastCoordOk = false;
splatoon_wups::ResolveFailStage sLastFailStage = splatoon_wups::ResolveFailStage::None;
splatoon_wups::DebugSnapshot sLastSnap{};
splatoon_wups::Vec3 sLastCoords{};
splatoon_wups::CoordsReader sCoordsReader;

void ResetCoordState() {
    sCoordsReader.ResetCache();
    sHasLastCoordState = false;
    sLastCoordOk = false;
    sLastFailStage = splatoon_wups::ResolveFailStage::None;
    sLastSnap = splatoon_wups::DebugSnapshot{};
    sLastCoords = splatoon_wups::Vec3{};
    sPrevVpadHold = 0;
    sLastNotifyTime = 0;
    sLastPeriodicProbeTime = 0;
    sVpadCalls.store(0, std::memory_order_release);
    sVpadSplatoonCalls.store(0, std::memory_order_release);
    sLPressedCount.store(0, std::memory_order_release);
    sCoordOkCount.store(0, std::memory_order_release);
    sCoordFailCount.store(0, std::memory_order_release);
}

void EnsureUdpInitialized() {
    if (!sUdpReady.load(std::memory_order_acquire)) {
        const bool ok = WHBLogUdpInit();
        sUdpReady.store(ok, std::memory_order_release);
        if (ok) {
            WHBLogPrintf("[silverlight_lhold] UDP_INIT ok=1");
        }
    }
}

void EnsureNotificationsInitialized() {
    if (!sNotifyReady.load(std::memory_order_acquire)) {
        const NotificationModuleStatus st = NotificationModule_InitLibrary();
        const bool ok = (st == NOTIFICATION_MODULE_RESULT_SUCCESS);
        sNotifyReady.store(ok, std::memory_order_release);
        WHBLogPrintf("[silverlight_lhold] NOTIF_INIT ok=%d status=%d", ok ? 1 : 0, static_cast<int>(st));
    }
}

void ProbeAndLog(const char *tag, bool forceLog) {
    splatoon_wups::Vec3 coords{};
    splatoon_wups::DebugSnapshot snap{};
    const bool ok = sCoordsReader.ReadCoords(coords, &snap);

    const bool changed = !sHasLastCoordState || (ok != sLastCoordOk) || (snap.failStage != sLastFailStage);
    sHasLastCoordState = true;
    sLastCoordOk = ok;
    sLastFailStage = snap.failStage;
    sLastSnap = snap;
    sLastCoords = coords;

    if (ok) {
        sCoordOkCount.fetch_add(1, std::memory_order_acq_rel);
    } else {
        sCoordFailCount.fetch_add(1, std::memory_order_acq_rel);
    }

    if (forceLog || changed) {
        WHBLogPrintf(
            "[silverlight_lhold] COORD %s ok=%d stage=%u base=0x%08x cand=0x%08x owner=0x%08x xyz=(%.2f,%.2f,%.2f)",
            tag,
            ok ? 1 : 0,
            static_cast<unsigned int>(snap.failStage),
            static_cast<unsigned int>(snap.basePtr),
            static_cast<unsigned int>(snap.candidate),
            static_cast<unsigned int>(snap.owner),
            static_cast<double>(coords.x),
            static_cast<double>(coords.y),
            static_cast<double>(coords.z));
    }
}

void NotifyLButton(uint64_t titleId) {
    EnsureUdpInitialized();
    EnsureNotificationsInitialized();
    ProbeAndLog("l_press", true);

    const uint32_t lCount = sLPressedCount.fetch_add(1, std::memory_order_acq_rel) + 1U;
    const uint32_t titleLow = static_cast<uint32_t>(titleId & 0xFFFFFFFFULL);
    const int match = (titleId == kSplatoonJpnTitleId) ? 1 : 0;

    char msg[160];
    std::snprintf(
        msg,
        sizeof(msg),
        "L#%u m=%d t=%08x ok=%d st=%u b=%08x o=%08x (%.1f,%.1f,%.1f)",
        lCount,
        match,
        static_cast<unsigned int>(titleLow),
        sLastCoordOk ? 1 : 0,
        static_cast<unsigned int>(sLastSnap.failStage),
        static_cast<unsigned int>(sLastSnap.basePtr),
        static_cast<unsigned int>(sLastSnap.owner),
        static_cast<double>(sLastCoords.x),
        static_cast<double>(sLastCoords.y),
        static_cast<double>(sLastCoords.z));

    WHBLogPrintf("[silverlight_lhold] NOTIFY_TRY %s", msg);
    if (sNotifyReady.load(std::memory_order_acquire)) {
        const NotificationModuleStatus st = NotificationModule_AddInfoNotification(msg);
        WHBLogPrintf("[silverlight_lhold] NOTIFY_RET status=%d", static_cast<int>(st));
    }
}
} // namespace

INITIALIZE_PLUGIN() {
    EnsureUdpInitialized();
    EnsureNotificationsInitialized();
    WHBLogPrintf("[silverlight_lhold] INIT v0.1.14 udp=%d notif=%d",
                 sUdpReady.load() ? 1 : 0,
                 sNotifyReady.load() ? 1 : 0);
}

DEINITIALIZE_PLUGIN() {
    WHBLogPrintf("[silverlight_lhold] DEINIT vpad=%u splat=%u l=%u ok=%u fail=%u stage=%u",
                 sVpadCalls.load(),
                 sVpadSplatoonCalls.load(),
                 sLPressedCount.load(),
                 sCoordOkCount.load(),
                 sCoordFailCount.load(),
                 static_cast<unsigned int>(sLastFailStage));
    if (sNotifyReady.exchange(false, std::memory_order_acq_rel)) {
        NotificationModule_DeinitLibrary();
    }
    if (sUdpReady.exchange(false, std::memory_order_acq_rel)) {
        WHBLogUdpDeinit();
    }
}

ON_APPLICATION_START() {
    const uint64_t titleId = OSGetTitleID();
    ResetCoordState();
    EnsureUdpInitialized();
    EnsureNotificationsInitialized();
    WHBLogPrintf("[silverlight_lhold] APP_START title=0x%016llx match=%d",
                 static_cast<unsigned long long>(titleId),
                 (titleId == kSplatoonJpnTitleId) ? 1 : 0);
}

ON_APPLICATION_ENDS() {
    WHBLogPrintf("[silverlight_lhold] APP_ENDS vpad=%u splat=%u l=%u ok=%u fail=%u stage=%u",
                 sVpadCalls.load(),
                 sVpadSplatoonCalls.load(),
                 sLPressedCount.load(),
                 sCoordOkCount.load(),
                 sCoordFailCount.load(),
                 static_cast<unsigned int>(sLastFailStage));
    ResetCoordState();
    if (sNotifyReady.exchange(false, std::memory_order_acq_rel)) {
        NotificationModule_DeinitLibrary();
    }
    if (sUdpReady.exchange(false, std::memory_order_acq_rel)) {
        WHBLogUdpDeinit();
    }
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    const uint64_t titleId = OSGetTitleID();
    const bool isSplatoon = (titleId == kSplatoonJpnTitleId);

    const uint32_t callIndex = sVpadCalls.fetch_add(1, std::memory_order_acq_rel);
    const uint32_t splatIndex = isSplatoon
        ? sVpadSplatoonCalls.fetch_add(1, std::memory_order_acq_rel)
        : 0U;

    if (ret > 0 && buffers != nullptr) {
        const auto *statuses = static_cast<const VPADStatus *>(buffers);
        const uint32_t hold = statuses[0].hold;
        const bool lEdge = ((hold & VPAD_BUTTON_L) != 0U) && ((sPrevVpadHold & VPAD_BUTTON_L) == 0U);
        sPrevVpadHold = hold;

        if (lEdge) {
            const OSTime now = OSGetSystemTime();
            if (sLastNotifyTime == 0 || (now - sLastNotifyTime) >= OSMillisecondsToTicks(1500)) {
                sLastNotifyTime = now;
                NotifyLButton(titleId);
            }
        }
    }

    if (isSplatoon) {
        const OSTime now = OSGetSystemTime();
        if (sLastPeriodicProbeTime == 0 || (now - sLastPeriodicProbeTime) >= OSMillisecondsToTicks(10000)) {
            sLastPeriodicProbeTime = now;
            EnsureUdpInitialized();
            ProbeAndLog("periodic", true);
        }
    }

    if (callIndex < 3U || (callIndex % 600U) == 0U || (isSplatoon && splatIndex < 3U)) {
        WHBLogPrintf("[silverlight_lhold] VPAD calls=%u splat=%u ret=%d title=0x%016llx",
                     callIndex,
                     splatIndex,
                     ret,
                     static_cast<unsigned long long>(titleId));
    }
    return ret;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
