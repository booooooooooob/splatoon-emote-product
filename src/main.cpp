#include <cmath>
#include <cstdint>
#include <wups.h>
#include <wups/function_hook.h>

extern volatile bool g_lButtonHeld;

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
    float outRatio = g_lButtonHeld ? ComputeAdjustedRatio(ctx, ratio) : ratio;
    real_Hook_FcnE4Dec(ctx, outRatio);
}
