#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <wups.h>
#include <vpad/input.h>
#include <padscore/kpad.h>
#include <coreinit/debug.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_DESCRIPTION("Splatoon L button camera lock-on test");
WUPS_PLUGIN_LICENSE("GPL");

static bool s_prevLHeld = false;

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers,
              uint32_t count, VPADReadError *error) {
    static bool s_testedOnce = false;
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (!s_testedOnce) {
        s_testedOnce = true;
        OSReport("[Silverlight] VPADRead hooked!\n");
        static const uint8_t rumblePattern[] = { 0xFF, 0xFF, 0xFF, 0x00 };
        VPADControlMotor(VPAD_CHAN_0, rumblePattern, sizeof(rumblePattern));
    }

    if (res > 0 && buffers != nullptr) {
        bool errorOk = (error == nullptr) || (*error == VPAD_READ_SUCCESS);
        if (errorOk) {
            bool currentLHeld = false;
            for (int32_t i = 0; i < res; i++) {
                if ((buffers[i].hold & VPAD_BUTTON_L) != 0) {
                    currentLHeld = true;
                    break;
                }
            }
            if (currentLHeld && !s_prevLHeld) {
                OSReport("[Silverlight] L pressed\n");
            }
            s_prevLHeld = currentLHeld;
        }
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);

ON_APPLICATION_START() {
    OSReport("[Silverlight] ON_APPLICATION_START fired!\n");
}
