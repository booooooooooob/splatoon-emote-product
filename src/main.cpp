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
WUPS_PLUGIN_DESCRIPTION("Fast-path title transition UDP isolation");
WUPS_PLUGIN_VERSION("0.1.5");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_LICENSE("GPL");

namespace {
constexpr uint64_t kSplatoonJpnTitleId = 0x0005000010162b00ULL;
constexpr uint32_t kMonitorStackSize = 16U * 1024U;

alignas(8) uint8_t sMonitorStack[kMonitorStackSize];
OSThread sMonitorThread;
OSFastMutex sTitleMutex;
std::atomic<uint32_t> sGeneration{0};
std::atomic<bool> sUdpReady{false};
std::atomic<uint32_t> sVpadCalls{0};
uint64_t sLastTitleId = 0;

uint64_t ExchangeLastTitleId(uint64_t newTitleId) {
    OSFastMutex_Lock(&sTitleMutex);
    const uint64_t prev = sLastTitleId;
    sLastTitleId = newTitleId;
    OSFastMutex_Unlock(&sTitleMutex);
    return prev;
}

void ResetUdpForProcess() {
    if (sUdpReady.exchange(false, std::memory_order_acq_rel)) {
        WHBLogUdpDeinit();
    }
    const bool ok = WHBLogUdpInit();
    sUdpReady.store(ok, std::memory_order_release);
}

int32_t TitleMonitorEntry(int32_t argc, void *argv) {
    const uint32_t myGen = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(argv));
    (void)argc;

    uint32_t ticks = 0;
    while (sGeneration.load(std::memory_order_acquire) == myGen) {
        const uint64_t titleId = OSGetTitleID();
        const uint64_t prevTitleId = ExchangeLastTitleId(titleId);

        if (titleId != prevTitleId) {
            sVpadCalls.store(0, std::memory_order_release);
            WHBLogPrintf("[silverlight_lhold] g=%u MON_TITLE 0x%016llx->0x%016llx match=%d",
                         myGen,
                         static_cast<unsigned long long>(prevTitleId),
                         static_cast<unsigned long long>(titleId),
                         (titleId == kSplatoonJpnTitleId) ? 1 : 0);
        }

        if ((ticks % 5U) == 0U) {
            WHBLogPrintf("[silverlight_lhold] g=%u MON_ALIVE tick=%u title=0x%016llx match=%d vpad=%u",
                         myGen,
                         ticks,
                         static_cast<unsigned long long>(titleId),
                         (titleId == kSplatoonJpnTitleId) ? 1 : 0,
                         sVpadCalls.load(std::memory_order_acquire));
        }

        ++ticks;
        for (int i = 0; i < 10 && sGeneration.load(std::memory_order_acquire) == myGen; ++i) {
            OSSleepTicks(OSMillisecondsToTicks(100));
        }
    }
    return 0;
}

void SpawnMonitorForCurrentContext(const char *tag) {
    const uint32_t nextGen = sGeneration.fetch_add(1, std::memory_order_acq_rel) + 1U;
    ResetUdpForProcess();

    std::memset(&sMonitorThread, 0, sizeof(sMonitorThread));
    const BOOL created = OSCreateThread(
        &sMonitorThread,
        TitleMonitorEntry,
        0,
        reinterpret_cast<void *>(static_cast<uintptr_t>(nextGen)),
        sMonitorStack + kMonitorStackSize,
        kMonitorStackSize,
        16,
        OS_THREAD_ATTRIB_AFFINITY_ANY | OS_THREAD_ATTRIB_DETACHED);

    WHBLogPrintf("[silverlight_lhold] %s g=%u udp=%d created=%d title=0x%016llx",
                 tag,
                 nextGen,
                 sUdpReady.load(std::memory_order_acquire) ? 1 : 0,
                 created ? 1 : 0,
                 static_cast<unsigned long long>(OSGetTitleID()));

    if (created) {
        OSSetThreadName(&sMonitorThread, "sl_mon");
        OSResumeThread(&sMonitorThread);
    }
}
} // namespace

INITIALIZE_PLUGIN() {
    OSFastMutex_Init(&sTitleMutex, nullptr);
    SpawnMonitorForCurrentContext("INIT");
}

DEINITIALIZE_PLUGIN() {
    sGeneration.fetch_add(1, std::memory_order_acq_rel);
    if (sUdpReady.exchange(false, std::memory_order_acq_rel)) {
        WHBLogUdpDeinit();
    }
}

ON_APPLICATION_START() {
    const uint64_t titleId = OSGetTitleID();
    ExchangeLastTitleId(titleId);
    sVpadCalls.store(0, std::memory_order_release);
    SpawnMonitorForCurrentContext("APP_START");
}

ON_APPLICATION_ENDS() {
    sGeneration.fetch_add(1, std::memory_order_acq_rel);
    ExchangeLastTitleId(0);
}

DECL_FUNCTION(int32_t, VPADRead, int32_t chan, void *buffers, uint32_t count, int32_t *error) {
    const int32_t ret = real_VPADRead(chan, buffers, count, error);
    const uint32_t callIndex = sVpadCalls.fetch_add(1, std::memory_order_acq_rel);
    const uint64_t titleId = OSGetTitleID();

    if (callIndex < 3U || (callIndex % 600U) == 0U) {
        WHBLogPrintf("[silverlight_lhold] VPAD g=%u calls=%u ret=%d title=0x%016llx",
                     sGeneration.load(std::memory_order_acquire),
                     callIndex,
                     ret,
                     static_cast<unsigned long long>(titleId));
    }
    return ret;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
