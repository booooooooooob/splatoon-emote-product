#include <cstdint>
#include <wups.h>
#include <vpad/input.h>
#include <notifications/notifications.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_DESCRIPTION("Test hook detection via NotificationModule");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_AUTHOR("Silverlight");
WUPS_PLUGIN_LICENSE("MIT");

static bool s_notifiedStart = false;
static bool s_notifiedRead  = false;
static bool s_notifReady    = false;

static void EnsureNotificationInit() {
    if (!s_notifReady) {
        if (NotificationModule_InitLibrary() == NOTIFICATION_MODULE_RESULT_SUCCESS) {
            s_notifReady = true;
        }
    }
}

INITIALIZE_PLUGIN() {
    EnsureNotificationInit();
    return WUPSCONFIG_API_RESULT_SUCCESS;
}

DEINITIALIZE_PLUGIN() {
    return WUPSCONFIG_API_RESULT_SUCCESS;
}

ON_APPLICATION_START() {
    EnsureNotificationInit();
    if (!s_notifiedStart) {
        s_notifiedStart = true;
        NotificationModule_AddInfoNotification("Silverlight: APP_START");
    }
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers,
              uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (!s_notifiedRead && res > 0) {
        s_notifiedRead = true;
        EnsureNotificationInit();
        NotificationModule_AddInfoNotification("Silverlight: VPADRead OK");
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
