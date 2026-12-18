DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers,
              uint32_t count, VPADReadError *error) {
    int32_t res = real_VPADRead(chan, buffers, count, error);

    if (res > 0 && buffers != nullptr) {
        bool errorOk = (error == nullptr) || (*error == VPAD_READ_SUCCESS);
        if (errorOk) {
            for (int32_t i = 0; i < res; i++) {
                VPADStatus &s = buffers[i];
                bool lHeld = (s.hold & VPAD_BUTTON_L) != 0;

                if (lHeld && !s_prevLHeld) {
                    s_lockOnActive = true;
                    OSReport("[Silverlight] L pressed -> Lock-On ON\n");
                } else if (!lHeld && s_prevLHeld) {
                    s_lockOnActive = false;
                    OSReport("[Silverlight] L released -> Lock-On OFF\n");
                }
                s_prevLHeld = lHeld;

                if (s_lockOnActive) {
                    // まずは入力補正かログ確認から（座標の直接書き換えは検証後）
                }
            }
        }
    }
    return res;
}
