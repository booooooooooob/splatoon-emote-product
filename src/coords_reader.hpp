#pragma once

#include <cmath>
#include <cstdint>

namespace splatoon_wups {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct DebugSnapshot {
    uint32_t basePtr    = 0;
    uint32_t candidate  = 0;
    uint32_t owner      = 0;
    Vec3     coords{};
    bool     valid      = false;
    bool     usedCached = false;
};

struct ReaderConfig {
    // 十字キー検証系で扱っていた起点と連鎖オフセット（実機で 00 だったため要ログ確認）
    uint32_t basePointerAddr = 0x102EFA64;
    uint32_t ownerOffset     = 0x106E46E8;
    uint32_t coordOffsetX    = 0x248;
    uint32_t coordOffsetY    = 0x24C;
    uint32_t coordOffsetZ    = 0x250;

    // 範囲チェック（Cafeコードハンドラ側の目安に合わせつつ環境で調整）
    uint32_t rangeMin        = 0x0E000000;
    uint32_t rangeMax        = 0x50000000;
    float    maxAbsCoord     = 100000.0f;
};

class CoordsReader {
public:
    explicit CoordsReader(const ReaderConfig& cfg = ReaderConfig{}) : cfg_(cfg) {}

    bool ReadCoords(Vec3& outCoords, DebugSnapshot* outDebug = nullptr);
    void ResetCache();

    const ReaderConfig& Config() const { return cfg_; }
    void SetBasePointerAddr(uint32_t addr) { cfg_.basePointerAddr = addr; }

private:
    bool IsValidPtr(uint32_t addr) const;
    bool IsValidCoord(float value) const;
    bool ReadU32(uint32_t addr, uint32_t& out) const;
    bool ReadF32(uint32_t addr, float& out) const;
    bool ResolveOwner(uint32_t& outBase, uint32_t& outCandidate, uint32_t& outOwner) const;

    ReaderConfig cfg_{};
    Vec3         lastValidCoords_{};
    uint32_t     lastValidOwner_ = 0;
    bool         hasLastValid_   = false;
};

inline bool CoordsReader::IsValidPtr(uint32_t addr) const {
    if (addr == 0 || (addr & 0x3u) != 0) {
        return false;
    }
    return (addr >= cfg_.rangeMin && addr < cfg_.rangeMax);
}

inline bool CoordsReader::IsValidCoord(float value) const {
    return std::isfinite(value) && (std::fabs(value) < cfg_.maxAbsCoord);
}

inline bool CoordsReader::ReadU32(uint32_t addr, uint32_t& out) const {
    if (!IsValidPtr(addr)) {
        return false;
    }
    const auto* ptr = reinterpret_cast<const volatile uint32_t*>(addr);
    out = *ptr;
    return true;
}

inline bool CoordsReader::ReadF32(uint32_t addr, float& out) const {
    if (!IsValidPtr(addr)) {
        return false;
    }
    const auto* ptr = reinterpret_cast<const volatile float*>(addr);
    out = *ptr;
    return true;
}

inline bool CoordsReader::ResolveOwner(uint32_t& outBase, uint32_t& outCandidate, uint32_t& outOwner) const {
    uint32_t base = 0;
    if (!ReadU32(cfg_.basePointerAddr, base)) {
        return false;
    }
    outBase = base;

    const uint32_t candidate = base + cfg_.ownerOffset;
    if (!IsValidPtr(candidate)) {
        return false;
    }
    outCandidate = candidate;

    // 1段デリファレンスが有効なポインタなら owner として採用し、非ポインタなら候補をそのまま返す
    uint32_t deref = 0;
    if (ReadU32(candidate, deref) && IsValidPtr(deref)) {
        outOwner = deref;
        return true;
    }

    outOwner = candidate;
    return true;
}

inline bool CoordsReader::ReadCoords(Vec3& outCoords, DebugSnapshot* outDebug) {
    DebugSnapshot snap{};
    uint32_t owner = 0;

    if (!ResolveOwner(snap.basePtr, snap.candidate, owner)) {
        snap.owner = lastValidOwner_;
        snap.coords = lastValidCoords_;
        snap.valid = false;
        snap.usedCached = hasLastValid_;
        outCoords = lastValidCoords_;
        if (outDebug) {
            *outDebug = snap;
        }
        return false;
    }

    snap.owner = owner;

    Vec3 current{};
    if (!ReadF32(owner + cfg_.coordOffsetX, current.x) ||
        !ReadF32(owner + cfg_.coordOffsetY, current.y) ||
        !ReadF32(owner + cfg_.coordOffsetZ, current.z) ||
        !IsValidCoord(current.x) ||
        !IsValidCoord(current.y) ||
        !IsValidCoord(current.z)) {
        snap.coords = lastValidCoords_;
        snap.valid = false;
        snap.usedCached = hasLastValid_;
        outCoords = lastValidCoords_;
        if (outDebug) {
            *outDebug = snap;
        }
        return false;
    }

    lastValidCoords_ = current;
    lastValidOwner_  = owner;
    hasLastValid_    = true;

    snap.coords     = current;
    snap.valid      = true;
    snap.usedCached = false;
    outCoords       = current;

    if (outDebug) {
        *outDebug = snap;
    }
    return true;
}

inline void CoordsReader::ResetCache() {
    lastValidCoords_ = Vec3{};
    lastValidOwner_  = 0;
    hasLastValid_    = false;
}

} // namespace splatoon_wups
