#include <stdint.h>
#include <stdbool.h>
#include <wups.h>
#include <vpad/input.h>
#include <coreinit/debug.h>
#include <notifications/notifications.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_DESCRIPTION("Hook detection and L-hold test with NotificationModule");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_AUTHOR("Silverlight");
WUPS_PLUGIN_LICENSE("MIT");

// プラグインはアプリを切り替えても常駐するので、状態は ON_APPLICATION_START でリセットする
static bool s_loggedRead   = false;
static bool s_prevLHeld    = false;
static bool s_notifReady   = false;

ON_APPLICATION_START() {
    s_loggedRead = false;
    s_prevLHeld  = false;

    NotificationModuleStatus st = NotificationModule_InitLibrary();
    s_notifReady = (st == NOTIFICATION_MODULE_RESULT_SUCCESS);
    if (!s_notifReady) {
        OSReport("[Silverlight] NotificationModule init failed: %s\n",
                 NotificationModule_GetStatusStr(st));
    } else {
        NotificationModule_AddInfoNotification("Silverlight: APP_START");
    }
}

ON_APPLICATION_ENDS() {
    if (s_notifReady) {
        NotificationModule_DeInitLibrary();
        s_notifReady = false;
    }
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers,
              uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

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
            // pattern は必ず 15 バイト、length は「ビット数」（最大 120）
            static const uint8_t rumblePattern[15] = {
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
            VPADControlMotor(chan, rumblePattern, 120);
            if (s_notifReady) {
                NotificationModule_AddInfoNotification("Silverlight: L pressed");
            }
        }
        s_prevLHeld = lHeld;
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
