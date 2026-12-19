#include "coords_reader.hpp"

namespace splatoon_wups {

bool CoordsReader::IsValidPtr(uint32_t addr) const {
    if (addr == 0 || (addr & 0x3u) != 0) {
        return false;
    }
    return (addr >= cfg_.rangeMin && addr < cfg_.rangeMax);
}

bool CoordsReader::IsValidCoord(float value) const {
    return std::isfinite(value) && (std::fabs(value) < cfg_.maxAbsCoord);
}

bool CoordsReader::ReadU32(uint32_t addr, uint32_t& out) const {
    if (!IsValidPtr(addr)) {
        return false;
    }
    const auto* ptr = reinterpret_cast<const volatile uint32_t*>(addr);
    out = *ptr;
    return true;
}

bool CoordsReader::ReadF32(uint32_t addr, float& out) const {
    if (!IsValidPtr(addr)) {
        return false;
    }
    const auto* ptr = reinterpret_cast<const volatile float*>(addr);
    out = *ptr;
    return true;
}

bool CoordsReader::ResolveOwner(uint32_t& outBase, uint32_t& outCandidate, uint32_t& outOwner) const {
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

bool CoordsReader::ReadCoords(Vec3& outCoords, DebugSnapshot* outDebug) {
    DebugSnapshot snap{};
    uint32_t owner = 0;

    if (!ResolveOwner(snap.basePtr, snap.candidate, owner)) {
        snap.owner      = lastValidOwner_;
        snap.coords     = lastValidCoords_;
        snap.valid      = false;
        snap.usedCached = hasLastValid_;
        outCoords       = lastValidCoords_;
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
        snap.coords     = lastValidCoords_;
        snap.valid      = false;
        snap.usedCached = hasLastValid_;
        outCoords       = lastValidCoords_;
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

void CoordsReader::ResetCache() {
    lastValidCoords_ = Vec3{};
    lastValidOwner_  = 0;
    hasLastValid_    = false;
}

} // namespace splatoon_wups
