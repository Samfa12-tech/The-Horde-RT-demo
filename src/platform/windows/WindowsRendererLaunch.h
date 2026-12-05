#pragma once

#include "vulkan/RtExecutionBackend.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string_view>
#include <windows.h>

namespace horde::platform::windows::renderer_launch {

enum class Mode { Native, Temporal, DlssSr, DlssRr, FsrQuality, FsrBalanced, PathTracing, PathTracingRr };

struct Choice {
    Mode mode;
    const wchar_t* value;
    const wchar_t* label;
    const char* shortLabel;
};

inline constexpr std::array kChoices{
    Choice{Mode::Native, L"native", L"Native hardware RT", "Native RT"},
    Choice{Mode::Temporal, L"temporal", L"Portable temporal reconstruction", "Temporal"},
    Choice{Mode::DlssSr, L"dlss-sr", L"DLSS Super Resolution (Quality)", "DLSS SR"},
    Choice{Mode::DlssRr, L"dlss-rr", L"DLSS Ray Reconstruction (Quality)", "DLSS RR"},
    Choice{Mode::FsrQuality, L"fsr-quality", L"AMD FSR (Quality)", "FSR Quality"},
    Choice{Mode::FsrBalanced, L"fsr-balanced", L"AMD FSR (Balanced)", "FSR Balanced"},
    Choice{Mode::PathTracing, L"path-tracing", L"Path tracing", "Path tracing"},
    Choice{Mode::PathTracingRr, L"path-tracing-rr", L"Path tracing + DLSS Ray Reconstruction", "Path tracing + RR"},
};

struct Support {
    vulkan::RtExecutionBackend backend = vulkan::RtExecutionBackend::Unsupported;
    bool nvidia = false;
    bool temporal = false;
    bool dlssSr = false;
    bool dlssRr = false;
    bool fsr = false;
    bool pathTracing = false;
};

inline bool Available(const Choice& choice, const Support& support)
{
    if (support.backend == vulkan::RtExecutionBackend::Unsupported) return false;
    const bool pathTracing = support.pathTracing && support.backend == vulkan::RtExecutionBackend::RayTracingPipeline;
    switch (choice.mode) {
    case Mode::Native: return true;
    case Mode::Temporal: return support.temporal;
    case Mode::DlssSr: return support.nvidia && support.dlssSr;
    case Mode::DlssRr: return support.nvidia && support.dlssRr;
    case Mode::FsrQuality:
    case Mode::FsrBalanced: return support.fsr;
    case Mode::PathTracing: return pathTracing;
    case Mode::PathTracingRr: return pathTracing && support.nvidia && support.dlssRr;
    }
    return false;
}

inline constexpr wchar_t kSection[] = L"renderer";
inline constexpr wchar_t kNextLaunch[] = L"nextLaunch";

inline std::optional<Mode> Read(const std::filesystem::path& path, bool consume = false)
{
    wchar_t value[32]{};
    const auto length = GetPrivateProfileStringW(kSection, kNextLaunch, L"", value,
        static_cast<DWORD>(std::size(value)), path.c_str());
    if (!length || (consume && !WritePrivateProfileStringW(kSection, kNextLaunch, nullptr, path.c_str())))
        return std::nullopt;
    for (const auto& choice : kChoices)
        if (std::wstring_view(value, length) == choice.value) return choice.mode;
    return std::nullopt;
}

inline bool Save(const std::filesystem::path& path, std::optional<Mode> mode)
{
    const auto* value = mode ? kChoices[static_cast<std::size_t>(*mode)].value : nullptr;
    return WritePrivateProfileStringW(kSection, kNextLaunch, value, path.c_str()) != FALSE;
}

// Own the returned popup with DestroyMenu. Command 1 cancels a queued choice;
// the ordered renderer choices begin at command 2.
inline HMENU CreatePopup(const Support& support, std::optional<Mode> pending)
{
    const HMENU popup = CreatePopupMenu();
    if (!popup) return nullptr;
    AppendMenuW(popup, MF_STRING | MF_GRAYED, 0, L"Applies once, the next time the game starts");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    for (std::size_t i = 0; i < kChoices.size(); ++i) {
        const auto& choice = kChoices[i];
        const UINT flags = MF_STRING | (Available(choice, support) ? MF_ENABLED : MF_GRAYED) |
            (pending == choice.mode ? MF_CHECKED : MF_UNCHECKED);
        AppendMenuW(popup, flags, i + 2, choice.label);
    }
    if (pending) {
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(popup, MF_STRING, 1, L"Clear queued renderer");
    }
    return popup;
}

} // namespace horde::platform::windows::renderer_launch
