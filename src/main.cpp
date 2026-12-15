#include <cmath>
#include <cstdint>

extern volatile bool g_lButtonHeld;

typedef void (*FcnE4DecFn)(void *ctx, float ratio);
static FcnE4DecFn real_FcnE4Dec = nullptr;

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
    // 実機挙動確認用: まずは有限値・範囲内に収めつつ必要に応じて補正値を加える
    return SanitizeRatio(ratio);
}

DECL_FUNCTION(void, Hook_FcnE4Dec, void *ctx, float ratio) {
    float outRatio = g_lButtonHeld ? ComputeAdjustedRatio(ctx, ratio) : ratio;
    real_FcnE4Dec(ctx, outRatio);
}
