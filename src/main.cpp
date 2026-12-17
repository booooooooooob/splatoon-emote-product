#include <stdint.h>
#include <stdbool.h>
#include <wups.h>
#include <vpad/input.h>

WUPS_PLUGIN_NAME("Silverlight L Hold");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_DESCRIPTION("Splatoon L button camera lock-on test");
WUPS_PLUGIN_LICENSE("GPL");

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (res > 0 && buffers != nullptr) {
        for (int32_t i = 0; i < res; i++) {
            if (buffers[i].hold & VPAD_BUTTON_L) {
                // まずはビルドと実機ロードの確認を優先し、処理は最小限にしています
            }
        }
    }

    return res;
}

WUPS_MUST_HOOK_FUNCTION(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);//
