#include <cstdint>
#include <cmath>

struct Vec3 {
    float x;
    float y;
    float z;
};

namespace {

constexpr uint32_t kBasePointerAddr = 0x102EFA64; // 検証用起点（実機で差し替える場合はここを変更）[span_2](start_span)[span_2](end_span)
constexpr uint32_t kOwnerOffset     = 0x106E46E8; // 連鎖オフセット[span_3](start_span)[span_3](end_span)
constexpr uint32_t kCoordOffsetX    = 0x248;      // owner + 0x248 (X)[span_4](start_span)[span_4](end_span)
constexpr uint32_t kCoordOffsetY    = 0x24C;      // owner + 0x24C (Y)[span_5](start_span)[span_5](end_span)
constexpr uint32_t kCoordOffsetZ    = 0x250;      // owner + 0x250 (Z)[span_6](start_span)[span_6](end_span)

// Wii U (Cafe) 側の一般的な有効データ領域の目安（環境に合わせて要調整）
inline bool IsValidPtr(uint32_t addr) {
    if (addr == 0 || (addr & 0x3) != 0) {
        return false;
    }
    return (addr >= 0x0E000000 && addr < 0x50000000);
}

inline bool IsValidCoord(float v) {
    return std::isfinite(v) && (std::fabs(v) < 100000.0f);
}

inline bool ReadU32(uint32_t addr, uint32_t& out) {
    if (!IsValidPtr(addr)) {
        return false;
    }
    const auto* ptr = reinterpret_cast<const volatile uint32_t*>(addr);
    out = *ptr;
    return true;
}

inline bool ReadF32(uint32_t addr, float& out) {
    if (!IsValidPtr(addr)) {
        return false;
    }
    const auto* ptr = reinterpret_cast<const volatile float*>(addr);
    out = *ptr;
    return true;
}

// 必要に応じて、Cafeコードハンドラ（30000000 / 31000000）と同じ解決順に合わせて調整
bool ResolveOwner(uint32_t& outOwner) {
    uint32_t base = 0;
    if (!ReadU32(kBasePointerAddr, base)) {
        return false;
    }

    // base がポインタとして有効なら加算、そうでなければそのまま扱う切り分け用
    uint32_t candidate = base + kOwnerOffset;
    if (!IsValidPtr(candidate)) {
        return false;
    }

    // 実機で candidate が構造体直アドレスか、さらに1段デリファレンスが必要かを確認して使い分ける
    uint32_t deref = 0;
    if (ReadU32(candidate, deref) && IsValidPtr(deref)) {
        outOwner = deref;
        return true;
    }

    outOwner = candidate;
    return true;
}

} // namespace

bool ReadCoords(Vec3& outCoords, Vec3& lastValidCoords, bool& hasLastValid) {
    uint32_t owner = 0;
    if (!ResolveOwner(owner)) {
        outCoords = lastValidCoords;
        return false;
    }

    Vec3 current{};
    if (!ReadF32(owner + kCoordOffsetX, current.x) ||
        !ReadF32(owner + kCoordOffsetY, current.y) ||
        !ReadF32(owner + kCoordOffsetZ, current.z)) {
        outCoords = lastValidCoords;
        return false;
    }

    if (!IsValidCoord(current.x) || !IsValidCoord(current.y) || !IsValidCoord(current.z)) {
        outCoords = lastValidCoords;
        return false;
    }

    outCoords = current;
    lastValidCoords = current;
    hasLastValid = true;
    return true;
}
