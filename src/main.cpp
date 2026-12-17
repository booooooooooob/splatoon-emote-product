#include <stdint.h>
#include <stdbool.h>
#include <wups.h>
#include <vpad/input.h>
#include <coreinit/debug.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_DESCRIPTION("Splatoon L button camera lock-on test");
WUPS_PLUGIN_LICENSE("GPL");

static bool s_lockOnActive = false;
static bool s_prevLHeld = false;

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (res > 0 && buffers != nullptr) {
        bool currentLHeld = false;

        for (int32_t i = 0; i < res; i++) {
            if ((buffers[i].hold & VPAD_BUTTON_L) != 0) {
                currentLHeld = true;
                break;
            }
        }

        bool lPressedNow = currentLHeld && !s_prevLHeld;
        bool lReleasedNow = !currentLHeld && s_prevLHeld;

        if (lPressedNow) {
            s_lockOnActive = true;
            OSReport("[Silverlight] L pressed -> Lock-On ON\n");
        } else if (lReleasedNow) {
            s_lockOnActive = false;
            OSReport("[Silverlight] L released -> Lock-On OFF\n");
        }

        s_prevLHeld = currentLHeld;
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
