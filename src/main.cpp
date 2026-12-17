#include <stdint.h>
#include <stdbool.h>
#include <wups.h>
#include <vpad/input.h>
#include <coreinit/debug.h>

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

        if (currentLHeld) {
            // L ボタンを押し続けている間（ホールド中）の処理をここに書く
        }

        s_prevLHeld = currentLHeld;
    }

    return res;
}
