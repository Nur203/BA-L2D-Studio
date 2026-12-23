#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ba::preview {

struct RgbaFrame {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba; // width * height * 4
};

// High-quality box/bilinear resizer producing a square dstSize x dstSize RGBA8 frame.
RgbaFrame downscaleSquareRgba(const uint8_t* srcRgba, int srcW, int srcH, int srcPitchBytes, int dstSize);

// Encodes a 1:1 JPEG guaranteed <= maxBytes (default ~980 KB).
bool encodeJpegUnderBudget(const RgbaFrame& src,
                           size_t maxBytes,
                           std::vector<uint8_t>& outJpeg,
                           std::string& outErr);

// Encodes an animated 1:1 GIF89a with adaptive resolution/palette/FPS fallback guaranteed <= maxBytes.
bool encodeGifUnderBudget(const std::vector<RgbaFrame>& srcFrames,
                          int captureFps,
                          size_t maxBytes,
                          std::vector<uint8_t>& outGif,
                          std::string& outErr);

// Standard RFC 4648 base64 encoder for inline WebView2 preview data URLs.
std::string base64Encode(const std::vector<uint8_t>& data);

} // namespace ba::preview
