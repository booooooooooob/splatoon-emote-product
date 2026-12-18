#include <cstdint>
#include <wups.h>
#include <vpad/input.h>
#include <coreinit/debug.h>
#include <notifications/notifications.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_DESCRIPTION("Hook detection and L-hold test with NotificationModule");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_AUTHOR("Silverlight");
WUPS_PLUGIN_LICENSE("MIT");

static bool s_loggedRead = false;
static bool s_prevLHeld  = false;

ON_APPLICATION_START() {
    s_prevLHeld = false;
    NotificationModuleResult res = NotificationModule_InitLibrary();
    if (res != NOTIFICATION_MODULE_RESULT_SUCCESS) {
        OSReport("[Silverlight] NotificationModule init failed: %d\n", res);
    } else {
        NotificationModule_AddInfoNotification("Silverlight: APP_START");
    }
}

ON_APPLICATION_ENDS() {
    NotificationModule_DeInitLibrary();
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers,
              uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (res > 0 && buffers != nullptr) {
        if (!s_loggedRead) {
            s_loggedRead = true;
            NotificationModule_AddInfoNotification("Silverlight: VPADRead OK");
        }

        bool lHeld = (buffers[0].hold & VPAD_BUTTON_L) != 0;
        if (lHeld && !s_prevLHeld) {
            static const uint8_t rumblePattern[] = { 0xFF, 0xFF, 0x00 };
            VPADControlMotor(chan, rumblePattern, sizeof(rumblePattern));
            NotificationModule_AddInfoNotification("Silverlight: L pressed");
        }
        s_prevLHeld = lHeld;
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
