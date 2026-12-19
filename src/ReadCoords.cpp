#include "coords_reader.hpp"

#include <coreinit/memory.h>

namespace splatoon_wups {

bool CoordsReader::IsValidPtr(uint32_t addr) const {
    if (addr == 0 || (addr & 0x3u) != 0) {
        return false;
    }
    if (addr < cfg_.rangeMin || addr >= cfg_.rangeMax) {
        return false;
    }
    return OSIsAddressValid(reinterpret_cast<const void*>(addr)) != 0;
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

bool CoordsReader::ResolveOwner(uint32_t& outBase,
                                uint32_t& outCandidate,
                                uint32_t& outOwner,
                                ResolveFailStage& outFailStage) const {
    outBase = 0;
    outCandidate = 0;
    outOwner = 0;
    outFailStage = ResolveFailStage::None;

    // 1. basePointerAddr 自体のアドレスから 32-bit ベース値を取得
    uint32_t base = 0;
    if (!ReadU32(cfg_.basePointerAddr, base)) {
        outFailStage = ResolveFailStage::ReadBaseAddr;
        return false;
    }
    outBase = base;

    if (!IsValidPtr(base)) {
        outFailStage = ResolveFailStage::BaseOutOfRange;
        return false;
    }

    // 2. ownerOffset を加算した候補アドレスのオーバーフローと範囲を確認
    const uint64_t candidate64 = static_cast<uint64_t>(base) + static_cast<uint64_t>(cfg_.ownerOffset);
    if (candidate64 > 0xFFFFFFFFULL || candidate64 < cfg_.rangeMin || candidate64 >= cfg_.rangeMax) {
        outFailStage = ResolveFailStage::CandidateOverflowOrRange;
        return false;
    }

    const uint32_t candidate = static_cast<uint32_t>(candidate64);
    if (!IsValidPtr(candidate)) {
        outFailStage = ResolveFailStage::CandidateOverflowOrRange;
        return false;
    }
    outCandidate = candidate;

    // 3. 候補アドレスを 1 段デリファレンスして owner を確定（フォールバックなし）
    uint32_t owner = 0;
    if (!ReadU32(candidate, owner)) {
        outFailStage = ResolveFailStage::ReadCandidate;
        return false;
    }
    if (!IsValidPtr(owner)) {
        outFailStage = ResolveFailStage::OwnerOutOfRange;
        return false;
    }

    outOwner = owner;
    return true;
}

bool CoordsReader::ReadCoords(Vec3& outCoords, DebugSnapshot* outDebug) {
    DebugSnapshot snap{};
    ResolveFailStage failStage = ResolveFailStage::None;

    if (!ResolveOwner(snap.basePtr, snap.candidate, snap.owner, failStage)) {
        snap.owner      = lastValidOwner_;
        snap.coords     = lastValidCoords_;
        snap.valid      = false;
        snap.usedCached = hasLastValid_;
        snap.failStage  = failStage;
        outCoords       = lastValidCoords_;
        if (outDebug) {
            *outDebug = snap;
        }
        return false;
    }

    Vec3 current{};
    if (!ReadF32(snap.owner + cfg_.coordOffsetX, current.x) ||
        !ReadF32(snap.owner + cfg_.coordOffsetY, current.y) ||
        !ReadF32(snap.owner + cfg_.coordOffsetZ, current.z)) {
        snap.coords     = lastValidCoords_;
        snap.valid      = false;
        snap.usedCached = hasLastValid_;
        snap.failStage  = ResolveFailStage::ReadCoords;
        outCoords       = lastValidCoords_;
        if (outDebug) {
            *outDebug = snap;
        }
        return false;
    }

    if (!IsValidCoord(current.x) ||
        !IsValidCoord(current.y) ||
        !IsValidCoord(current.z)) {
        snap.coords     = lastValidCoords_;
        snap.valid      = false;
        snap.usedCached = hasLastValid_;
        snap.failStage  = ResolveFailStage::InvalidCoords;
        outCoords       = lastValidCoords_;
        if (outDebug) {
            *outDebug = snap;
        }
        return false;
    }

    lastValidCoords_ = current;
    lastValidOwner_  = snap.owner;
    hasLastValid_    = true;

    snap.coords     = current;
    snap.valid      = true;
    snap.usedCached = false;
    snap.failStage  = ResolveFailStage::None;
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
