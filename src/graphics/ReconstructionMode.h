#pragma once

namespace horde::graphics {
enum class ReconstructionMode { Off, Temporal, Fsr, DlssSuperResolution, DlssRayReconstruction };

constexpr const char* ReconstructionName(ReconstructionMode mode) noexcept {
    switch (mode) {
    case ReconstructionMode::Off: return "off";
    case ReconstructionMode::Temporal: return "temporal";
    case ReconstructionMode::Fsr: return "fsr";
    case ReconstructionMode::DlssSuperResolution: return "dlss-sr";
    case ReconstructionMode::DlssRayReconstruction: return "dlss-rr";
    }
    return nullptr;
}
}
