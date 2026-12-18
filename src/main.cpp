#include <stdint.h>
#include <stdbool.h>
#include <wups.h>
#include <vpad/input.h>
#include <coreinit/debug.h>
#include <coreinit/title.h>
#include <notifications/notifications.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_DESCRIPTION("Splatoon JPN L-hold gyro assist test with NotificationModule");
WUPS_PLUGIN_VERSION("0.2");
WUPS_PLUGIN_AUTHOR("Silverlight");
WUPS_PLUGIN_LICENSE("MIT");

static constexpr uint64_t kSplatoonTitleIdJpn = 0x0005000010162b00ULL;

struct Vec3 {
    float x;
    float y;
    float z;
};

// プラグインはアプリを切り替えても常駐するため、状態は ON_APPLICATION_START でリセットする
static bool s_isTargetTitle = false;
static bool s_loggedRead    = false;
static bool s_prevLHeld     = false;
static bool s_notifReady    = false;

static bool IsSplatoonJpn() {
    return OSGetTitleID() == kSplatoonTitleIdJpn;
}

static bool ReadCoords(Vec3 &selfPos, Vec3 &targetPos) {
    // 特定済みの自機・ターゲット座標アドレスから安全に読み出す（未設定時は false）
    (void)selfPos;
    (void)targetPos;
    return false;
}

static float ClampFloat(float value, float minVal, float maxVal) {
    if (value < minVal) {
        return minVal;
    }
    if (value > maxVal) {
        return maxVal;
    }
    return value;
}

static void ApplyGyroAssist(VPADStatus &status, const Vec3 &selfPos, const Vec3 &targetPos) {
    const float dx = targetPos.x - selfPos.x;
    const float dy = targetPos.y - selfPos.y;
    const float dz = targetPos.z - selfPos.z;
    (void)dx;
    (void)dy;
    (void)dz;

    // 実機の vpad/input.h 定義とゲーム側の符号・感度に合わせて調整する
    // 例:
    // constexpr float kMaxYawAssist   = 0.15f;
    // constexpr float kMaxPitchAssist = 0.08f;
    // status.gyro.x += ClampFloat(yawAssist, -kMaxYawAssist, kMaxYawAssist);
    // status.gyro.y += ClampFloat(pitchAssist, -kMaxPitchAssist, kMaxPitchAssist);
    (void)status;
    (void)ClampFloat(0.0f, -1.0f, 1.0f);
}

ON_APPLICATION_START() {
    s_isTargetTitle = IsSplatoonJpn();
    s_loggedRead    = false;
    s_prevLHeld     = false;

    NotificationModuleStatus st = NotificationModule_InitLibrary();
    s_notifReady = (st == NOTIFICATION_MODULE_RESULT_SUCCESS);
    if (!s_notifReady) {
        OSReport("[Silverlight] NotificationModule init failed: %s\n",
                 NotificationModule_GetStatusStr(st));
    } else if (s_isTargetTitle) {
        NotificationModule_AddInfoNotification("Silverlight: Splatoon JPN detected");
    }
}

ON_APPLICATION_ENDS() {
    s_isTargetTitle = false;
    s_prevLHeld     = false;
    if (s_notifReady) {
        NotificationModule_DeInitLibrary();
        s_notifReady = false;
    }
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers,
              uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (!s_isTargetTitle) {
        return res;
    }

    if (res > 0 && buffers != nullptr && error != nullptr &&
        *error == VPAD_READ_SUCCESS) {
        if (!s_loggedRead) {
            s_loggedRead = true;
            if (s_notifReady) {
                NotificationModule_AddInfoNotification("Silverlight: VPADRead OK");
            }
        }

        bool lHeld = false;
        for (int32_t i = 0; i < res; i++) {
            if ((buffers[i].hold & VPAD_BUTTON_L) != 0) {
                lHeld = true;
                break;
            }
        }

        if (lHeld && !s_prevLHeld) {
            // pattern は 15 バイト、length はビット数（最大 120）
            static const uint8_t rumblePattern[15] = {
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
            VPADControlMotor(chan, rumblePattern, 120);
            if (s_notifReady) {
                NotificationModule_AddInfoNotification("Silverlight: L pressed");
            }
        }

        if (lHeld) {
            Vec3 selfPos{};
            Vec3 targetPos{};
            if (ReadCoords(selfPos, targetPos)) {
                for (int32_t i = 0; i < res; i++) {
                    ApplyGyroAssist(buffers[i], selfPos, targetPos);
                }
            }
        }

        s_prevLHeld = lHeld;
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
