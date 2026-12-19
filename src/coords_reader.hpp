#pragma once

#include <cmath>
#include <cstdint>

namespace splatoon_wups {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

enum class ResolveFailStage : uint32_t {
    None = 0,
    ReadBaseAddr,
    BaseOutOfRange,
    CandidateOverflowOrRange,
    ReadCandidate,
    OwnerOutOfRange,
    ReadCoords,
    InvalidCoords,
};

struct DebugSnapshot {
    uint32_t         basePtr    = 0;
    uint32_t         candidate  = 0;
    uint32_t         owner      = 0;
    Vec3             coords{};
    bool             valid      = false;
    bool             usedCached = false;
    ResolveFailStage failStage  = ResolveFailStage::None;
};

struct ReaderConfig {
    uint32_t basePointerAddr = 0x102EFA64;
    uint32_t ownerOffset     = 0x106E46E8;
    uint32_t coordOffsetX    = 0x248;
    uint32_t coordOffsetY    = 0x24C;
    uint32_t coordOffsetZ    = 0x250;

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
    bool ResolveOwner(uint32_t& outBase,
                      uint32_t& outCandidate,
                      uint32_t& outOwner,
                      ResolveFailStage& outFailStage) const;

    ReaderConfig cfg_{};
    Vec3         lastValidCoords_{};
    uint32_t     lastValidOwner_ = 0;
    bool         hasLastValid_   = false;
};

} // namespace splatoon_wups
