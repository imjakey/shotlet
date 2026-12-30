#include "platform/FontProvider.h"
#include "ui/ImageEditor.h"
#include "ui/ScreenOverlay.h"
#include "utils/UiFontUtils.h"

#include <gtest/gtest.h>
#include <imgui.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace shotlet {

class WindowsFontFallbackTest : public testing::Test {
protected:
    static constexpr ImWchar kChineseSampleChar = 0x4E2D; // '中'

    void SetUp() override {
        ClearChineseFontPathsOverrideForTest();
        for (const auto& path : GetChineseFontPaths()) {
            std::error_code ec;
            if (std::filesystem::is_regular_file(path, ec)) {
                m_validChineseFontPath = path;
                break;
            }
        }
        ASSERT_FALSE(m_validChineseFontPath.empty())
            << "Expected at least one Windows CJK system font to exist";

        const auto uniqueSuffix = std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        m_tempDir = std::filesystem::temp_directory_path() /
                    ("shotlet-font-fallback-" + uniqueSuffix);
        std::filesystem::create_directories(m_tempDir);

        // 构造带合法 "ttcf" 魔数但表结构损坏的文件，确保能通过 4 字节头部检查并由 ImGui 拒绝。
        m_malformedTtcfPath = (m_tempDir / "malformed.ttc").string();
        {
            std::vector<unsigned char> malformed(256, 0xFF);
            malformed[0] = 't';
            malformed[1] = 't';
            malformed[2] = 'c';
            malformed[3] = 'f';
            std::ofstream out(m_malformedTtcfPath, std::ios::binary);
            ASSERT_TRUE(out.is_open());
            out.write(reinterpret_cast<const char*>(malformed.data()),
                      static_cast<std::streamsize>(malformed.size()));
            ASSERT_TRUE(out.good());
        }

        // 构造超短截断的 "ttcf" 文件，验证 Debug 下也不会触发 ImGui 的 font_data_size > 100 断言。
        m_truncatedTtcfPath = (m_tempDir / "truncated.ttc").string();
        {
            const unsigned char truncated[16] = {'t', 't', 'c', 'f', 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0};
            std::ofstream out(m_truncatedTtcfPath, std::ios::binary);
            ASSERT_TRUE(out.is_open());
            out.write(reinterpret_cast<const char*>(truncated), sizeof(truncated));
            ASSERT_TRUE(out.good());
        }
    }

    void TearDown() override {
        ClearChineseFontPathsOverrideForTest();
        std::error_code ec;
        if (!m_tempDir.empty()) {
            std::filesystem::remove_all(m_tempDir, ec);
        }
    }

    struct ScopedImGuiContext {
        ImGuiContext* previous = nullptr;
        ImGuiContext* current = nullptr;

        ScopedImGuiContext() {
            previous = ImGui::GetCurrentContext();
            current = ImGui::CreateContext();
            ImGui::SetCurrentContext(current);
            ImGui::GetIO().IniFilename = nullptr;
        }
        ~ScopedImGuiContext() {
            if (current) {
                ImGui::DestroyContext(current);
            }
            ImGui::SetCurrentContext(previous);
        }
    };

    void InitOverlayFonts(ScreenOverlay& overlay, ImGuiIO& io, float uiScale = 1.0f) {
        overlay.InitializeImGuiFonts(io, uiScale);
    }

    ImFont* OverlayTooltipFont(const ScreenOverlay& overlay) const {
        return overlay.m_tooltipFont;
    }

    void InitEditorFonts(ImageEditor& editor, ImGuiIO& io, float uiScale = 1.0f) {
        editor.InitializeImGuiFonts(io, uiScale);
    }

    ImFont* EditorTooltipFont(const ImageEditor& editor) const {
        return editor.m_tooltipFont;
    }

    static const void* FontSourceData(const ImFont* font) {
        if (!font || font->Sources.empty()) {
            return nullptr;
        }
        return font->Sources[0]->FontData;
    }

    std::string m_validChineseFontPath;
    std::filesystem::path m_tempDir;
    std::string m_malformedTtcfPath;
    std::string m_truncatedTtcfPath;
};

TEST_F(WindowsFontFallbackTest, FastPathLoadsOnlyFirstWorkingFont) {
    SetChineseFontPathsOverrideForTest({m_validChineseFontPath, m_validChineseFontPath});

    const auto preloaded = GetCachedFontData();
    ASSERT_EQ(preloaded.size(), 1u);

    {
        ScopedImGuiContext ctx;
        ScreenOverlay overlay;
        auto& io = ImGui::GetIO();
        InitOverlayFonts(overlay, io);

        ASSERT_NE(io.FontDefault, nullptr);
        EXPECT_TRUE(io.FontDefault->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(io.FontDefault), preloaded[0]);

        ImFont* tooltip = OverlayTooltipFont(overlay);
        ASSERT_NE(tooltip, nullptr);
        EXPECT_TRUE(tooltip->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(tooltip), preloaded[0]);
    }
    EXPECT_EQ(GetCachedFontData().size(), 1u);

    {
        ScopedImGuiContext ctx;
        ImageEditor editor(ScreenOverlay::Config{}, std::shared_ptr<const ScrollImage>{}, nullptr);
        auto& io = ImGui::GetIO();
        InitEditorFonts(editor, io);

        ASSERT_NE(io.FontDefault, nullptr);
        EXPECT_TRUE(io.FontDefault->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(io.FontDefault), preloaded[0]);

        ImFont* tooltip = EditorTooltipFont(editor);
        ASSERT_NE(tooltip, nullptr);
        EXPECT_TRUE(tooltip->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(tooltip), preloaded[0]);
    }
    EXPECT_EQ(GetCachedFontData().size(), 1u);
}

TEST_F(WindowsFontFallbackTest, OverlayLoadsSecondFontOnDemandWhenFirstTtcIsMalformed) {
    SetChineseFontPathsOverrideForTest({
        m_malformedTtcfPath,
        m_validChineseFontPath,
        m_validChineseFontPath,
    });

    // 模拟 Application::Initialize 预加载：快路径仅读取第一个具备魔数的候选。
    ASSERT_EQ(GetCachedFontData().size(), 1u);

    {
        ScopedImGuiContext ctx;
        ScreenOverlay overlay;
        auto& io = ImGui::GetIO();
        InitOverlayFonts(overlay, io);

        const auto cached = GetCachedFontData();
        ASSERT_EQ(cached.size(), 2u);

        ASSERT_NE(io.FontDefault, nullptr);
        EXPECT_TRUE(io.FontDefault->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(io.FontDefault), cached[1]);

        ImFont* tooltip = OverlayTooltipFont(overlay);
        ASSERT_NE(tooltip, nullptr);
        EXPECT_TRUE(tooltip->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(tooltip), cached[1]);
    }

    // 随后创建的编辑器复用已按需加载的第二候选，不应再读取第三个候选。
    {
        ScopedImGuiContext ctx;
        ImageEditor editor(ScreenOverlay::Config{}, std::shared_ptr<const ScrollImage>{}, nullptr);
        auto& io = ImGui::GetIO();
        InitEditorFonts(editor, io);

        const auto cached = GetCachedFontData();
        ASSERT_EQ(cached.size(), 2u);

        ASSERT_NE(io.FontDefault, nullptr);
        EXPECT_TRUE(io.FontDefault->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(io.FontDefault), cached[1]);

        ImFont* tooltip = EditorTooltipFont(editor);
        ASSERT_NE(tooltip, nullptr);
        EXPECT_TRUE(tooltip->IsGlyphInFont(kChineseSampleChar));
        EXPECT_EQ(FontSourceData(tooltip), cached[1]);
    }
}

TEST_F(WindowsFontFallbackTest, EditorLoadsSecondFontOnDemandWhenFirstTtcIsMalformed) {
    SetChineseFontPathsOverrideForTest({
        m_malformedTtcfPath,
        m_validChineseFontPath,
        m_validChineseFontPath,
    });

    ASSERT_EQ(GetCachedFontData().size(), 1u);

    ScopedImGuiContext ctx;
    ImageEditor editor(ScreenOverlay::Config{}, std::shared_ptr<const ScrollImage>{}, nullptr);
    auto& io = ImGui::GetIO();
    InitEditorFonts(editor, io);

    const auto cached = GetCachedFontData();
    ASSERT_EQ(cached.size(), 2u);

    ASSERT_NE(io.FontDefault, nullptr);
    EXPECT_TRUE(io.FontDefault->IsGlyphInFont(kChineseSampleChar));
    EXPECT_EQ(FontSourceData(io.FontDefault), cached[1]);

    ImFont* tooltip = EditorTooltipFont(editor);
    ASSERT_NE(tooltip, nullptr);
    EXPECT_TRUE(tooltip->IsGlyphInFont(kChineseSampleChar));
    EXPECT_EQ(FontSourceData(tooltip), cached[1]);
}

TEST_F(WindowsFontFallbackTest, UiFontUtilsLoadsSecondFontOnDemandWhenFirstTtcIsMalformed) {
    SetChineseFontPathsOverrideForTest({
        m_malformedTtcfPath,
        m_validChineseFontPath,
        m_validChineseFontPath,
    });

    ASSERT_EQ(GetCachedFontData().size(), 1u);

    ScopedImGuiContext ctx;
    auto& io = ImGui::GetIO();
    ImFont* font = ImGuiUtils::AddUiFont(*io.Fonts, 16.0f);

    const auto cached = GetCachedFontData();
    ASSERT_EQ(cached.size(), 2u);
    ASSERT_NE(font, nullptr);
    EXPECT_TRUE(font->IsGlyphInFont(kChineseSampleChar));
    EXPECT_EQ(FontSourceData(font), cached[1]);
}

TEST_F(WindowsFontFallbackTest, AllMalformedCandidatesFallBackToDefaultFont) {
    SetChineseFontPathsOverrideForTest({
        m_malformedTtcfPath,
        m_truncatedTtcfPath,
    });

    {
        ScopedImGuiContext ctx;
        ScreenOverlay overlay;
        auto& io = ImGui::GetIO();
        InitOverlayFonts(overlay, io);

        ASSERT_NE(io.FontDefault, nullptr);
        EXPECT_EQ(OverlayTooltipFont(overlay), nullptr);
    }

    {
        ScopedImGuiContext ctx;
        ImageEditor editor(ScreenOverlay::Config{}, std::shared_ptr<const ScrollImage>{}, nullptr);
        auto& io = ImGui::GetIO();
        InitEditorFonts(editor, io);

        ASSERT_NE(io.FontDefault, nullptr);
        EXPECT_EQ(EditorTooltipFont(editor), nullptr);
    }
}

} // namespace shotlet
