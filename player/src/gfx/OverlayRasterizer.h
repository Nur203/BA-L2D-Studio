#pragma once

#include "core/CharacterConfig.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ba {

struct DebugHitboxRect;

struct RasterImage {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgba; // premultiplied RGBA8
};

struct SpeechBubbleStyle {
    std::string speaker;
    std::string style = "comic"; // "comic" or "clean"
    int tailSide = 0;            // -1=None (centered pill), 0=Left, 1=Right, 2=Top
    bool isPlana = false;        // speaker is Plana
    bool themeIsPlana = false;   // active theme is Plana
    bool isCloseUp = false;      // Classroom vs Close-Up proportions
    float dpiScale = 1.0f;
    float viewportW = 1920.0f;
};

class OverlayRasterizer {
public:
    OverlayRasterizer();
    ~OverlayRasterizer();

    OverlayRasterizer(const OverlayRasterizer&) = delete;
    OverlayRasterizer& operator=(const OverlayRasterizer&) = delete;

    bool init();
    void shutdown();

    static void computeSubtitlePreviewRect(float vpW,
                                           float vpH,
                                           const SubtitleStyleConfig& style,
                                           float& outX,
                                           float& outY,
                                           float& outW,
                                           float& outH);

    bool rasterizeSubtitle(float vpW,
                           float vpH,
                           const std::vector<std::string>& lines,
                           const SubtitleStyleConfig& style,
                           RasterImage& outImg,
                           float& outLeftPx,
                           float& outTopPx,
                           float& outDrawW,
                           float& outDrawH) const;

    bool rasterizeCornerHud(const std::string& text, RasterImage& outImg) const;

    bool rasterizeSpeechBubble(const std::string& text,
                               const SpeechBubbleStyle& style,
                               RasterImage& outImg,
                               float& outTipOffsetX,
                               float& outTipOffsetY) const;

    bool rasterizeDebugHitboxes(float vpW,
                                float vpH,
                                const std::vector<DebugHitboxRect>& boxes,
                                bool editMode,
                                const std::string& activeKey,
                                int activeHandle,
                                const SubtitleStyleConfig* subStyle,
                                bool subActive,
                                RasterImage& outImg) const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace ba
