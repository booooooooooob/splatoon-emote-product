#include <wups.h>
#include <vpad/input.h>
#include <coreinit/cache.h>
#include <coreinit/memorymap.h>
#include <coreinit/title.h>
#include <notifications/notifications.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

WUPS_PLUGIN_NAME("Splatoon L Emote");
WUPS_PLUGIN_DESCRIPTION("TV button: motion list (hold L to play). Minus button: call list (A sends the call).");
WUPS_PLUGIN_VERSION("v0.4");
WUPS_PLUGIN_AUTHOR("-");
WUPS_PLUGIN_LICENSE("MIT");

// Kernel syscall 0x2500 = KernelCopyData(dst_physical, src_physical, length).
// The same call is used by the original plugin to write into game code.
asm(R"(
    .text
    .align 2
    .globl emote_kernel_copy
    .type emote_kernel_copy, @function
emote_kernel_copy:
    li 0, 0x2500
    sc
    blr
    .size emote_kernel_copy, .-emote_kernel_copy
)");
extern "C" void emote_kernel_copy(uint32_t dst, uint32_t src, uint32_t len);

namespace {

struct Patch {
    uint32_t addr;
    uint32_t original;
    uint32_t patched;
};

// Game code that has to be changed while the emote is shown.
constexpr Patch kPatches[] = {
        {0x0E6C4684, 0x4BFF9DCD, 0x60000000}, // bl setState  -> nop
        {0x0E6C12E4, 0x9421FF78, 0x4E800020}, // function     -> blr
        {0x0E6331D8, 0x7C0802A6, 0x38600001}, // function     -> li r3,1
        {0x0E6331DC, 0x9421FFF0, 0x4E800020}, //              -> blr
};

constexpr uint32_t kFnStart          = 0x0E6BFBC8;
constexpr uint32_t kFnStartPrologue  = 0x9421FFC8;
constexpr uint32_t kFnEnd            = 0x0E6BE450;
constexpr uint32_t kFnEndPrologue    = 0x9421FF98;
constexpr uint32_t kSingleton        = 0x106E46E8;
constexpr uint32_t kObjectOffset     = 0x76C;
constexpr uint32_t kStateOffset      = 0x24; // current state / motion id of the player object

// Motions that can be chosen from the menu.  id = motion id, ja = Japanese name, en = fallback name.
struct Preset {
    int         id;
    const char *ja;
    const char *en;
};

constexpr Preset kPresets[] = {
        {28,  "カモン_バケツ",             "ComeOn_Bucket"},
        {104, "なんかを構える",             "HoldSomething"},
        {123, "なんかを構えながら歩く",     "HoldSomething_Walk"},
        {243, "スーパージャンプ_ボイスあり", "SuperJump_Voice"},
        {247, "死亡",                       "Death"},
        {258, "クルン",                     "Kurun"},
        {256, "ガチホコゴール_ボイスあり",   "RainmakerGoal_Voice"},
        {266, "スピナー勝利",               "Spinner_Win"},
        {268, "崩れ落ちて泣く",             "Collapse_Cry"},
};
constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

// Calls that are sent as a normal button press (the game itself then plays the voice/motion, so
// other players see it too).  Rename them once you know what each button does in the game.
struct Call {
    uint32_t    mask; // VPAD button that is "pressed" for the game
    const char *ja;
    const char *en;
};

constexpr Call kCalls[] = {
        {VPAD_BUTTON_UP,    "十字キー上", "DpadUp"},
        {VPAD_BUTTON_DOWN,  "十字キー下", "DpadDown"},
        {VPAD_BUTTON_LEFT,  "十字キー左", "DpadLeft"},
        {VPAD_BUTTON_RIGHT, "十字キー右", "DpadRight"},
};
constexpr int kCallCount = static_cast<int>(sizeof(kCalls) / sizeof(kCalls[0]));

// true : show the Japanese names.  false : show the plain ASCII names (use this if Japanese is garbled).
constexpr bool kUseJapanese = true;
// false : show only the selected entry on one line.  true : show the whole list (needs multi-line text support).
constexpr bool kListView    = false;

alignas(32) uint32_t gScratch = 0;
alignas(32) int gStartId      = 262;
alignas(32) int gEndId        = 132;

bool gChecked  = false;
bool gValid    = false;
bool gEmoting  = false;

int  gSelected = 0;     // index into kPresets
int  gCallSel  = 0;     // index into kCalls
int  gMenu     = 0;     // 0 = closed, 1 = motion list (TV button), 2 = call list (Minus button)
int  gInjectFrames = 0;
uint32_t gInjectMask = 0;

bool gNotifyOk      = false;
bool gOverlayExists = false;
NotificationModuleHandle gOverlay{};
char gLastText[640] = "";

uint32_t readWord(uint32_t addr) {
    return *reinterpret_cast<volatile uint32_t *>(static_cast<uintptr_t>(addr));
}

bool isSplatoon() {
    const uint64_t id = OSGetTitleID();
    return id == 0x0005000010162B00ull || // JPN
           id == 0x0005000010176900ull || // USA
           id == 0x0005000010176A00ull;   // EUR
}

bool codeMatches() {
    for (const Patch &p : kPatches) {
        if (readWord(p.addr) != p.original) {
            return false;
        }
    }
    return readWord(kFnStart) == kFnStartPrologue && readWord(kFnEnd) == kFnEndPrologue;
}

void writeInstruction(uint32_t addr, uint32_t value) {
    gScratch = value;
    DCFlushRange(&gScratch, sizeof(gScratch));
    const uint32_t dst = OSEffectiveToPhysical(addr);
    const uint32_t src = OSEffectiveToPhysical(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gScratch)));
    emote_kernel_copy(dst, src, 4);
    DCFlushRange(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), 4);
    ICInvalidateRange(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), 4);
}

bool plausiblePointer(uint32_t p) {
    return p >= 0x10000000 && p < 0x50000000 && (p & 3) == 0;
}

void *getPlayerObject() {
    const uint32_t manager = readWord(kSingleton);
    if (!plausiblePointer(manager)) {
        return nullptr;
    }
    const uint32_t object = readWord(manager + kObjectOffset);
    if (!plausiblePointer(object)) {
        return nullptr;
    }
    return reinterpret_cast<void *>(object);
}

using StartFn = int (*)(void *object, int *id, int r5, int r6, int r7, float f1, float f2);
using EndFn   = int (*)(void *object, int *id, int r5, int r6);

void beginEmote() {
    void *object = getPlayerObject();
    if (!object) {
        return;
    }
    for (const Patch &p : kPatches) {
        writeInstruction(p.addr, p.patched);
    }
    gEmoting = true;
    gStartId = kPresets[gSelected].id; // the game may write back into this value, so set it every time
    reinterpret_cast<StartFn>(static_cast<uintptr_t>(kFnStart))(object, &gStartId, 0, 0, 0, 0.0f, 1.0f);
}

void endEmote() {
    void *object = getPlayerObject();
    if (object) {
        gEndId = 132;
        reinterpret_cast<EndFn>(static_cast<uintptr_t>(kFnEnd))(object, &gEndId, 117, 0);
    }
    for (const Patch &p : kPatches) {
        writeInstruction(p.addr, p.original);
    }
    gEmoting = false;
}

const char *presetName(int index) {
    return kUseJapanese ? kPresets[index].ja : kPresets[index].en;
}

const char *callName(int index) {
    return kUseJapanese ? kCalls[index].ja : kCalls[index].en;
}

// TV button: motion list.  Minus button: call list.  Up/down moves the cursor.
// In the call list, A sends the selected call (as a short button press).
void handleMenuInput(uint32_t trigger) {
    if (trigger & VPAD_BUTTON_TV) {
        gMenu = (gMenu == 1) ? 0 : 1;
    }
    if (trigger & VPAD_BUTTON_MINUS) {
        gMenu = (gMenu == 2) ? 0 : 2;
    }
    if (gMenu == 0) {
        return;
    }
    int &sel        = (gMenu == 1) ? gSelected : gCallSel;
    const int count = (gMenu == 1) ? kPresetCount : kCallCount;
    if (trigger & VPAD_BUTTON_UP) {
        sel = (sel + count - 1) % count;
    }
    if (trigger & VPAD_BUTTON_DOWN) {
        sel = (sel + 1) % count;
    }
    if (gMenu == 2 && (trigger & VPAD_BUTTON_A)) {
        gInjectMask   = kCalls[gCallSel].mask;
        gInjectFrames = 4;
        gMenu         = 0;
    }
}

void itemText(int index, char *out, size_t size) {
    if (gMenu == 1) {
        snprintf(out, size, "%s (ID %d)", presetName(index), kPresets[index].id);
    } else {
        snprintf(out, size, "%s", callName(index));
    }
}

void buildText(char *text, size_t size) {
    const int count = (gMenu == 1) ? kPresetCount : kCallCount;
    const int sel   = (gMenu == 1) ? gSelected : gCallSel;
    const char *tag = (gMenu == 1) ? "MOTION" : "CALL";
    char item[160];
    if (!kListView) {
        itemText(sel, item, sizeof(item));
        snprintf(text, size, "[%s %d/%d] %s%s", tag, sel + 1, count, item, gMenu == 2 ? "   (A: send)" : "");
    } else {
        int len = snprintf(text, size, "[%s] UP/DOWN: select  %s", tag, gMenu == 2 ? "A: send" : "L: play");
        for (int i = 0; i < count && len > 0 && static_cast<size_t>(len) < size; ++i) {
            itemText(i, item, sizeof(item));
            len += snprintf(text + len, size - static_cast<size_t>(len), "\n%s %s", i == sel ? ">" : " ", item);
        }
    }
}

// The overlay only exists while a menu is open.
void updateOverlay() {
    if (!gNotifyOk) {
        return;
    }
    if (gMenu == 0) {
        if (gOverlayExists) {
            NotificationModule_FinishDynamicNotification(gOverlay, 0.0f);
            gOverlayExists = false;
            gLastText[0]   = '\0';
        }
        return;
    }
    char text[640];
    buildText(text, sizeof(text));
    if (strcmp(text, gLastText) == 0) {
        return;
    }
    if (!gOverlayExists) {
        if (static_cast<int>(NotificationModule_AddDynamicNotification(text, &gOverlay)) == 0) {
            gOverlayExists = true;
        } else {
            return; // try again next frame
        }
    } else {
        NotificationModule_UpdateDynamicNotificationText(gOverlay, text);
    }
    strncpy(gLastText, text, sizeof(gLastText) - 1);
    gLastText[sizeof(gLastText) - 1] = '\0';
}

void update(uint32_t hold, uint32_t trigger) {
    if (!gChecked) {
        gChecked = true;
        gValid   = isSplatoon() && codeMatches();
    }
    if (!gValid) {
        return;
    }
    handleMenuInput(trigger);
    updateOverlay();
    const bool held = (hold & VPAD_BUTTON_L) != 0;
    if (held && !gEmoting) {
        beginEmote();
    } else if (!held && gEmoting) {
        endEmote();
    }
}

// Buttons that must not reach the game for a given menu state.
uint32_t hiddenButtons(int menu) {
    uint32_t mask = VPAD_BUTTON_TV | VPAD_BUTTON_MINUS;
    if (menu != 0) {
        mask |= VPAD_BUTTON_UP | VPAD_BUTTON_DOWN;
    }
    if (menu == 2) {
        mask |= VPAD_BUTTON_A;
    }
    return mask;
}

} // namespace

ON_APPLICATION_START() {
    gChecked       = false;
    gValid         = false;
    gEmoting       = false;
    gMenu          = 0;
    gInjectFrames  = 0;
    gOverlayExists = false;
    gLastText[0]   = '\0';
    gNotifyOk      = static_cast<int>(NotificationModule_InitLibrary()) == 0;
}

ON_APPLICATION_ENDS() {
    if (gNotifyOk) {
        NotificationModule_DeInitLibrary();
    }
    gNotifyOk      = false;
    gOverlayExists = false;
    gChecked       = false;
    gValid         = false;
    gEmoting       = false;
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *outError) {
    VPADReadError error = VPAD_READ_SUCCESS;
    const int32_t result = real_VPADRead(chan, buffers, count, &error);
    if (outError) {
        *outError = error;
    }
    if (result > 0 && error == VPAD_READ_SUCCESS && buffers) {
        const int menuBefore = gMenu;
        update(static_cast<uint32_t>(buffers[0].hold), static_cast<uint32_t>(buffers[0].trigger));
        if (gValid) {
            const uint32_t mask = hiddenButtons(menuBefore) | hiddenButtons(gMenu);
            for (int32_t i = 0; i < result; ++i) {
                buffers[i].hold    = static_cast<VPADButtons>(buffers[i].hold & ~mask);
                buffers[i].trigger = static_cast<VPADButtons>(buffers[i].trigger & ~mask);
                buffers[i].release = static_cast<VPADButtons>(buffers[i].release & ~mask);
            }
            // Send the chosen call as a short, normal button press: press, hold, hold, release.
            if (gInjectFrames > 0) {
                for (int32_t i = 0; i < result; ++i) {
                    if (gInjectFrames > 1) {
                        buffers[i].hold = static_cast<VPADButtons>(buffers[i].hold | gInjectMask);
                        if (gInjectFrames == 4) {
                            buffers[i].trigger = static_cast<VPADButtons>(buffers[i].trigger | gInjectMask);
                        }
                    } else {
                        buffers[i].release = static_cast<VPADButtons>(buffers[i].release | gInjectMask);
                    }
                }
                --gInjectFrames;
            }
        }
    }
    return result;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
