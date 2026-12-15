#pragma once

#include <cstdint>

typedef int32_t VPADChan;

enum VPADButtons : uint32_t {
    VPAD_BUTTON_A      = 0x8000,
    VPAD_BUTTON_B      = 0x4000,
    VPAD_BUTTON_X      = 0x2000,
    VPAD_BUTTON_Y      = 0x1000,
    VPAD_BUTTON_LEFT   = 0x0800,
    VPAD_BUTTON_RIGHT  = 0x0400,
    VPAD_BUTTON_UP     = 0x0200,
    VPAD_BUTTON_DOWN   = 0x0100,
    VPAD_BUTTON_ZL     = 0x0080,
    VPAD_BUTTON_ZR     = 0x0040,
    VPAD_BUTTON_L      = 0x0020,
    VPAD_BUTTON_R      = 0x0010,
    VPAD_BUTTON_PLUS   = 0x0008,
    VPAD_BUTTON_MINUS  = 0x0004,
    VPAD_BUTTON_HOME   = 0x0002,
    VPAD_BUTTON_SYNC   = 0x0001,
};

typedef struct {
    float x;
    float y;
} VPADVec2D;

typedef struct {
    uint32_t hold;
    uint32_t trigger;
    uint32_t release;
    VPADVec2D leftStick;
    VPADVec2D rightStick;
} VPADStatus;

typedef int32_t VPADReadError;

#ifdef __cplusplus
extern "C" {
#endif

int32_t VPADRead(VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *error);

#ifdef __cplusplus
}
#endif
