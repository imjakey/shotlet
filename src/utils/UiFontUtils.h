#pragma once
#include "platform/FontProvider.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <imgui.h>

namespace shotlet::ImGuiUtils {
// 字体缓存归 FontProvider 所有，atlas 不接管缓存；
// 首选候选被 ImGui 拒绝时按需加载后续候选，全部失败返回 nullptr。
inline ImFont* AddChineseFont(ImFontAtlas& atlas, float sizePixels,
                              const ImFontConfig& baseConfig = ImFontConfig(),
                              const ImWchar* glyphRanges = nullptr) {
    // 探测损坏字体时临时关闭可恢复错误断言，避免 Debug 构建在回退到下一候选前中止。
    struct ScopedSuppressAssert {
        ImGuiIO* io = nullptr;
        bool prevAssert = true;
        ScopedSuppressAssert() {
            if (ImGui::GetCurrentContext()) {
                io = &ImGui::GetIO();
                prevAssert = io->ConfigErrorRecoveryEnableAssert;
                io->ConfigErrorRecoveryEnableAssert = false;
            }
        }
        ~ScopedSuppressAssert() {
            if (io) io->ConfigErrorRecoveryEnableAssert = prevAssert;
        }
    } suppressAssert;

    constexpr int MinValidFontBytes = 101;
    ImFontConfig config = baseConfig;
    config.FontNo = GetChineseFontNo();
    config.FontDataOwnedByAtlas = false;

    size_t triedCached = 0;
    while (true) {
        const auto data = GetCachedFontData();
        const auto sizes = GetCachedFontDataSizes();
        const size_t count = (std::min)(data.size(), sizes.size());
        while (triedCached < count) {
            if (data[triedCached] && sizes[triedCached] >= MinValidFontBytes) {
                if (auto* font = atlas.AddFontFromMemoryTTF(
                        const_cast<unsigned char*>(data[triedCached]),
                        sizes[triedCached], sizePixels, &config, glyphRanges)) {
                    return font;
                }
            }
            ++triedCached;
        }
        if (!LoadNextCachedFontData()) {
            break;
        }
    }

    config.FontDataOwnedByAtlas = true;
    config.Flags |= ImFontFlags_NoLoadError;
    for (const auto& path : GetChineseFontPaths()) {
        std::error_code ec;
        const auto fileSize = std::filesystem::file_size(path, ec);
        if (ec || fileSize < static_cast<std::uintmax_t>(MinValidFontBytes)) {
            continue;
        }
        if (auto* font = atlas.AddFontFromFileTTF(path.c_str(), sizePixels, &config, glyphRanges)) {
            return font;
        }
    }
    return nullptr;
}

// 字体缓存归 FontProvider 所有，atlas 不接管缓存；失败时按相同字号回退。
inline ImFont* AddUiFont(ImFontAtlas& atlas, float logicalSize) {
    if (auto* font = AddChineseFont(atlas, logicalSize)) {
        return font;
    }
    ImFontConfig fallback;
    fallback.SizePixels = logicalSize;
    return atlas.AddFontDefault(&fallback);
}
} // namespace shotlet::ImGuiUtils
