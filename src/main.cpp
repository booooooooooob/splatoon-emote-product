#include <stdint.h>
#include <wups.h>
#include <vpad/input.h>

WUPS_PLUGIN_NAME("Silverlight L Hold Test");
WUPS_PLUGIN_AUTHOR("LocalDev");
WUPS_PLUGIN_VERSION("0.1");
WUPS_PLUGIN_DESCRIPTION("Minimal test plugin");
WUPS_PLUGIN_LICENSE("GPL");

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (res > 0 && buffers != nullptr) {
        for (int32_t i = 0; i < res; i++) {
            if (buffers[i].hold & VPAD_BUTTON_L) {
                // 最初は動作確認のため、何も変えずに素通しまたは小さなテスト値だけを入れる
            }
        }
    }

    return res;
}

WUPS_MUST_OVERRIDE_FUNCTION(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
