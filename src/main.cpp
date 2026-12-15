#include <cmath>
#include <cstdint>
#include <vpad/input.h>
#include <wups.h>

WUPS_PLUGIN_NAME("Tim_LAim");
WUPS_PLUGIN_VERSION("0.1.0");
WUPS_PLUGIN_AUTHOR("User");
WUPS_PLUGIN_LICENSE("GPLv3");

volatile bool g_lButtonHeld = false;

static void UpdatePadState() {
    VPADStatus status{};
    VPADReadError error = VPAD_READ_SUCCESS;
    VPADRead(VPAD_CHAN_0, &status, 1, &error);
    if (error == VPAD_READ_SUCCESS) {
        g_lButtonHeld = ((status.hold & VPAD_BUTTON_L) != 0);
    }
}

static float SanitizeRatio(float value) {
    if (!std::isfinite(value)) {
        return 0.0f;
    }
    if (value < 0.0f) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

static float ComputeAdjustedRatio(void *ctx, float ratio) {
    if (!g_lButtonHeld || ctx == nullptr) {
        return ratio;
    }
    return SanitizeRatio(ratio);
}

DECL_FUNCTION(void, Hook_FcnE4Dec, void *ctx, float ratio) {
    UpdatePadState();
    float outRatio = g_lButtonHeld ? ComputeAdjustedRatio(ctx, ratio) : ratio;
    real_Hook_FcnE4Dec(ctx, outRatio);
}

INITIALIZE_PLUGIN() {
    // 対象アドレス・関数が判明したら、ここでフックを登録する
}

DEINITIALIZE_PLUGIN() {
}
