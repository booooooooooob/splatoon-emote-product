#include "coords_reader.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <coreinit/fastmutex.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <whb/log.h>
#include <whb/log_udp.h>
#include <wups.h>

WUPS_PLUGIN_NAME("Silverlight L-Hold");
WUPS_PLUGIN_DESCRIPTION("Splatoon JPN CoordsReader telemetry build");
WUPS_PLUGIN_VERSION("0.1.7");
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
std::atomic<uint32_t> sVpadCalls{0};
std::atomic<uint32_t> sCoordOkCount{0};
std::atomic<uint32_t> sCoordFailCount{0};

uint64_t sLastTitleId = 0;
bool sLastCoordsValid = false;
splatoon_wups::CoordsReader sCoordsReader;

uint64_t ExchangeLastTitleId(uint64_t newTitleId) {
    OSFastMutex_Lock(&sStateMutex);
    const uint64_t prev = sLastTitleId;
    sLastTitleId = newTitleId;
    OSFastMutex_Unlock(&sStateMutex);
    return prev;
}

void ResetCoordsStateLocked() {
    sCoordsReader.ResetCache();
    sLastCoordsValid = false;
    sCoordOkCount.store(0, std::memory_order_release);
    sCoordFailCount.store(0, std::memory_order_release);
}

int32_t TitleMonitorEntry(int32_t argc, void *argv) {
    (void)argc;
    (void)argv;

    uint32_t ticks = 0;
    while (sMonitorRunning.load(std::memory_order_acquire)) {
        const uint64_t titleId = OSGetTitleID();
        const uint64_t prevTitleId = ExchangeLastTitleId(titleId);

        if (titleId != prevTitleId) {
            sVpadCalls.store(0, std::memory_order_release);
            WHBLogPrintf("[silverlight_lhold] MON_TITLE 0x%016llx->0x%016llx match=%d",
                         static_cast<unsigned long long>(prevTitleId),
                         static_cast<unsigned long long>(titleId),
                         (titleId == kSplatoonJpnTitleId) ? 1 : 0);
        }

        if ((ticks % 5U) == 0U) {
            WHBLogPrintf("[silverlight_lhold] MON_ALIVE tick=%u title=0x%016llx match=%d vpad=%u ok=%u fail=%u",
                         ticks,
                         static_cast<unsigned long long>(titleId),
                         (titleId == kSplatoonJpnTitleId) ? 1 : 0,
                         sVpadCalls.load(std::memory_order_acquire),
                         sCoordOkCount.load(std::memory_order_acquire),
                         sCoordFailCount.load(std::memory_order_acquire));
        }

        ++ticks;
        for (int i = 0; i < 10 && sMonitorRunning.load(std::memory_order_acquire); ++i) {
            OSSleepTicks(OSMillisecondsToTicks(100));
        }
    }
    return 0;
}

void SampleCoordsIfSplatoon(uint64_t titleId, uint32_t callIndex) {
    if (titleId != kSplatoonJpnTitleId) {
        return;
    }

    splatoon_wups::Vec3 coords{};
    splatoon_wups::CoordsReader::DebugSnapshot snap{};

    OSFastMutex_Lock(&sStateMutex);
    const bool ok = sCoordsReader.ReadCoords(coords, &snap);
    const bool validityChanged = (ok != sLastCoordsValid);
    sLastCoordsValid = ok;
    OSFastMutex_Unlock(&sStateMutex);

    if (ok) {
        sCoordOkCount.fetch_add(1, std::memory_order_acq_rel);
    } else {
        sCoordFailCount.fetch_add(1, std::memory_order_acq_rel);
    }

    const bool shouldLog = validityChanged || (callIndex < 3U) || ((callIndex % 600U) == 0U);
    if (shouldLog) {
        WHBLogPrintf("[silverlight_lhold] COORD ok=%d cached=%d base=0x%08x cand=0x%08x owner=0x%08x xyz=(%.2f,%.2f,%.2f)",
                     ok ? 1 : 0,
                     snap.usedCached ? 1 : 0,
                     static_cast<unsigned int>(snap.basePtr),
                     static_cast<unsigned int>(snap.candidate),
                     static_cast<unsigned int>(snap.owner),
                     static_cast<double>(coords.x),
                     static_cast<double>(coords.y),
                     static_cast<double>(coords.z));
    }
}
} // namespace

INITIALIZE_PLUGIN() {
    OSFastMutex_Init(&sStateMutex, nullptr);
    const bool udpOk = WHBLogUdpInit();
    sUdpReady.store(udpOk, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] INIT udp=%d", udpOk ? 1 : 0);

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
    sMonitorRunning.store(false, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] DEINIT");
}

ON_APPLICATION_START() {
    const uint64_t titleId = OSGetTitleID();
    OSFastMutex_Lock(&sStateMutex);
    sLastTitleId = titleId;
    ResetCoordsStateLocked();
    OSFastMutex_Unlock(&sStateMutex);
    sVpadCalls.store(0, std::memory_order_release);

    WHBLogPrintf("[silverlight_lhold] APP_START title=0x%016llx match=%d",
                 static_cast<unsigned long long>(titleId),
                 (titleId == kSplatoonJpnTitleId) ? 1 : 0);
}

ON_APPLICATION_ENDS() {
    OSFastMutex_Lock(&sStateMutex);
    const uint64_t prev = sLastTitleId;
    sLastTitleId = 0;
    ResetCoordsStateLocked();
    OSFastMutex_Unlock(&sStateMutex);
    sVpadCalls.store(0, std::memory_order_release);

    WHBLogPrintf("[silverlight_lhold] APP_ENDS prev=0x%016llx",
                 static_cast<unsigned long long>(prev));
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    const uint32_t callIndex = sVpadCalls.fetch_add(1, std::memory_order_acq_rel);
    const uint64_t titleId = OSGetTitleID();

    if (callIndex < 3U || (callIndex % 600U) == 0U) {
        WHBLogPrintf("[silverlight_lhold] VPAD calls=%u ret=%d title=0x%016llx",
                     callIndex,
                     ret,
                     static_cast<unsigned long long>(titleId));
    }

    SampleCoordsIfSplatoon(titleId, callIndex);
    return ret;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
