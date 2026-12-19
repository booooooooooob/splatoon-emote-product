#include "coords_reader.hpp"

#include <atomic>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <coreinit/fastmutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <vpad/input.h>
#include <whb/log.h>
#include <whb/log_udp.h>
#include <wups.h>
#include <wups/config.h>
#include <wups/config_api.h>

#if defined(__has_include)
#  if __has_include(<notifications/notification_module.h>)
#    include <notifications/notification_module.h>
#    define SILVERLIGHT_HAS_NOTIFICATIONS_HEADER 1
#  else
#    define SILVERLIGHT_HAS_NOTIFICATIONS_HEADER 0
#  endif
#else
#  define SILVERLIGHT_HAS_NOTIFICATIONS_HEADER 0
#endif

WUPS_PLUGIN_NAME("Silverlight L-Hold");
WUPS_PLUGIN_DESCRIPTION("Splatoon JPN CoordsReader failStage probe with L-button notification");
WUPS_PLUGIN_VERSION("0.1.13");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_LICENSE("GPL");

namespace {
constexpr uint64_t kSplatoonJpnTitleId = 0x0005000010162b00ULL;
constexpr uint32_t kMonitorStackSize = 16U * 1024U;

alignas(8) uint8_t sMonitorStack[kMonitorStackSize];
OSThread sMonitorThread;
OSFastMutex sStateMutex;

std::atomic<bool> sMonitorRunning{false};
std::atomic<bool> sMonitorStartedOnce{false};
std::atomic<bool> sUdpReady{false};
std::atomic<bool> sNotifyReady{false};
std::atomic<uint32_t> sVpadCalls{0};
std::atomic<uint32_t> sVpadSplatoonCalls{0};
std::atomic<uint32_t> sLPressedCount{0};
std::atomic<uint32_t> sCoordOkCount{0};
std::atomic<uint32_t> sCoordFailCount{0};

uint64_t sLastTitleId = 0;
uint64_t sMonLastTitleId = 0;
uint32_t sMonTicks = 0;
uint32_t sPrevVpadHold = 0;
OSTime sLastNotifyTime = 0;
bool sHasLastCoordState = false;
bool sLastCoordOk = false;
splatoon_wups::ResolveFailStage sLastFailStage = splatoon_wups::ResolveFailStage::None;
splatoon_wups::DebugSnapshot sLastSnap{};
splatoon_wups::Vec3 sLastCoords{};
splatoon_wups::CoordsReader sCoordsReader;

uint64_t ExchangeLastTitleId(uint64_t newTitleId) {
    OSFastMutex_Lock(&sStateMutex);
    const uint64_t prev = sLastTitleId;
    sLastTitleId = newTitleId;
    OSFastMutex_Unlock(&sStateMutex);
    return prev;
}

void ResetCoordProbeStateLocked() {
    sCoordsReader.ResetCache();
    sHasLastCoordState = false;
    sLastCoordOk = false;
    sLastFailStage = splatoon_wups::ResolveFailStage::None;
    sLastSnap = splatoon_wups::DebugSnapshot{};
    sLastCoords = splatoon_wups::Vec3{};
    sCoordOkCount.store(0, std::memory_order_release);
    sCoordFailCount.store(0, std::memory_order_release);
}

void InitNotificationsIfAvailable() {
#if SILVERLIGHT_HAS_NOTIFICATIONS_HEADER
    const NotificationModuleStatus status = NotificationModule_InitLibrary();
    const bool ok = (status == NOTIFICATION_MODULE_RESULT_SUCCESS);
    sNotifyReady.store(ok, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] NOTIF_INIT ok=%d status=%d",
                 ok ? 1 : 0,
                 static_cast<int>(status));
#else
    sNotifyReady.store(false, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] NOTIF_INIT skipped (header not found)");
#endif
}

void SendScreenNotification(const char *msg) {
    if (msg == nullptr) {
        return;
    }
    WHBLogPrintf("[silverlight_lhold] NOTIFY_TRY %s", msg);
#if SILVERLIGHT_HAS_NOTIFICATIONS_HEADER
    if (!sNotifyReady.load(std::memory_order_acquire)) {
        WHBLogPrintf("[silverlight_lhold] NOTIFY_SKIP not_ready");
        return;
    }
    const NotificationModuleStatus st = NotificationModule_AddInfoNotification(msg);
    WHBLogPrintf("[silverlight_lhold] NOTIFY_RET status=%d", static_cast<int>(st));
#else
    WHBLogPrintf("[silverlight_lhold] NOTIFY_SKIP no_header");
#endif
}

void LogSummary(const char *reason) {
    uint32_t monTicks = 0;
    uint64_t monLastTitle = 0;
    uint64_t trackedTitle = 0;
    bool lastOk = false;
    splatoon_wups::DebugSnapshot snap{};
    splatoon_wups::Vec3 coords{};

    OSFastMutex_Lock(&sStateMutex);
    monTicks = sMonTicks;
    monLastTitle = sMonLastTitleId;
    trackedTitle = sLastTitleId;
    lastOk = sLastCoordOk;
    snap = sLastSnap;
    coords = sLastCoords;
    OSFastMutex_Unlock(&sStateMutex);

    WHBLogPrintf(
        "[silverlight_lhold] SUMMARY reason=%s mon_ticks=%u mon_title=0x%016llx "
        "tracked_title=0x%016llx vpad=%u splat=%u l_press=%u ok=%u fail=%u last_ok=%d "
        "stage=%u base=0x%08x cand=0x%08x owner=0x%08x xyz=(%.2f,%.2f,%.2f)",
        reason ? reason : "unknown",
        monTicks,
        static_cast<unsigned long long>(monLastTitle),
        static_cast<unsigned long long>(trackedTitle),
        sVpadCalls.load(std::memory_order_acquire),
        sVpadSplatoonCalls.load(std::memory_order_acquire),
        sLPressedCount.load(std::memory_order_acquire),
        sCoordOkCount.load(std::memory_order_acquire),
        sCoordFailCount.load(std::memory_order_acquire),
        lastOk ? 1 : 0,
        static_cast<unsigned int>(snap.failStage),
        static_cast<unsigned int>(snap.basePtr),
        static_cast<unsigned int>(snap.candidate),
        static_cast<unsigned int>(snap.owner),
        static_cast<double>(coords.x),
        static_cast<double>(coords.y),
        static_cast<double>(coords.z));
}

void ProbeCoords(const char *source, uint32_t ticks, bool titleChanged) {
    splatoon_wups::Vec3 coords{};
    splatoon_wups::DebugSnapshot snap{};

    OSFastMutex_Lock(&sStateMutex);
    const bool ok = sCoordsReader.ReadCoords(coords, &snap);
    const bool stateChanged =
        !sHasLastCoordState || (ok != sLastCoordOk) || (snap.failStage != sLastFailStage);
    sHasLastCoordState = true;
    sLastCoordOk = ok;
    sLastFailStage = snap.failStage;
    sLastSnap = snap;
    sLastCoords = coords;
    OSFastMutex_Unlock(&sStateMutex);

    if (ok) {
        sCoordOkCount.fetch_add(1, std::memory_order_acq_rel);
    } else {
        sCoordFailCount.fetch_add(1, std::memory_order_acq_rel);
    }

    if (titleChanged || stateChanged || (ticks % 5U) == 0U) {
        WHBLogPrintf(
            "[silverlight_lhold] COORD src=%s tick=%u ok=%d stage=%u cached=%d "
            "base=0x%08x cand=0x%08x owner=0x%08x xyz=(%.2f,%.2f,%.2f)",
            source,
            ticks,
            ok ? 1 : 0,
            static_cast<unsigned int>(snap.failStage),
            snap.usedCached ? 1 : 0,
            static_cast<unsigned int>(snap.basePtr),
            static_cast<unsigned int>(snap.candidate),
            static_cast<unsigned int>(snap.owner),
            static_cast<double>(coords.x),
            static_cast<double>(coords.y),
            static_cast<double>(coords.z));
    }
}

void MaybeNotifyOnLButton(const VPADStatus *status, int32_t ret, uint64_t currentTitleId) {
    if (ret <= 0 || status == nullptr) {
        return;
    }

    const uint32_t hold = status->hold;
    const bool lPressedEdge =
        ((hold & VPAD_BUTTON_L) != 0U) && ((sPrevVpadHold & VPAD_BUTTON_L) == 0U);
    sPrevVpadHold = hold;

    if (!lPressedEdge) {
        return;
    }

    const uint32_t lCount = sLPressedCount.fetch_add(1, std::memory_order_acq_rel) + 1U;

    const OSTime now = OSGetSystemTime();
    if (sLastNotifyTime != 0 && (now - sLastNotifyTime) < OSMillisecondsToTicks(1500)) {
        return;
    }
    sLastNotifyTime = now;

    uint32_t monTicks = 0;
    uint64_t monTitle = 0;
    bool lastOk = false;
    splatoon_wups::DebugSnapshot snap{};
    splatoon_wups::Vec3 coords{};

    OSFastMutex_Lock(&sStateMutex);
    monTicks = sMonTicks;
    monTitle = sMonLastTitleId;
    lastOk = sLastCoordOk;
    snap = sLastSnap;
    coords = sLastCoords;
    OSFastMutex_Unlock(&sStateMutex);

    const uint32_t titleLow = static_cast<uint32_t>(currentTitleId & 0xFFFFFFFFULL);
    const uint32_t monLow = static_cast<uint32_t>(monTitle & 0xFFFFFFFFULL);
    const int match = (currentTitleId == kSplatoonJpnTitleId) ? 1 : 0;

    char buf[160];
    std::snprintf(
        buf,
        sizeof(buf),
        "L#%u m=%d t=%08x mt=%08x tick=%u ok=%d st=%u b=%08x o=%08x (%.1f,%.1f,%.1f)",
        lCount,
        match,
        static_cast<unsigned int>(titleLow),
        static_cast<unsigned int>(monLow),
        monTicks,
        lastOk ? 1 : 0,
        static_cast<unsigned int>(snap.failStage),
        static_cast<unsigned int>(snap.basePtr),
        static_cast<unsigned int>(snap.owner),
        static_cast<double>(coords.x),
        static_cast<double>(coords.y),
        static_cast<double>(coords.z));

    SendScreenNotification(buf);
}

int32_t TitleMonitorEntry(int32_t argc, void *argv) {
    (void)argc;
    (void)argv;

    uint32_t ticks = 0;
    while (sMonitorRunning.load(std::memory_order_acquire)) {
        const uint64_t titleId = OSGetTitleID();
        const uint64_t prevTitleId = ExchangeLastTitleId(titleId);
        const bool titleChanged = (titleId != prevTitleId);
        const bool isSplatoon = (titleId == kSplatoonJpnTitleId);

        OSFastMutex_Lock(&sStateMutex);
        sMonTicks = ticks;
        sMonLastTitleId = titleId;
        OSFastMutex_Unlock(&sStateMutex);

        if (titleChanged) {
            sVpadCalls.store(0, std::memory_order_release);
            sVpadSplatoonCalls.store(0, std::memory_order_release);
            if (isSplatoon) {
                OSFastMutex_Lock(&sStateMutex);
                ResetCoordProbeStateLocked();
                sMonTicks = ticks;
                sMonLastTitleId = titleId;
                OSFastMutex_Unlock(&sStateMutex);
            }
            WHBLogPrintf("[silverlight_lhold] MON_TITLE 0x%016llx->0x%016llx match=%d",
                         static_cast<unsigned long long>(prevTitleId),
                         static_cast<unsigned long long>(titleId),
                         isSplatoon ? 1 : 0);
        }

        if ((ticks % 5U) == 0U) {
            WHBLogPrintf("[silverlight_lhold] MON_ALIVE tick=%u title=0x%016llx match=%d "
                         "vpad=%u splat=%u l_press=%u ok=%u fail=%u",
                         ticks,
                         static_cast<unsigned long long>(titleId),
                         isSplatoon ? 1 : 0,
                         sVpadCalls.load(std::memory_order_acquire),
                         sVpadSplatoonCalls.load(std::memory_order_acquire),
                         sLPressedCount.load(std::memory_order_acquire),
                         sCoordOkCount.load(std::memory_order_acquire),
                         sCoordFailCount.load(std::memory_order_acquire));
        }

        if (isSplatoon) {
            ProbeCoords("mon", ticks, titleChanged);
        }

        ++ticks;
        for (int i = 0; i < 10 && sMonitorRunning.load(std::memory_order_acquire); ++i) {
            OSSleepTicks(OSMillisecondsToTicks(100));
        }
    }
    return 0;
}

WUPSConfigAPICallbackStatus ConfigMenuOpenedCallback(WUPSConfigCategoryHandle root) {
    (void)root;
    LogSummary("config_opened");
    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

void ConfigMenuClosedCallback() {
    LogSummary("config_closed");
}
} // namespace

INITIALIZE_PLUGIN() {
    OSFastMutex_Init(&sStateMutex, nullptr);
    const bool udpOk = WHBLogUdpInit();
    sUdpReady.store(udpOk, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] INIT udp=%d", udpOk ? 1 : 0);

    InitNotificationsIfAvailable();

    WUPSConfigAPIOptionsV1 configOptions{};
    configOptions.name = "Silverlight L-Hold";
    const WUPSConfigAPIStatus cfgStatus = WUPSConfigAPI_Init(
        configOptions,
        ConfigMenuOpenedCallback,
        ConfigMenuClosedCallback);
    WHBLogPrintf("[silverlight_lhold] CFG_INIT status=%d", static_cast<int>(cfgStatus));

    if (!sMonitorStartedOnce.exchange(true, std::memory_order_acq_rel)) {
        sMonitorRunning.store(true, std::memory_order_release);
        std::memset(&sMonitorThread, 0, sizeof(sMonitorThread));
        const BOOL created = OSCreateThread(
            &sMonitorThread,
            TitleMonitorEntry,
            0,
            nullptr,
            sMonitorStack + kMonitorStackSize,
            kMonitorStackSize,
            16,
            OS_THREAD_ATTRIB_AFFINITY_ANY);
        WHBLogPrintf("[silverlight_lhold] MON_CREATE=%d", created ? 1 : 0);
        if (created) {
            OSSetThreadName(&sMonitorThread, "sl_mon");
            OSResumeThread(&sMonitorThread);
        } else {
            sMonitorRunning.store(false, std::memory_order_release);
        }
    }
}

DEINITIALIZE_PLUGIN() {
    LogSummary("deinit");
    sMonitorRunning.store(false, std::memory_order_release);
    if (sMonitorStartedOnce.load(std::memory_order_acquire)) {
        int32_t exitCode = 0;
        OSJoinThread(&sMonitorThread, &exitCode);
    }
    WHBLogPrintf("[silverlight_lhold] DEINIT");
}

ON_APPLICATION_START() {
    const uint64_t titleId = OSGetTitleID();
    OSFastMutex_Lock(&sStateMutex);
    sLastTitleId = titleId;
    sMonLastTitleId = titleId;
    ResetCoordProbeStateLocked();
    sPrevVpadHold = 0;
    OSFastMutex_Unlock(&sStateMutex);
    sVpadCalls.store(0, std::memory_order_release);
    sVpadSplatoonCalls.store(0, std::memory_order_release);
    sLPressedCount.store(0, std::memory_order_release);

    WHBLogPrintf("[silverlight_lhold] APP_START title=0x%016llx match=%d",
                 static_cast<unsigned long long>(titleId),
                 (titleId == kSplatoonJpnTitleId) ? 1 : 0);
}

ON_APPLICATION_ENDS() {
    LogSummary("app_ends");
    OSFastMutex_Lock(&sStateMutex);
    const uint64_t prev = sLastTitleId;
    sLastTitleId = 0;
    ResetCoordProbeStateLocked();
    sPrevVpadHold = 0;
    OSFastMutex_Unlock(&sStateMutex);
    sVpadCalls.store(0, std::memory_order_release);
    sVpadSplatoonCalls.store(0, std::memory_order_release);
    sLPressedCount.store(0, std::memory_order_release);

    WHBLogPrintf("[silverlight_lhold] APP_ENDS prev=0x%016llx",
                 static_cast<unsigned long long>(prev));
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    const uint32_t callIndex = sVpadCalls.fetch_add(1, std::memory_order_acq_rel);
    const uint64_t titleId = OSGetTitleID();
    const bool isSplatoon = (titleId == kSplatoonJpnTitleId);
    const uint32_t splatIndex = isSplatoon
        ? sVpadSplatoonCalls.fetch_add(1, std::memory_order_acq_rel)
        : 0U;

    if (ret > 0 && buffers != nullptr) {
        const auto *statuses = static_cast<const VPADStatus *>(buffers);
        MaybeNotifyOnLButton(&statuses[0], ret, titleId);
    }

    if (callIndex < 3U || (callIndex % 600U) == 0U || (isSplatoon && splatIndex < 3U)) {
        WHBLogPrintf("[silverlight_lhold] VPAD calls=%u splat=%u ret=%d title=0x%016llx",
                     callIndex,
                     splatIndex,
                     ret,
                     static_cast<unsigned long long>(titleId));
    }
    if (isSplatoon && (splatIndex == 0U || (splatIndex % 600U) == 0U)) {
        ProbeCoords("vpad", splatIndex, false);
    }
    return ret;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
