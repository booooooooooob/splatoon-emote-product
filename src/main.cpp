#include <cmath>
#include <cstdint>
#include <wups.h>

WUPS_PLUGIN_NAME("L_aimbot");
WUPS_PLUGIN_VERSION("0.1.0");
WUPS_PLUGIN_AUTHOR("User");
WUPS_PLUGIN_LICENSE("GPLv3");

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

// 実際の wups-0.9.1 ヘッダにある初期化／フック登録マクロ名・引数に合わせて調整してください
INITIALIZE_PLUGIN() {
    // 例: フック登録マクロをここで呼び出す
}

DEINITIALIZE_PLUGIN() {
    // 例: フック解除や後片付けを行う
}
