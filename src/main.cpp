#include <vpad/input.h>
#include <wups.h>

// ※お使いの WUPS バージョンの関数フック宣言マクロに合わせてください
DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *error) {
    int32_t result = real_VPADRead(chan, buffers, count, error);

    if (result > 0 && buffers != NULL) {
        for (int32_t i = 0; i < result; i++) {
            VPADStatus *status = &buffers[i];

            // L ボタンが押されている間だけカメラ入力を補正する
            if (status->hold & VPAD_BUTTON_L) {
                // まずはテスト用に右スティックXへ小さな値を設定してカメラが回るか確認
                // （実運用では自機座標とターゲット座標の差分・角度差から算出する）
                status->rightStick.x = 0.25f;
            }
        }
    }

    return result;
}
