#include "gfx/PreviewCaptureEncoder.h"

#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>

namespace ba::preview {

namespace {

struct Rgb {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

struct ColorBox {
    size_t begin = 0;
    size_t end = 0;
    uint8_t rMin = 255, rMax = 0;
    uint8_t gMin = 255, gMax = 0;
    uint8_t bMin = 255, bMax = 0;

    void recompute(const std::vector<Rgb>& samples) {
        rMin = gMin = bMin = 255;
        rMax = gMax = bMax = 0;
        for (size_t i = begin; i < end; ++i) {
            const Rgb& c = samples[i];
            if (c.r < rMin) rMin = c.r;
            if (c.r > rMax) rMax = c.r;
            if (c.g < gMin) gMin = c.g;
            if (c.g > gMax) gMax = c.g;
            if (c.b < bMin) bMin = c.b;
            if (c.b > bMax) bMax = c.b;
        }
    }

    int longestAxis() const {
        const int dr = static_cast<int>(rMax) - static_cast<int>(rMin);
        const int dg = static_cast<int>(gMax) - static_cast<int>(gMin);
        const int db = static_cast<int>(bMax) - static_cast<int>(bMin);
        if (dr >= dg && dr >= db) return 0;
        if (dg >= dr && dg >= db) return 1;
        return 2;
    }

    int maxRange() const {
        const int dr = static_cast<int>(rMax) - static_cast<int>(rMin);
        const int dg = static_cast<int>(gMax) - static_cast<int>(gMin);
        const int db = static_cast<int>(bMax) - static_cast<int>(bMin);
        return std::max({dr, dg, db});
    }
};

std::vector<Rgb> buildMedianCutPalette(const std::vector<RgbaFrame>& frames, int maxColors) {
    maxColors = std::clamp(maxColors, 16, 255);
    std::vector<Rgb> samples;
    // Collect up to ~32768 representative RGB samples across all frames
    size_t totalPx = 0;
    for (const auto& f : frames) totalPx += static_cast<size_t>(f.width) * static_cast<size_t>(f.height);
    const size_t stride = std::max<size_t>(1, totalPx / 32768u);
    samples.reserve(std::min<size_t>(totalPx, 36000u));

    size_t idx = 0;
    for (const auto& f : frames) {
        const size_t n = static_cast<size_t>(f.width) * static_cast<size_t>(f.height);
        for (size_t p = 0; p < n; ++p, ++idx) {
            if ((idx % stride) != 0) continue;
            const size_t off = p * 4u;
            samples.push_back(Rgb{f.rgba[off], f.rgba[off + 1], f.rgba[off + 2]});
        }
    }
    if (samples.empty()) {
        return {Rgb{0, 0, 0}};
    }

    std::vector<ColorBox> boxes;
    boxes.reserve(static_cast<size_t>(maxColors));
    ColorBox root{0, samples.size()};
    root.recompute(samples);
    boxes.push_back(root);

    while (static_cast<int>(boxes.size()) < maxColors) {
        int bestIdx = -1;
        int bestScore = -1;
        for (int i = 0; i < static_cast<int>(boxes.size()); ++i) {
            const auto& b = boxes[static_cast<size_t>(i)];
            if (b.end - b.begin < 2) continue;
            const int score = b.maxRange();
            if (score > bestScore) {
                bestScore = score;
                bestIdx = i;
            }
        }
        if (bestIdx < 0 || bestScore <= 1) break;

        ColorBox box = boxes[static_cast<size_t>(bestIdx)];
        const int axis = box.longestAxis();
        const size_t mid = box.begin + (box.end - box.begin) / 2;
        std::nth_element(samples.begin() + static_cast<ptrdiff_t>(box.begin),
                         samples.begin() + static_cast<ptrdiff_t>(mid),
                         samples.begin() + static_cast<ptrdiff_t>(box.end),
                         [axis](const Rgb& a, const Rgb& b) {
                             if (axis == 0) return a.r < b.r;
                             if (axis == 1) return a.g < b.g;
                             return a.b < b.b;
                         });

        ColorBox left{box.begin, mid};
        ColorBox right{mid, box.end};
        left.recompute(samples);
        right.recompute(samples);
        boxes[static_cast<size_t>(bestIdx)] = left;
        boxes.push_back(right);
    }

    std::vector<Rgb> palette;
    palette.reserve(boxes.size());
    for (const auto& b : boxes) {
        uint64_t sr = 0, sg = 0, sb = 0;
        const size_t cnt = std::max<size_t>(1, b.end - b.begin);
        for (size_t i = b.begin; i < b.end; ++i) {
            sr += samples[i].r;
            sg += samples[i].g;
            sb += samples[i].b;
        }
        palette.push_back(Rgb{
            static_cast<uint8_t>(sr / cnt),
            static_cast<uint8_t>(sg / cnt),
            static_cast<uint8_t>(sb / cnt)
        });
    }
    return palette;
}

// 5-bit RGB cube (32x32x32 = 32768 entries) -> O(1) nearest palette index
std::vector<uint8_t> buildPaletteLut(const std::vector<Rgb>& palette) {
    std::vector<uint8_t> lut(32u * 32u * 32u, 0u);
    const size_t pCount = palette.size();
    for (int r5 = 0; r5 < 32; ++r5) {
        const int r = (r5 << 3) | (r5 >> 2);
        for (int g5 = 0; g5 < 32; ++g5) {
            const int g = (g5 << 3) | (g5 >> 2);
            for (int b5 = 0; b5 < 32; ++b5) {
                const int b = (b5 << 3) | (b5 >> 2);
                int bestDist = std::numeric_limits<int>::max();
                uint8_t bestIdx = 0;
                for (size_t i = 0; i < pCount; ++i) {
                    const int dr = r - static_cast<int>(palette[i].r);
                    const int dg = g - static_cast<int>(palette[i].g);
                    const int db = b - static_cast<int>(palette[i].b);
                    const int d = dr * dr * 2 + dg * dg * 4 + db * db;
                    if (d < bestDist) {
                        bestDist = d;
                        bestIdx = static_cast<uint8_t>(i);
                        if (d == 0) break;
                    }
                }
                lut[static_cast<size_t>((r5 << 10) | (g5 << 5) | b5)] = bestIdx;
            }
        }
    }
    return lut;
}

class GifBitWriter {
public:
    explicit GifBitWriter(std::vector<uint8_t>& out) : m_out(out) {}

    void writeBits(uint32_t code, int numBits) {
        m_acc |= (code << m_bitCount);
        m_bitCount += numBits;
        while (m_bitCount >= 8) {
            m_block[m_blockLen++] = static_cast<uint8_t>(m_acc & 0xFFu);
            m_acc >>= 8;
            m_bitCount -= 8;
            if (m_blockLen == 255) flushBlock();
        }
    }

    void finish() {
        if (m_bitCount > 0) {
            m_block[m_blockLen++] = static_cast<uint8_t>(m_acc & 0xFFu);
            m_acc = 0;
            m_bitCount = 0;
        }
        flushBlock();
        m_out.push_back(0x00u); // block terminator
    }

private:
    void flushBlock() {
        if (m_blockLen == 0) return;
        m_out.push_back(static_cast<uint8_t>(m_blockLen));
        m_out.insert(m_out.end(), m_block, m_block + m_blockLen);
        m_blockLen = 0;
    }

    std::vector<uint8_t>& m_out;
    uint32_t m_acc = 0;
    int m_bitCount = 0;
    uint8_t m_block[255]{};
    int m_blockLen = 0;
};

void writeLzwSubBlocks(std::vector<uint8_t>& out, const uint8_t* indices, size_t count, int minCodeSize) {
    out.push_back(static_cast<uint8_t>(minCodeSize));
    const uint16_t clearCode = static_cast<uint16_t>(1u << minCodeSize);
    const uint16_t eoiCode = static_cast<uint16_t>(clearCode + 1u);

    // Open-addressed hash table for LZW (4096 max codes -> 8192 slots)
    constexpr int kHashSize = 8192;
    std::array<int32_t, kHashSize> keys;
    std::array<uint16_t, kHashSize> vals;
    keys.fill(-1);

    GifBitWriter bw(out);
    int codeSize = minCodeSize + 1;
    uint16_t nextCode = static_cast<uint16_t>(eoiCode + 1u);

    auto resetDict = [&]() {
        keys.fill(-1);
        codeSize = minCodeSize + 1;
        nextCode = static_cast<uint16_t>(eoiCode + 1u);
    };

    bw.writeBits(clearCode, codeSize);
    if (count == 0) {
        bw.writeBits(eoiCode, codeSize);
        bw.finish();
        return;
    }

    uint16_t prefix = indices[0];
    for (size_t i = 1; i < count; ++i) {
        const uint8_t k = indices[i];
        const int32_t combined = (static_cast<int32_t>(prefix) << 8) | static_cast<int32_t>(k);
        int slot = ((combined * 2654435761u) >> 19) & (kHashSize - 1);
        bool found = false;
        while (keys[static_cast<size_t>(slot)] != -1) {
            if (keys[static_cast<size_t>(slot)] == combined) {
                prefix = vals[static_cast<size_t>(slot)];
                found = true;
                break;
            }
            slot = (slot + 1) & (kHashSize - 1);
        }
        if (found) continue;

        bw.writeBits(prefix, codeSize);
        if (nextCode < 4096) {
            keys[static_cast<size_t>(slot)] = combined;
            vals[static_cast<size_t>(slot)] = nextCode++;
            if (nextCode > (1u << codeSize) && codeSize < 12) {
                ++codeSize;
            }
        } else {
            bw.writeBits(clearCode, codeSize);
            resetDict();
        }
        prefix = k;
    }

    bw.writeBits(prefix, codeSize);
    bw.writeBits(eoiCode, codeSize);
    bw.finish();
}

void writeU16(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}

bool encodeGifSinglePass(const std::vector<RgbaFrame>& frames,
                         int delayCs,
                         int maxColors,
                         int deltaThresh,
                         std::vector<uint8_t>& outGif) {
    outGif.clear();
    if (frames.empty()) return false;
    const int w = frames[0].width;
    const int h = frames[0].height;
    if (w <= 0 || h <= 0) return false;

    const std::vector<Rgb> palette = buildMedianCutPalette(frames, maxColors);
    const std::vector<uint8_t> lut = buildPaletteLut(palette);

    // Reserve transparent index at the end of the power-of-2 global color table
    const size_t neededEntries = palette.size() + 1u;
    int tableBits = 2;
    while ((size_t{1} << tableBits) < neededEntries && tableBits < 8) ++tableBits;
    const size_t tableSize = size_t{1} << tableBits;
    const uint8_t transpIdx = static_cast<uint8_t>(tableSize - 1u);

    outGif.reserve(256 * 1024);
    // Header: GIF89a
    const char hdr[6] = {'G', 'I', 'F', '8', '9', 'a'};
    outGif.insert(outGif.end(), hdr, hdr + 6);

    // Logical Screen Descriptor
    writeU16(outGif, static_cast<uint16_t>(w));
    writeU16(outGif, static_cast<uint16_t>(h));
    // Global color table flag (0x80) | color resolution 7 (0x70) | size (tableBits - 1)
    outGif.push_back(static_cast<uint8_t>(0x80u | 0x70u | static_cast<uint8_t>(tableBits - 1)));
    outGif.push_back(transpIdx); // background color index
    outGif.push_back(0x00u);     // pixel aspect ratio

    // Global Color Table
    for (size_t i = 0; i < tableSize; ++i) {
        if (i < palette.size()) {
            outGif.push_back(palette[i].r);
            outGif.push_back(palette[i].g);
            outGif.push_back(palette[i].b);
        } else {
            outGif.push_back(0);
            outGif.push_back(0);
            outGif.push_back(0);
        }
    }

    // Netscape 2.0 Application Extension (infinite loop)
    const uint8_t netscape[] = {
        0x21, 0xFF, 0x0B,
        'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0',
        0x03, 0x01, 0x00, 0x00, 0x00
    };
    outGif.insert(outGif.end(), netscape, netscape + sizeof(netscape));

    const int minCodeSize = std::max(2, tableBits);
    std::vector<uint8_t> prevIdx(static_cast<size_t>(w) * static_cast<size_t>(h), transpIdx);
    std::vector<uint8_t> curIdx(static_cast<size_t>(w) * static_cast<size_t>(h), 0u);
    std::vector<uint8_t> rectBuf;
    rectBuf.reserve(static_cast<size_t>(w) * static_cast<size_t>(h));

    for (size_t fi = 0; fi < frames.size(); ++fi) {
        const auto& fr = frames[fi];
        const size_t nPx = static_cast<size_t>(w) * static_cast<size_t>(h);
        if (fr.width != w || fr.height != h || fr.rgba.size() < nPx * 4u) continue;

        int minX = w, minY = h, maxX = -1, maxY = -1;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t p = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                const size_t off = p * 4u;
                const uint8_t r = fr.rgba[off];
                const uint8_t g = fr.rgba[off + 1];
                const uint8_t b = fr.rgba[off + 2];
                const uint8_t mapped = lut[static_cast<size_t>(((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3))];

                if (fi == 0) {
                    curIdx[p] = mapped;
                    prevIdx[p] = mapped;
                } else {
                    const uint8_t pOld = prevIdx[p];
                    bool same = (mapped == pOld);
                    if (!same && pOld < palette.size() && mapped < palette.size() && deltaThresh > 0) {
                        const Rgb& c0 = palette[pOld];
                        const Rgb& c1 = palette[mapped];
                        const int diff = std::abs(static_cast<int>(c0.r) - static_cast<int>(c1.r)) +
                                         std::abs(static_cast<int>(c0.g) - static_cast<int>(c1.g)) +
                                         std::abs(static_cast<int>(c0.b) - static_cast<int>(c1.b));
                        if (diff <= deltaThresh) same = true;
                    }
                    if (same) {
                        curIdx[p] = transpIdx;
                    } else {
                        curIdx[p] = mapped;
                        prevIdx[p] = mapped;
                        if (x < minX) minX = x;
                        if (x > maxX) maxX = x;
                        if (y < minY) minY = y;
                        if (y > maxY) maxY = y;
                    }
                }
            }
        }

        int rx = 0, ry = 0, rw = w, rh = h;
        bool useTransp = false;
        if (fi > 0) {
            useTransp = true;
            if (maxX < minX || maxY < minY) {
                rx = 0; ry = 0; rw = 1; rh = 1;
            } else {
                rx = minX; ry = minY;
                rw = maxX - minX + 1;
                rh = maxY - minY + 1;
            }
        }

        // Graphic Control Extension
        outGif.push_back(0x21u);
        outGif.push_back(0xF9u);
        outGif.push_back(0x04u);
        // Disposal method 1 (Do Not Dispose: 0x04) + transparency flag (0x01)
        outGif.push_back(static_cast<uint8_t>(0x04u | (useTransp ? 0x01u : 0x00u)));
        writeU16(outGif, static_cast<uint16_t>(std::max(2, delayCs)));
        outGif.push_back(transpIdx);
        outGif.push_back(0x00u);

        // Image Descriptor
        outGif.push_back(0x2Cu);
        writeU16(outGif, static_cast<uint16_t>(rx));
        writeU16(outGif, static_cast<uint16_t>(ry));
        writeU16(outGif, static_cast<uint16_t>(rw));
        writeU16(outGif, static_cast<uint16_t>(rh));
        outGif.push_back(0x00u); // no local color table, not interlaced

        rectBuf.clear();
        if (fi > 0 && (maxX < minX || maxY < minY)) {
            rectBuf.push_back(transpIdx);
        } else {
            rectBuf.resize(static_cast<size_t>(rw) * static_cast<size_t>(rh));
            for (int y = 0; y < rh; ++y) {
                const uint8_t* srcRow = curIdx.data() + static_cast<size_t>(ry + y) * static_cast<size_t>(w) + static_cast<size_t>(rx);
                std::memcpy(rectBuf.data() + static_cast<size_t>(y) * static_cast<size_t>(rw), srcRow, static_cast<size_t>(rw));
            }
        }

        writeLzwSubBlocks(outGif, rectBuf.data(), rectBuf.size(), minCodeSize);
    }

    outGif.push_back(0x3Bu); // GIF trailer
    return true;
}

void stbVecWriteCallback(void* context, void* data, int size) {
    if (!context || !data || size <= 0) return;
    auto* vec = static_cast<std::vector<uint8_t>*>(context);
    const auto* bytes = static_cast<const uint8_t*>(data);
    vec->insert(vec->end(), bytes, bytes + size);
}

} // namespace

RgbaFrame downscaleSquareRgba(const uint8_t* srcRgba, int srcW, int srcH, int srcPitchBytes, int dstSize) {
    RgbaFrame out;
    if (!srcRgba || srcW <= 0 || srcH <= 0 || dstSize <= 0) return out;
    out.width = dstSize;
    out.height = dstSize;
    out.rgba.resize(static_cast<size_t>(dstSize) * static_cast<size_t>(dstSize) * 4u);

    const float scaleX = static_cast<float>(srcW) / static_cast<float>(dstSize);
    const float scaleY = static_cast<float>(srcH) / static_cast<float>(dstSize);

    if (scaleX >= 1.0f && scaleY >= 1.0f) {
        // Box-filter area average for crisp downscaling
        for (int dy = 0; dy < dstSize; ++dy) {
            const float sy0 = static_cast<float>(dy) * scaleY;
            const float sy1 = static_cast<float>(dy + 1) * scaleY;
            const int iy0 = std::clamp(static_cast<int>(std::floor(sy0)), 0, srcH - 1);
            const int iy1 = std::clamp(static_cast<int>(std::ceil(sy1)) - 1, iy0, srcH - 1);
            for (int dx = 0; dx < dstSize; ++dx) {
                const float sx0 = static_cast<float>(dx) * scaleX;
                const float sx1 = static_cast<float>(dx + 1) * scaleX;
                const int ix0 = std::clamp(static_cast<int>(std::floor(sx0)), 0, srcW - 1);
                const int ix1 = std::clamp(static_cast<int>(std::ceil(sx1)) - 1, ix0, srcW - 1);
                uint32_t sr = 0, sg = 0, sb = 0, cnt = 0;
                for (int y = iy0; y <= iy1; ++y) {
                    const uint8_t* row = srcRgba + static_cast<size_t>(y) * static_cast<size_t>(srcPitchBytes);
                    for (int x = ix0; x <= ix1; ++x) {
                        const uint8_t* px = row + static_cast<size_t>(x) * 4u;
                        sr += px[0];
                        sg += px[1];
                        sb += px[2];
                        ++cnt;
                    }
                }
                const size_t dstOff = (static_cast<size_t>(dy) * static_cast<size_t>(dstSize) + static_cast<size_t>(dx)) * 4u;
                out.rgba[dstOff + 0] = static_cast<uint8_t>(sr / std::max(1u, cnt));
                out.rgba[dstOff + 1] = static_cast<uint8_t>(sg / std::max(1u, cnt));
                out.rgba[dstOff + 2] = static_cast<uint8_t>(sb / std::max(1u, cnt));
                out.rgba[dstOff + 3] = 255u;
            }
        }
    } else {
        // Bilinear upscale
        for (int dy = 0; dy < dstSize; ++dy) {
            const float fy = (static_cast<float>(dy) + 0.5f) * scaleY - 0.5f;
            const int y0 = std::clamp(static_cast<int>(std::floor(fy)), 0, srcH - 1);
            const int y1 = std::min(srcH - 1, y0 + 1);
            const float wy = std::clamp(fy - static_cast<float>(y0), 0.0f, 1.0f);
            const uint8_t* row0 = srcRgba + static_cast<size_t>(y0) * static_cast<size_t>(srcPitchBytes);
            const uint8_t* row1 = srcRgba + static_cast<size_t>(y1) * static_cast<size_t>(srcPitchBytes);
            for (int dx = 0; dx < dstSize; ++dx) {
                const float fx = (static_cast<float>(dx) + 0.5f) * scaleX - 0.5f;
                const int x0 = std::clamp(static_cast<int>(std::floor(fx)), 0, srcW - 1);
                const int x1 = std::min(srcW - 1, x0 + 1);
                const float wx = std::clamp(fx - static_cast<float>(x0), 0.0f, 1.0f);
                const uint8_t* p00 = row0 + static_cast<size_t>(x0) * 4u;
                const uint8_t* p10 = row0 + static_cast<size_t>(x1) * 4u;
                const uint8_t* p01 = row1 + static_cast<size_t>(x0) * 4u;
                const uint8_t* p11 = row1 + static_cast<size_t>(x1) * 4u;
                const size_t dstOff = (static_cast<size_t>(dy) * static_cast<size_t>(dstSize) + static_cast<size_t>(dx)) * 4u;
                for (int c = 0; c < 3; ++c) {
                    const float top = static_cast<float>(p00[c]) * (1.0f - wx) + static_cast<float>(p10[c]) * wx;
                    const float bot = static_cast<float>(p01[c]) * (1.0f - wx) + static_cast<float>(p11[c]) * wx;
                    const float val = top * (1.0f - wy) + bot * wy;
                    out.rgba[dstOff + c] = static_cast<uint8_t>(std::clamp(std::lround(val), 0l, 255l));
                }
                out.rgba[dstOff + 3] = 255u;
            }
        }
    }
    return out;
}

bool encodeJpegUnderBudget(const RgbaFrame& src,
                           size_t maxBytes,
                           std::vector<uint8_t>& outJpeg,
                           std::string& outErr) {
    outJpeg.clear();
    if (src.width <= 0 || src.height <= 0 || src.rgba.size() < static_cast<size_t>(src.width) * static_cast<size_t>(src.height) * 4u) {
        outErr = "Empty capture frame";
        return false;
    }

    const int sizes[] = {512, 420, 360};
    const int qualities[] = {92, 86, 80, 72, 62};
    for (int sz : sizes) {
        const RgbaFrame scaled = (src.width == sz && src.height == sz)
            ? src
            : downscaleSquareRgba(src.rgba.data(), src.width, src.height, src.width * 4, sz);
        std::vector<uint8_t> rgb(static_cast<size_t>(sz) * static_cast<size_t>(sz) * 3u);
        for (size_t i = 0, n = static_cast<size_t>(sz) * static_cast<size_t>(sz); i < n; ++i) {
            rgb[i * 3 + 0] = scaled.rgba[i * 4 + 0];
            rgb[i * 3 + 1] = scaled.rgba[i * 4 + 1];
            rgb[i * 3 + 2] = scaled.rgba[i * 4 + 2];
        }
        for (int q : qualities) {
            outJpeg.clear();
            if (stbi_write_jpg_to_func(stbVecWriteCallback, &outJpeg, sz, sz, 3, rgb.data(), q) != 0 &&
                !outJpeg.empty() && outJpeg.size() <= maxBytes) {
                return true;
            }
        }
    }
    if (!outJpeg.empty() && outJpeg.size() <= maxBytes) return true;
    outErr = "Failed to encode JPEG under 1 MB";
    return false;
}

bool encodeGifUnderBudget(const std::vector<RgbaFrame>& srcFrames,
                          int captureFps,
                          size_t maxBytes,
                          std::vector<uint8_t>& outGif,
                          std::string& outErr) {
    outGif.clear();
    if (srcFrames.empty()) {
        outErr = "No frames captured";
        return false;
    }
    const int baseFps = std::clamp(captureFps, 10, 30);

    struct GifTier {
        int size;
        int colors;
        int stride;
        int deltaThresh;
    };
    static constexpr GifTier kTiers15[] = {
        {448, 255, 1, 10},
        {400, 255, 1, 12},
        {360, 255, 1, 12},
        {360, 192, 1, 14},
        {320, 192, 1, 14},
        {320, 127, 1, 16},
        {280, 127, 1, 18},
        {240, 96,  1, 20},
    };
    static constexpr GifTier kTiers30[] = {
        {320, 192, 1, 10},
        {320, 127, 1, 12},
        {280, 127, 1, 14},
        {256, 96,  1, 16},
        {256, 96,  2, 14},
        {224, 64,  2, 16},
        {192, 64,  2, 20},
    };
    const GifTier* tiers = (baseFps <= 18) ? kTiers15 : kTiers30;
    const size_t tierCount = (baseFps <= 18)
        ? (sizeof(kTiers15) / sizeof(kTiers15[0]))
        : (sizeof(kTiers30) / sizeof(kTiers30[0]));

    for (size_t ti = 0; ti < tierCount; ++ti) {
        const auto& t = tiers[ti];
        std::vector<RgbaFrame> subset;
        subset.reserve((srcFrames.size() + static_cast<size_t>(t.stride) - 1u) / static_cast<size_t>(t.stride));
        for (size_t i = 0; i < srcFrames.size(); i += static_cast<size_t>(t.stride)) {
            const auto& f = srcFrames[i];
            if (f.width == t.size && f.height == t.size) {
                subset.push_back(f);
            } else {
                subset.push_back(downscaleSquareRgba(f.rgba.data(), f.width, f.height, f.width * 4, t.size));
            }
        }
        const float effFps = std::max(5.0f, static_cast<float>(baseFps) / static_cast<float>(t.stride));
        const int delayCs = std::max(3, static_cast<int>(std::lround(100.0f / effFps)));
        if (encodeGifSinglePass(subset, delayCs, t.colors, t.deltaThresh, outGif) &&
            !outGif.empty() && outGif.size() <= maxBytes) {
            return true;
        }
    }

    if (!outGif.empty() && outGif.size() <= maxBytes) return true;
    outErr = "Animated preview exceeded 1 MB budget";
    return false;
}

std::string base64Encode(const std::vector<uint8_t>& data) {
    static constexpr char kTbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2u) / 3u) * 4u);
    size_t i = 0;
    while (i + 2u < data.size()) {
        const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                           (static_cast<uint32_t>(data[i + 1]) << 8) |
                           static_cast<uint32_t>(data[i + 2]);
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        out.push_back(kTbl[(v >> 6) & 0x3Fu]);
        out.push_back(kTbl[v & 0x3Fu]);
        i += 3u;
    }
    if (i < data.size()) {
        const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                           ((i + 1u < data.size()) ? (static_cast<uint32_t>(data[i + 1]) << 8) : 0u);
        out.push_back(kTbl[(v >> 18) & 0x3Fu]);
        out.push_back(kTbl[(v >> 12) & 0x3Fu]);
        out.push_back((i + 1u < data.size()) ? kTbl[(v >> 6) & 0x3Fu] : '=');
        out.push_back('=');
    }
    return out;
}

} // namespace ba::preview
