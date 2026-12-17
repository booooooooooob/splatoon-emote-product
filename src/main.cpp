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

WUPS_USE_WUT_DEVOPTAB();

static bool s_lockOnActive = false;
static bool s_prevLHeld = false;

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *error) {
    static bool s_testedOnce = false;
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (!s_testedOnce) {
        s_testedOnce = true;

        FILE *fp = fopen("sd:/vpad_hook_ok.txt", "w");
        if (fp != nullptr) {
            fputs("VPADRead hooked!\n", fp);
            fclose(fp);
        }

        static const uint8_t rumblePattern[] = { 0xFF, 0xFF, 0xFF, 0x00 };
        VPADControlMotor(VPAD_CHAN_0, rumblePattern, sizeof(rumblePattern));
    }

    bool currentLHeld = false;
    if (res > 0 && buffers != nullptr) {
        for (int32_t i = 0; i < res; i++) {
            if ((buffers[i].hold & VPAD_BUTTON_L) != 0) {
                currentLHeld = true;
                break;
            }
        }
    }

    bool lPressedNow = currentLHeld && !s_prevLHeld;
    bool lReleasedNow = !currentLHeld && s_prevLHeld;

    if (lPressedNow) {
        s_lockOnActive = true;
        static const uint8_t rumblePattern[] = { 0xFF, 0xFF, 0xFF, 0x00 };
        VPADControlMotor(VPAD_CHAN_0, rumblePattern, sizeof(rumblePattern));
        OSReport("[Silverlight] L pressed -> Lock-On ON\n");
    } else if (lReleasedNow) {
        s_lockOnActive = false;
        OSReport("[Silverlight] L released -> Lock-On OFF\n");
    }

    s_prevLHeld = currentLHeld;

    return res;
}

DECL_FUNCTION(int32_t, KPADRead, KPADChan chan, KPADStatus *data, uint32_t size, KPADError *error) {
    static bool s_kpadTestedOnce = false;
    int32_t res = real_KPADRead(chan, data, size, error);

    if (!s_kpadTestedOnce) {
        s_kpadTestedOnce = true;

        FILE *fp = fopen("sd:/kpad_hook_ok.txt", "w");
        if (fp != nullptr) {
            fputs("KPADRead hooked!\n", fp);
            fclose(fp);
        }
    }

    return res;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
WUPS_MUST_REPLACE(KPADRead, WUPS_LOADER_LIBRARY_PADSCORE, KPADRead);

ON_APPLICATION_START() {
    OSReport("[Silverlight] ON_APPLICATION_START fired!\n");

    FILE *fp = fopen("sd:/app_start_ok.txt", "w");
    if (fp != nullptr) {
        fputs("ON_APPLICATION_START fired!\n", fp);
        fclose(fp);
    }
}
