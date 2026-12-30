#include "FontProvider.h"

#if !defined(SHOTLET_PLATFORM_WINDOWS)
#error "FontProvider_win.cpp must only be compiled on Windows"
#endif

#include "platform/PlatformWin32.h"

#include <fstream>
#include <limits>
#include <utility>

namespace shotlet {

namespace {

struct FontDataCache {
    std::vector<std::string> candidatePaths;
    size_t nextPathIndex = 0;
    std::vector<std::vector<unsigned char>> dataBuffers;
    std::vector<int> dataSizes;
    bool initialized = false;
    bool hasPathOverride = false;
    std::vector<std::string> pathOverride;
};

FontDataCache& GetFontDataCacheState() {
    static FontDataCache cache;
    return cache;
}

bool HasSupportedFontSignature(const std::vector<unsigned char>& buffer) {
    if (buffer.size() < 4) {
        return false;
    }
    return (buffer[0] == 't' && buffer[1] == 't' && buffer[2] == 'c' && buffer[3] == 'f') ||
           (buffer[0] == 0x00 && buffer[1] == 0x01 && buffer[2] == 0x00 && buffer[3] == 0x00) ||
           (buffer[0] == 'O' && buffer[1] == 'T' && buffer[2] == 'T' && buffer[3] == 'O') ||
           (buffer[0] == 't' && buffer[1] == 'r' && buffer[2] == 'u' && buffer[3] == 'e');
}

bool LoadNextCandidate(FontDataCache& cache) {
    if (!cache.initialized) {
        cache.candidatePaths = GetChineseFontPaths();
        cache.nextPathIndex = 0;
        cache.dataBuffers.clear();
        cache.dataSizes.clear();
        cache.dataBuffers.reserve(cache.candidatePaths.size());
        cache.dataSizes.reserve(cache.candidatePaths.size());
        cache.initialized = true;
    }

    while (cache.nextPathIndex < cache.candidatePaths.size()) {
        const std::string& path = cache.candidatePaths[cache.nextPathIndex++];
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) {
            continue;
        }

        const std::streamsize size = file.tellg();
        if (size <= 0 || size > (std::numeric_limits<int>::max)()) {
            continue;
        }

        std::vector<unsigned char> buffer(static_cast<size_t>(size));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
            continue;
        }
        if (!HasSupportedFontSignature(buffer)) {
            continue;
        }

        cache.dataSizes.push_back(static_cast<int>(size));
        cache.dataBuffers.push_back(std::move(buffer));
        return true;
    }
    return false;
}

FontDataCache& GetFontDataCache() {
    auto& cache = GetFontDataCacheState();
    if (!cache.initialized) {
        LoadNextCandidate(cache);
    }
    return cache;
}

} // namespace

std::vector<std::string> GetChineseFontPaths() {
    const auto& cache = GetFontDataCacheState();
    if (cache.hasPathOverride) {
        return cache.pathOverride;
    }
    return {
        "C:\\Windows\\Fonts\\msyh.ttc",
        "C:\\Windows\\Fonts\\simhei.ttf",
        "C:\\Windows\\Fonts\\simsun.ttc",
    };
}

int GetChineseFontNo() {
    return 0;
}

std::vector<const unsigned char*> GetCachedFontData() {
    auto& cache = GetFontDataCache();
    std::vector<const unsigned char*> result;
    result.reserve(cache.dataBuffers.size());
    for (auto& buffer : cache.dataBuffers) {
        result.push_back(buffer.data());
    }
    return result;
}

std::vector<int> GetCachedFontDataSizes() {
    auto& cache = GetFontDataCache();
    return cache.dataSizes;
}

bool LoadNextCachedFontData() {
    auto& cache = GetFontDataCache();
    return LoadNextCandidate(cache);
}

void SetChineseFontPathsOverrideForTest(std::vector<std::string> paths) {
    auto& cache = GetFontDataCacheState();
    cache.pathOverride = std::move(paths);
    cache.hasPathOverride = true;
    cache.candidatePaths.clear();
    cache.nextPathIndex = 0;
    cache.dataBuffers.clear();
    cache.dataSizes.clear();
    cache.initialized = false;
}

void ClearChineseFontPathsOverrideForTest() {
    auto& cache = GetFontDataCacheState();
    cache.pathOverride.clear();
    cache.hasPathOverride = false;
    cache.candidatePaths.clear();
    cache.nextPathIndex = 0;
    cache.dataBuffers.clear();
    cache.dataSizes.clear();
    cache.initialized = false;
}

float GetTextLayerFontSize() {
    return 23.8f;
}

float GetTopTooltipFontSize() {
    return 21.0f;
}

float GetTooltipFontSize() {
    return 16.8f;
}

float GetOcrFontSize() {
    return 12.0f;
}

} // namespace shotlet
