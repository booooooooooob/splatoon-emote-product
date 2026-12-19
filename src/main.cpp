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
WUPS_PLUGIN_DESCRIPTION("UDP thread title monitor isolation build");
WUPS_PLUGIN_VERSION("0.1.4");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_LICENSE("GPL");

namespace {
constexpr uint64_t kSplatoonJpnTitleId = 0x0005000010162b00ULL;
constexpr uint32_t kMonitorStackSize = 16U * 1024U;

alignas(8) uint8_t sMonitorStack[kMonitorStackSize];
OSThread sMonitorThread;
OSFastMutex sTitleMutex;
std::atomic<bool> sMonitorRunning{false};
std::atomic<bool> sMonitorJoined{true};
std::atomic<bool> sUdpReady{false};
uint64_t sLastTitleId = 0;
std::atomic<uint32_t> sVpadCalls{0};

uint64_t ExchangeLastTitleId(uint64_t newTitleId) {
    OSFastMutex_Lock(&sTitleMutex);
    const uint64_t prev = sLastTitleId;
    sLastTitleId = newTitleId;
    OSFastMutex_Unlock(&sTitleMutex);
    return prev;
}

void StoreLastTitleId(uint64_t newTitleId) {
    OSFastMutex_Lock(&sTitleMutex);
    sLastTitleId = newTitleId;
    OSFastMutex_Unlock(&sTitleMutex);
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
            WHBLogPrintf("[silverlight_lhold] MONITOR_TITLE_CHANGED prev=0x%016llx curr=0x%016llx match=%d",
                         static_cast<unsigned long long>(prevTitleId),
                         static_cast<unsigned long long>(titleId),
                         (titleId == kSplatoonJpnTitleId) ? 1 : 0);
        }

        if ((ticks % 5U) == 0U) {
            WHBLogPrintf("[silverlight_lhold] MONITOR_ALIVE tick=%u title=0x%016llx match=%d vpad_calls=%u",
                         ticks,
                         static_cast<unsigned long long>(titleId),
                         (titleId == kSplatoonJpnTitleId) ? 1 : 0,
                         sVpadCalls.load(std::memory_order_acquire));
        }

        ++ticks;
        for (int i = 0; i < 10 && sMonitorRunning.load(std::memory_order_acquire); ++i) {
            OSSleepTicks(OSMillisecondsToTicks(100));
        }
    }

    return 0;
}

void StartMonitorThread() {
    if (sMonitorRunning.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    sMonitorJoined.store(false, std::memory_order_release);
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

    if (!created) {
        sMonitorRunning.store(false, std::memory_order_release);
        sMonitorJoined.store(true, std::memory_order_release);
        WHBLogPrintf("[silverlight_lhold] MONITOR_CREATE_FAILED");
        return;
    }

    OSSetThreadName(&sMonitorThread, "silverlight_mon");
    OSResumeThread(&sMonitorThread);
    WHBLogPrintf("[silverlight_lhold] MONITOR_STARTED");
}

void StopMonitorThread() {
    if (!sMonitorRunning.exchange(false, std::memory_order_acq_rel)) {
        return;
    }
    if (!sMonitorJoined.load(std::memory_order_acquire)) {
        int32_t threadRet = 0;
        OSJoinThread(&sMonitorThread, &threadRet);
        sMonitorJoined.store(true, std::memory_order_release);
        WHBLogPrintf("[silverlight_lhold] MONITOR_STOPPED ret=%d", threadRet);
    }
}
} // namespace

INITIALIZE_PLUGIN() {
    OSFastMutex_Init(&sTitleMutex, nullptr);
    const bool udpOk = WHBLogUdpInit();
    sUdpReady.store(udpOk, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] INITIALIZE_PLUGIN udp=%d", udpOk ? 1 : 0);
    StartMonitorThread();
}

DEINITIALIZE_PLUGIN() {
    WHBLogPrintf("[silverlight_lhold] DEINITIALIZE_PLUGIN");
    StopMonitorThread();
    if (sUdpReady.exchange(false, std::memory_order_acq_rel)) {
        WHBLogUdpDeinit();
    }
}

ON_APPLICATION_START() {
    const uint64_t titleId = OSGetTitleID();
    StoreLastTitleId(titleId);
    sVpadCalls.store(0, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] ON_APPLICATION_START title=0x%016llx match=%d",
                 static_cast<unsigned long long>(titleId),
                 (titleId == kSplatoonJpnTitleId) ? 1 : 0);
}

ON_APPLICATION_ENDS() {
    const uint64_t prev = ExchangeLastTitleId(0);
    sVpadCalls.store(0, std::memory_order_release);
    WHBLogPrintf("[silverlight_lhold] ON_APPLICATION_ENDS prev=0x%016llx",
                 static_cast<unsigned long long>(prev));
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    const uint64_t titleId = OSGetTitleID();
    const uint32_t callIndex = sVpadCalls.fetch_add(1, std::memory_order_acq_rel);

    const uint64_t prevTitleId = ExchangeLastTitleId(titleId);
    if (titleId != prevTitleId) {
        WHBLogPrintf("[silverlight_lhold] TITLE_CHANGED(VPAD) title=0x%016llx match=%d ret=%d",
                     static_cast<unsigned long long>(titleId),
                     (titleId == kSplatoonJpnTitleId) ? 1 : 0,
                     ret);
    }

    if (callIndex < 5U || (callIndex % 600U) == 0U || ret <= 0) {
        WHBLogPrintf("[silverlight_lhold] VPADRead chan=%d ret=%d err=%d calls=%u title=0x%016llx",
                     chan,
                     ret,
                     (error != nullptr) ? *error : -999,
                     callIndex,
                     static_cast<unsigned long long>(titleId));
    }
    return ret;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
