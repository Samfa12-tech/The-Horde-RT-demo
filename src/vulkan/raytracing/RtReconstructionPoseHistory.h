#pragma once

#include "vulkan/raytracing/RtSceneAbi.generated.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace horde::vulkan::raytracing {

inline constexpr std::size_t kRtReconstructionPoseSlotCount = 5u;
enum class RtReconstructionPoseSlot : std::size_t { WorldPlayer, Viewmodel, Kit, FirstResident };
using RtReconstructionPosition = std::array<float, 3u>;
static_assert(sizeof(RtReconstructionPosition) == 12u);

struct RtReconstructionPoseKey {
    std::uint64_t blas = 0u;
    std::uint32_t lane = 0u;
    std::uint32_t metadata = 0u;
    std::uint32_t stableObject = 0u;
    std::uint32_t asset = 0u;
    std::uint32_t primitiveBase = 0u;
    std::uint32_t primitiveCount = 0u;
    std::uint32_t vertexBase = 0u;
    std::uint32_t indexBase = 0u;
    std::uint32_t vertexCount = 0u;

    bool operator==(const RtReconstructionPoseKey&) const = default;
};

class RtReconstructionPoseHistory {
public:
    using Capacities = std::array<std::uint32_t, kRtReconstructionPoseSlotCount>;
    struct PreviousPose {
        std::size_t slot;
        std::uint32_t packedVertexBase;
        std::uint32_t positionOffset;
        std::span<const RtReconstructionPosition> positions;
        bool needsUpload;
    };

    void Allocate(const Capacities& capacities)
    {
        *this = {};
        std::uint32_t offset = 0u;
        for (std::size_t index = 0u; index < slots_.size(); ++index) {
            slots_[index].offset = offset;
            slots_[index].capacity = capacities[index];
            offset += capacities[index];
        }
        positions_.resize(offset);
    }

    [[nodiscard]] std::size_t PositionCount() const noexcept { return positions_.size(); }

    void DiscardStaged() noexcept
    {
        for (auto& slot : slots_) slot.current = {};
    }

    void AbandonStaged() noexcept
    {
        for (auto& slot : slots_) {
            if (!slot.current.vertices.empty()) {
                slot.submitted = {};
                slot.needsUpload = false;
            }
        }
        DiscardStaged();
    }

    void Invalidate() noexcept
    {
        for (auto& slot : slots_) {
            slot.submitted = {};
            slot.needsUpload = false;
        }
        DiscardStaged();
    }

    // The owner retains the uploaded CPU vertices through NotifyFrameSubmitted.
    void Stage(std::size_t index, const RtReconstructionPoseKey& key,
               std::span<const StaticRtVertex> vertices, bool poseChanged) noexcept
    {
        auto& slot = slots_[index];
        slot.current = {};
        if (!key.blas || vertices.empty() || vertices.size() > slot.capacity ||
            vertices.size() != key.vertexCount)
            return;
        slot.current = {key, vertices, poseChanged};
    }

    void CommitSubmitted() noexcept
    {
        for (auto& slot : slots_) {
            const auto& current = slot.current;
            if (current.vertices.empty()) {
                slot.submitted = {};
                slot.needsUpload = false;
            } else {
                if (current.poseChanged || slot.submitted != current.key) {
                    std::transform(current.vertices.begin(), current.vertices.end(),
                        positions_.begin() + slot.offset, [](const StaticRtVertex& vertex) {
                            return RtReconstructionPosition{vertex.position[0], vertex.position[1], vertex.position[2]};
                        });
                    slot.needsUpload = true;
                }
                slot.submitted = current.key;
            }
        }
        DiscardStaged();
    }

    [[nodiscard]] std::optional<PreviousPose> FindPrevious(std::size_t lane) const noexcept
    {
        for (std::size_t index = 0u; index < slots_.size(); ++index) {
            const auto& slot = slots_[index];
            if (!slot.current.vertices.empty() && slot.current.key.lane == lane &&
                slot.current.key == slot.submitted)
                return PreviousPose{index, slot.submitted.vertexBase, slot.offset,
                    std::span{positions_}.subspan(slot.offset, slot.submitted.vertexCount), slot.needsUpload};
        }
        return std::nullopt;
    }

    void MarkUploaded(std::size_t slot) noexcept { slots_[slot].needsUpload = false; }

private:
    struct StagedPose {
        RtReconstructionPoseKey key{};
        std::span<const StaticRtVertex> vertices;
        bool poseChanged = false;
    };
    struct Slot {
        std::uint32_t offset = 0u;
        std::uint32_t capacity = 0u;
        RtReconstructionPoseKey submitted{};
        StagedPose current{};
        bool needsUpload = false;
    };
    std::array<Slot, kRtReconstructionPoseSlotCount> slots_{};
    std::vector<RtReconstructionPosition> positions_;
};

} // namespace horde::vulkan::raytracing
