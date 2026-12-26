#include "gfx/OverlayRasterizer.h"
#include "spine/TouchPhysics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ba {

namespace {

struct ColorF {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
};

struct FontFace {
    std::vector<uint8_t> data;
    stbtt_fontinfo info{};
    bool loaded = false;
};

std::filesystem::path getExecutableDir() {
#ifdef _WIN32
    wchar_t buf[32768]{};
    const DWORD len = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (len > 0 && len < std::size(buf)) {
        return std::filesystem::path(buf).parent_path();
    }
#else
    char buf[4096]{};
    const ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        return std::filesystem::path(buf).parent_path();
    }
#endif
    return {};
}

bool loadFontFile(const std::filesystem::path& path, FontFace& out) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamsize sz = f.tellg();
    if (sz <= 0 || sz > 64 * 1024 * 1024) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.seekg(0, std::ios::beg);
    if (!f.read(reinterpret_cast<char*>(buf.data()), sz)) return false;

    const int offset = stbtt_GetFontOffsetForIndex(buf.data(), 0);
    if (offset < 0) return false;
    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, buf.data(), offset)) return false;

    out.data = std::move(buf);
    out.info = info;
    out.loaded = true;
    return true;
}

std::vector<uint32_t> decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    const size_t limit = std::min<size_t>(s.size(), 2048);
    out.reserve(limit);
    size_t i = 0;
    while (i < limit) {
        const uint8_t c = static_cast<uint8_t>(s[i]);
        uint32_t cp = 0;
        size_t extra = 0;
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0) {
            cp = c & 0x1Fu;
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            cp = c & 0x0Fu;
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            cp = c & 0x07u;
            extra = 3;
        } else {
            ++i;
            continue;
        }
        if (i + extra >= limit) break;
        bool valid = true;
        for (size_t k = 1; k <= extra; ++k) {
            const uint8_t cc = static_cast<uint8_t>(s[i + k]);
            if ((cc & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            cp = (cp << 6) | (cc & 0x3Fu);
        }
        if (valid) out.push_back(cp);
        i += extra + 1;
    }
    return out;
}

bool isCjkOrBreakable(uint32_t cp) {
    return (cp >= 0x2E80u && cp <= 0x9FFFu) ||
           (cp >= 0xAC00u && cp <= 0xD7AFu) ||
           (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xFF00u && cp <= 0xFFEFu);
}

inline uint8_t floatToByte(float v) {
    return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(v * 255.0f)), 0, 255));
}

inline void blendPixelPremul(uint8_t* dst, const ColorF& c, float cov) {
    const float sa = std::clamp(c.a * cov, 0.0f, 1.0f);
    if (sa <= 0.0f) return;
    const float sr = c.r * sa;
    const float sg = c.g * sa;
    const float sb = c.b * sa;
    const float invSa = 1.0f - sa;
    constexpr float kInv255 = 1.0f / 255.0f;
    const float dr = static_cast<float>(dst[0]) * kInv255;
    const float dg = static_cast<float>(dst[1]) * kInv255;
    const float db = static_cast<float>(dst[2]) * kInv255;
    const float da = static_cast<float>(dst[3]) * kInv255;
    dst[0] = floatToByte(sr + dr * invSa);
    dst[1] = floatToByte(sg + dg * invSa);
    dst[2] = floatToByte(sb + db * invSa);
    dst[3] = floatToByte(sa + da * invSa);
}

inline float sdRoundedBox(float px, float py, float bx, float by, float r) {
    const float qx = std::fabs(px) - bx + r;
    const float qy = std::fabs(py) - by + r;
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

void fillRoundedRect(RasterImage& img, float x, float y, float w, float h, float r, const ColorF& c) {
    if (w <= 0.0f || h <= 0.0f || img.width == 0 || img.height == 0) return;
    const float rad = std::clamp(r, 0.0f, std::min(w, h) * 0.5f);
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float bx = w * 0.5f;
    const float by = h * 0.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(x - 1.0f)));
    const int y0 = std::max(0, static_cast<int>(std::floor(y - 1.0f)));
    const int x1 = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(x + w + 1.0f)));
    const int y1 = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(y + h + 1.0f)));
    for (int py = y0; py <= y1; ++py) {
        const float dy = (static_cast<float>(py) + 0.5f) - cy;
        uint8_t* row = img.rgba.data() + static_cast<size_t>(py) * img.width * 4u;
        for (int px = x0; px <= x1; ++px) {
            const float dx = (static_cast<float>(px) + 0.5f) - cx;
            const float d = sdRoundedBox(dx, dy, bx, by, rad);
            const float cov = std::clamp(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) blendPixelPremul(row + static_cast<size_t>(px) * 4u, c, cov);
        }
    }
}

void strokeRoundedRect(RasterImage& img, float x, float y, float w, float h, float r, float thickness, const ColorF& c) {
    if (w <= 0.0f || h <= 0.0f || thickness <= 0.0f || img.width == 0 || img.height == 0) return;
    const float rad = std::clamp(r, 0.0f, std::min(w, h) * 0.5f);
    const float halfT = thickness * 0.5f;
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float bx = w * 0.5f;
    const float by = h * 0.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(x - halfT - 1.5f)));
    const int y0 = std::max(0, static_cast<int>(std::floor(y - halfT - 1.5f)));
    const int x1 = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(x + w + halfT + 1.5f)));
    const int y1 = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(y + h + halfT + 1.5f)));
    for (int py = y0; py <= y1; ++py) {
        const float dy = (static_cast<float>(py) + 0.5f) - cy;
        uint8_t* row = img.rgba.data() + static_cast<size_t>(py) * img.width * 4u;
        for (int px = x0; px <= x1; ++px) {
            const float dx = (static_cast<float>(px) + 0.5f) - cx;
            const float d = std::fabs(sdRoundedBox(dx, dy, bx, by, rad)) - halfT;
            const float cov = std::clamp(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) blendPixelPremul(row + static_cast<size_t>(px) * 4u, c, cov);
        }
    }
}

void drawRotatedRect(RasterImage& img,
                     float cx,
                     float cy,
                     float halfW,
                     float halfH,
                     float angleRad,
                     bool fill,
                     const ColorF& fillCol,
                     float strokeWidth,
                     const ColorF& strokeCol) {
    if (halfW <= 0.0f || halfH <= 0.0f || img.width == 0 || img.height == 0) return;
    const float ca = std::cos(angleRad);
    const float sa = std::sin(angleRad);
    const float halfT = strokeWidth * 0.5f;
    const float extX = std::fabs(ca) * (halfW + halfT) + std::fabs(sa) * (halfH + halfT) + 2.0f;
    const float extY = std::fabs(sa) * (halfW + halfT) + std::fabs(ca) * (halfH + halfT) + 2.0f;
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - extX)));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - extY)));
    const int x1 = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(cx + extX)));
    const int y1 = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(cy + extY)));
    for (int py = y0; py <= y1; ++py) {
        const float wy = (static_cast<float>(py) + 0.5f) - cy;
        uint8_t* row = img.rgba.data() + static_cast<size_t>(py) * img.width * 4u;
        for (int px = x0; px <= x1; ++px) {
            const float wx = (static_cast<float>(px) + 0.5f) - cx;
            // Rotate by -angleRad into box local frame
            const float lx = wx * ca + wy * sa;
            const float ly = -wx * sa + wy * ca;
            const float d = sdRoundedBox(lx, ly, halfW, halfH, 0.0f);
            if (fill) {
                const float covF = std::clamp(0.5f - d, 0.0f, 1.0f);
                if (covF > 0.0f) blendPixelPremul(row + static_cast<size_t>(px) * 4u, fillCol, covF);
            }
            if (strokeWidth > 0.0f) {
                const float covS = std::clamp(0.5f - (std::fabs(d) - halfT), 0.0f, 1.0f);
                if (covS > 0.0f) blendPixelPremul(row + static_cast<size_t>(px) * 4u, strokeCol, covS);
            }
        }
    }
}

void drawLineSegment(RasterImage& img,
                     float ax,
                     float ay,
                     float bx,
                     float by,
                     float thickness,
                     const ColorF& c) {
    if (thickness <= 0.0f || img.width == 0 || img.height == 0) return;
    const float halfT = thickness * 0.5f;
    const float pad = halfT + 1.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(std::min(ax, bx) - pad)));
    const int y0 = std::max(0, static_cast<int>(std::floor(std::min(ay, by) - pad)));
    const int x1 = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(std::max(ax, bx) + pad)));
    const int y1 = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(std::max(ay, by) + pad)));
    const float vx = bx - ax;
    const float vy = by - ay;
    const float lenSq = vx * vx + vy * vy;
    for (int py = y0; py <= y1; ++py) {
        const float ppy = static_cast<float>(py) + 0.5f;
        uint8_t* row = img.rgba.data() + static_cast<size_t>(py) * img.width * 4u;
        for (int px = x0; px <= x1; ++px) {
            const float ppx = static_cast<float>(px) + 0.5f;
            float t = 0.0f;
            if (lenSq > 1e-6f) {
                t = std::clamp(((ppx - ax) * vx + (ppy - ay) * vy) / lenSq, 0.0f, 1.0f);
            }
            const float dx = ppx - (ax + vx * t);
            const float dy = ppy - (ay + vy * t);
            const float d = std::sqrt(dx * dx + dy * dy) - halfT;
            const float cov = std::clamp(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) blendPixelPremul(row + static_cast<size_t>(px) * 4u, c, cov);
        }
    }
}

void drawDashedLine(RasterImage& img,
                    float ax,
                    float ay,
                    float bx,
                    float by,
                    float thickness,
                    float dashLen,
                    float gapLen,
                    const ColorF& c) {
    const float dx = bx - ax;
    const float dy = by - ay;
    const float total = std::sqrt(dx * dx + dy * dy);
    if (total <= 1e-3f) return;
    const float ux = dx / total;
    const float uy = dy / total;
    const float period = dashLen + gapLen;
    for (float pos = 0.0f; pos < total; pos += period) {
        const float segEnd = std::min(pos + dashLen, total);
        drawLineSegment(img, ax + ux * pos, ay + uy * pos, ax + ux * segEnd, ay + uy * segEnd, thickness, c);
    }
}

void fillCircle(RasterImage& img, float cx, float cy, float radius, const ColorF& c) {
    if (radius <= 0.0f || img.width == 0 || img.height == 0) return;
    const float pad = radius + 1.5f;
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - pad)));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - pad)));
    const int x1 = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(cx + pad)));
    const int y1 = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(cy + pad)));
    for (int py = y0; py <= y1; ++py) {
        const float dy = (static_cast<float>(py) + 0.5f) - cy;
        uint8_t* row = img.rgba.data() + static_cast<size_t>(py) * img.width * 4u;
        for (int px = x0; px <= x1; ++px) {
            const float dx = (static_cast<float>(px) + 0.5f) - cx;
            const float d = std::sqrt(dx * dx + dy * dy) - radius;
            const float cov = std::clamp(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) blendPixelPremul(row + static_cast<size_t>(px) * 4u, c, cov);
        }
    }
}

void boxBlurAlpha3Pass(std::vector<uint8_t>& buf, uint32_t w, uint32_t h, int radius) {
    if (radius <= 0 || w == 0 || h == 0) return;
    std::vector<uint8_t> tmp(buf.size(), 0);
    const int win = radius * 2 + 1;
    const int wi = static_cast<int>(w);
    const int hi = static_cast<int>(h);

    for (int pass = 0; pass < 3; ++pass) {
        // Horizontal pass: buf -> tmp
        for (int y = 0; y < hi; ++y) {
            const uint8_t* src = buf.data() + static_cast<size_t>(y) * w;
            uint8_t* dst = tmp.data() + static_cast<size_t>(y) * w;
            int sum = 0;
            for (int k = -radius; k <= radius; ++k) {
                sum += src[std::clamp(k, 0, wi - 1)];
            }
            for (int x = 0; x < wi; ++x) {
                dst[x] = static_cast<uint8_t>((sum + (win / 2)) / win);
                const int xOut = std::clamp(x - radius, 0, wi - 1);
                const int xIn = std::clamp(x + radius + 1, 0, wi - 1);
                sum += static_cast<int>(src[xIn]) - static_cast<int>(src[xOut]);
            }
        }
        // Vertical pass: tmp -> buf
        for (int x = 0; x < wi; ++x) {
            int sum = 0;
            for (int k = -radius; k <= radius; ++k) {
                sum += tmp[static_cast<size_t>(std::clamp(k, 0, hi - 1)) * w + static_cast<size_t>(x)];
            }
            for (int y = 0; y < hi; ++y) {
                buf[static_cast<size_t>(y) * w + static_cast<size_t>(x)] =
                    static_cast<uint8_t>((sum + (win / 2)) / win);
                const int yOut = std::clamp(y - radius, 0, hi - 1);
                const int yIn = std::clamp(y + radius + 1, 0, hi - 1);
                sum += static_cast<int>(tmp[static_cast<size_t>(yIn) * w + static_cast<size_t>(x)]) -
                       static_cast<int>(tmp[static_cast<size_t>(yOut) * w + static_cast<size_t>(x)]);
            }
        }
    }
}

} // namespace

struct OverlayRasterizer::Impl {
    FontFace primary;
    FontFace cjk;
    FontFace bubbleRegular;
    FontFace bubbleBold;

    struct ResolvedGlyph {
        const FontFace* face = nullptr;
        int glyph = 0;
        float scale = 0.0f;
    };

    const FontFace* defaultFace(const FontFace* pref = nullptr) const {
        if (pref && pref->loaded) return pref;
        if (primary.loaded) return &primary;
        if (cjk.loaded) return &cjk;
        return nullptr;
    }

    ResolvedGlyph resolveGlyph(uint32_t cp, float fontSize, const FontFace* pref = nullptr) const {
        if (pref && pref->loaded) {
            const int g = stbtt_FindGlyphIndex(&pref->info, static_cast<int>(cp));
            if (g != 0) {
                return {pref, g, stbtt_ScaleForMappingEmToPixels(&pref->info, fontSize)};
            }
        }
        if (primary.loaded) {
            const int g = stbtt_FindGlyphIndex(&primary.info, static_cast<int>(cp));
            if (g != 0) {
                return {&primary, g, stbtt_ScaleForMappingEmToPixels(&primary.info, fontSize)};
            }
        }
        if (cjk.loaded) {
            const int g = stbtt_FindGlyphIndex(&cjk.info, static_cast<int>(cp));
            if (g != 0) {
                return {&cjk, g, stbtt_ScaleForMappingEmToPixels(&cjk.info, fontSize)};
            }
        }
        if (const FontFace* df = defaultFace(pref)) {
            return {df, 0, stbtt_ScaleForMappingEmToPixels(&df->info, fontSize)};
        }
        return {};
    }

    void fontMetrics(float fontSize, float& ascentPx, float& descentPx, const FontFace* pref = nullptr) const {
        const FontFace* df = defaultFace(pref);
        if (!df) {
            ascentPx = fontSize * 0.8f;
            descentPx = fontSize * 0.2f;
            return;
        }
        const float scale = stbtt_ScaleForMappingEmToPixels(&df->info, fontSize);
        int asc = 0, desc = 0, lg = 0;
        stbtt_GetFontVMetrics(&df->info, &asc, &desc, &lg);
        ascentPx = static_cast<float>(asc) * scale;
        descentPx = static_cast<float>(-desc) * scale;
    }

    float measureCodepoints(const std::vector<uint32_t>& cps, float fontSize, const FontFace* pref = nullptr) const {
        if (!defaultFace(pref) || cps.empty()) return 0.0f;
        float x = 0.0f;
        const FontFace* prevFace = nullptr;
        int prevGlyph = 0;
        for (uint32_t cp : cps) {
            const ResolvedGlyph rg = resolveGlyph(cp, fontSize, pref);
            if (!rg.face) continue;
            if (prevFace == rg.face && prevGlyph != 0 && rg.glyph != 0) {
                x += static_cast<float>(stbtt_GetGlyphKernAdvance(&rg.face->info, prevGlyph, rg.glyph)) * rg.scale;
            }
            int adv = 0, lsb = 0;
            stbtt_GetGlyphHMetrics(&rg.face->info, rg.glyph, &adv, &lsb);
            x += static_cast<float>(adv) * rg.scale;
            prevFace = rg.face;
            prevGlyph = rg.glyph;
        }
        return x;
    }

    std::vector<std::vector<uint32_t>> wrapCodepoints(const std::vector<uint32_t>& cps,
                                                      float fontSize,
                                                      float maxWidth,
                                                      const FontFace* pref = nullptr) const {
        std::vector<std::vector<uint32_t>> lines;
        if (cps.empty()) return lines;
        if (!defaultFace(pref) || maxWidth <= 1.0f) {
            lines.push_back(cps);
            return lines;
        }

        std::vector<uint32_t> cur;
        float curW = 0.0f;
        size_t i = 0;
        while (i < cps.size()) {
            if (cps[i] == '\n') {
                lines.push_back(std::move(cur));
                cur.clear();
                curW = 0.0f;
                ++i;
                continue;
            }
            if (cps[i] == '\r') {
                ++i;
                continue;
            }

            // Build next token: whitespace, single CJK char, or ASCII word
            size_t tokStart = i;
            if (cps[i] == ' ' || cps[i] == '\t') {
                ++i;
            } else if (isCjkOrBreakable(cps[i])) {
                ++i;
            } else {
                while (i < cps.size() && cps[i] != ' ' && cps[i] != '\t' &&
                       cps[i] != '\n' && cps[i] != '\r' && !isCjkOrBreakable(cps[i])) {
                    ++i;
                }
            }

            std::vector<uint32_t> tok(cps.begin() + static_cast<ptrdiff_t>(tokStart),
                                      cps.begin() + static_cast<ptrdiff_t>(i));
            const float tokW = measureCodepoints(tok, fontSize, pref);

            if (!cur.empty() && curW + tokW > maxWidth) {
                while (!cur.empty() && (cur.back() == ' ' || cur.back() == '\t')) cur.pop_back();
                lines.push_back(std::move(cur));
                cur.clear();
                curW = 0.0f;
                if (tok.size() == 1 && (tok[0] == ' ' || tok[0] == '\t')) continue;
            }

            if (cur.empty() && tokW > maxWidth && tok.size() > 1) {
                for (uint32_t cp : tok) {
                    const float cw = measureCodepoints({cp}, fontSize, pref);
                    if (!cur.empty() && curW + cw > maxWidth) {
                        lines.push_back(std::move(cur));
                        cur.clear();
                        curW = 0.0f;
                    }
                    cur.push_back(cp);
                    curW += cw;
                }
            } else {
                cur.insert(cur.end(), tok.begin(), tok.end());
                curW += tokW;
            }
        }
        if (!cur.empty()) lines.push_back(std::move(cur));
        return lines;
    }

    template <typename PlotFn>
    void rasterizeRun(const std::vector<uint32_t>& cps,
                      float fontSize,
                      float startX,
                      float baselineY,
                      PlotFn&& plot,
                      const FontFace* pref = nullptr) const {
        if (!defaultFace(pref) || cps.empty()) return;
        float x = startX;
        const FontFace* prevFace = nullptr;
        int prevGlyph = 0;
        std::vector<uint8_t> glyphBuf;

        for (uint32_t cp : cps) {
            const ResolvedGlyph rg = resolveGlyph(cp, fontSize, pref);
            if (!rg.face) continue;
            if (prevFace == rg.face && prevGlyph != 0 && rg.glyph != 0) {
                x += static_cast<float>(stbtt_GetGlyphKernAdvance(&rg.face->info, prevGlyph, rg.glyph)) * rg.scale;
            }

            int adv = 0, lsb = 0;
            stbtt_GetGlyphHMetrics(&rg.face->info, rg.glyph, &adv, &lsb);

            const float fx = std::floor(x);
            const float shiftX = x - fx;
            int ix0 = 0, iy0 = 0, ix1 = 0, iy1 = 0;
            stbtt_GetGlyphBitmapBoxSubpixel(&rg.face->info, rg.glyph, rg.scale, rg.scale, shiftX, 0.0f,
                                            &ix0, &iy0, &ix1, &iy1);
            const int gw = ix1 - ix0;
            const int gh = iy1 - iy0;
            if (gw > 0 && gh > 0) {
                glyphBuf.assign(static_cast<size_t>(gw) * static_cast<size_t>(gh), 0);
                stbtt_MakeGlyphBitmapSubpixel(&rg.face->info, glyphBuf.data(), gw, gh, gw,
                                              rg.scale, rg.scale, shiftX, 0.0f, rg.glyph);
                const int dstX0 = static_cast<int>(fx) + ix0;
                const int dstY0 = static_cast<int>(std::lround(baselineY)) + iy0;
                for (int gy = 0; gy < gh; ++gy) {
                    const uint8_t* gRow = glyphBuf.data() + static_cast<size_t>(gy) * static_cast<size_t>(gw);
                    for (int gx = 0; gx < gw; ++gx) {
                        const uint8_t a = gRow[gx];
                        if (a > 0) plot(dstX0 + gx, dstY0 + gy, a);
                    }
                }
            }

            x += static_cast<float>(adv) * rg.scale;
            prevFace = rg.face;
            prevGlyph = rg.glyph;
        }
    }

    void drawTextRgba(RasterImage& img,
                      const std::vector<uint32_t>& cps,
                      float fontSize,
                      float x,
                      float baselineY,
                      const ColorF& c,
                      const FontFace* pref = nullptr) const {
        const int wi = static_cast<int>(img.width);
        const int hi = static_cast<int>(img.height);
        rasterizeRun(cps, fontSize, x, baselineY, [&](int px, int py, uint8_t covByte) {
            if (px < 0 || py < 0 || px >= wi || py >= hi) return;
            uint8_t* dst = img.rgba.data() + (static_cast<size_t>(py) * img.width + static_cast<size_t>(px)) * 4u;
            blendPixelPremul(dst, c, static_cast<float>(covByte) * (1.0f / 255.0f));
        }, pref);
    }

    void drawTextCentered(RasterImage& img,
                          const std::string& text,
                          float fontSize,
                          float rectX,
                          float rectY,
                          float rectW,
                          float rectH,
                          const ColorF& c) const {
        const std::vector<uint32_t> cps = decodeUtf8(text);
        if (cps.empty()) return;
        const float tw = measureCodepoints(cps, fontSize);
        float asc = 0.0f, desc = 0.0f;
        fontMetrics(fontSize, asc, desc);
        const float startX = rectX + (rectW - tw) * 0.5f;
        const float baselineY = rectY + (rectH + asc - desc) * 0.5f;
        drawTextRgba(img, cps, fontSize, startX, baselineY, c);
    }
};

OverlayRasterizer::OverlayRasterizer() : m_impl(std::make_unique<Impl>()) {}
OverlayRasterizer::~OverlayRasterizer() = default;

bool OverlayRasterizer::init() {
    if (!m_impl) m_impl = std::make_unique<Impl>();
    m_impl->primary = {};
    m_impl->cjk = {};
    m_impl->bubbleRegular = {};
    m_impl->bubbleBold = {};

    const std::filesystem::path exeDir = getExecutableDir();
    if (!exeDir.empty()) {
        const std::filesystem::path bundledCandidates[] = {
            exeDir / "assets" / "fonts" / "NotoSans-Medium.ttf",
            exeDir / "NotoSans-Medium.ttf",
            exeDir / ".." / "assets" / "fonts" / "NotoSans-Medium.ttf",
            exeDir / ".." / ".." / "assets" / "fonts" / "NotoSans-Medium.ttf",
            exeDir / ".." / ".." / ".." / "player" / "assets" / "fonts" / "NotoSans-Medium.ttf"
        };
        for (const auto& candidate : bundledCandidates) {
            if (loadFontFile(candidate, m_impl->primary)) break;
        }
    }

#ifdef _WIN32
    constexpr const char* kPrimaryPaths[] = {
        "C:\\Windows\\Fonts\\NotoSans-Medium.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf"
    };
    constexpr const char* kCjkPaths[] = {
        "C:\\Windows\\Fonts\\meiryo.ttc",
        "C:\\Windows\\Fonts\\YuGothM.ttc",
        "C:\\Windows\\Fonts\\msgothic.ttc"
    };
#else
    constexpr const char* kPrimaryPaths[] = {
        "/usr/share/fonts/noto/NotoSans-Medium.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Medium.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Medium.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };
    constexpr const char* kCjkPaths[] = {
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc"
    };
#endif

    if (!m_impl->primary.loaded) {
        for (const char* p : kPrimaryPaths) {
            if (loadFontFile(std::filesystem::path(p), m_impl->primary)) break;
        }
    }
    for (const char* p : kCjkPaths) {
        if (loadFontFile(p, m_impl->cjk)) break;
    }
#ifdef _WIN32
    if (!loadFontFile("C:\\Windows\\Fonts\\segoeui.ttf", m_impl->bubbleRegular)) {
        loadFontFile("C:\\Windows\\Fonts\\malgun.ttf", m_impl->bubbleRegular);
    }
    loadFontFile("C:\\Windows\\Fonts\\segoeuib.ttf", m_impl->bubbleBold);
#endif
    return m_impl->primary.loaded || m_impl->cjk.loaded;
}

void OverlayRasterizer::shutdown() {
    if (m_impl) {
        m_impl->primary = {};
        m_impl->cjk = {};
        m_impl->bubbleRegular = {};
        m_impl->bubbleBold = {};
    }
}

void OverlayRasterizer::computeSubtitlePreviewRect(float vpW,
                                                   float vpH,
                                                   const SubtitleStyleConfig& style,
                                                   float& outX,
                                                   float& outY,
                                                   float& outW,
                                                   float& outH) {
    const float refScale = std::clamp(std::min(vpW / 1920.0f, vpH / 1080.0f), 0.5f, 2.0f);
    const float fontSize = std::max(12.0f, std::round(style.size * refScale));
    const float lineHeight = fontSize * 1.42f;
    const float leftPx = (style.posX * 0.01f) * vpW;
    const float bottomPx = (style.posY * 0.01f) * vpH;
    const float maxWidthPx = std::max(280.0f, std::max(0.20f, 1.0f - (style.posX * 2.0f) * 0.01f) * vpW);
    const float boxW = std::clamp(std::max(340.0f, fontSize * 16.0f), 280.0f, maxWidthPx);
    const float boxH = std::max(46.0f, std::ceil(lineHeight * 1.5f + 16.0f));
    outX = std::clamp(leftPx, 4.0f, std::max(4.0f, vpW - boxW - 4.0f));
    outY = std::clamp(vpH - bottomPx - boxH, 4.0f, std::max(4.0f, vpH - boxH - 4.0f));
    outW = boxW;
    outH = boxH;
}

bool OverlayRasterizer::rasterizeSubtitle(float vpW,
                                          float vpH,
                                          const std::vector<std::string>& lines,
                                          const SubtitleStyleConfig& style,
                                          RasterImage& outImg,
                                          float& outLeftPx,
                                          float& outTopPx,
                                          float& outDrawW,
                                          float& outDrawH) const {
    if (!m_impl || !m_impl->defaultFace() || lines.empty()) return false;

    const float refScale = std::clamp(std::min(vpW / 1920.0f, vpH / 1080.0f), 0.5f, 2.0f);
    const float fontSize = std::max(12.0f, std::round(style.size * refScale));
    const float lineHeight = fontSize * 1.42f;
    const float leftPx = (style.posX * 0.01f) * vpW;
    const float bottomPx = (style.posY * 0.01f) * vpH;
    const float maxWidthPx = std::max(280.0f, std::max(0.20f, 1.0f - (style.posX * 2.0f) * 0.01f) * vpW);
    const float minHeightPx = std::ceil(lineHeight * 2.0f + 16.0f);
    constexpr float kPadX = 12.0f;
    constexpr float kPadY = 8.0f;
    const float gapPx = fontSize * 0.35f;
    constexpr float kLineGapPx = 4.0f;
    constexpr float kShadowPad = 20.0f;

    const std::vector<uint32_t> dashCps = {0x2014u};
    const float dashW = std::ceil(m_impl->measureCodepoints(dashCps, fontSize));
    const float textWrapW = std::max(80.0f, maxWidthPx - 2.0f * kPadX - dashW - gapPx);

    struct LaidOutBlock {
        std::vector<std::vector<uint32_t>> sublines;
        float height = 0.0f;
    };
    std::vector<LaidOutBlock> blocks;
    float contentH = 0.0f;
    float maxLineW = 0.0f;

    const size_t count = std::min<size_t>(2, lines.size());
    for (size_t i = 0; i < count; ++i) {
        const std::vector<uint32_t> cps = decodeUtf8(lines[i]);
        if (cps.empty()) continue;
        std::vector<std::vector<uint32_t>> wrapped = m_impl->wrapCodepoints(cps, fontSize, textWrapW);
        if (wrapped.empty()) continue;
        float blockMaxW = 0.0f;
        for (const auto& sub : wrapped) {
            blockMaxW = std::max(blockMaxW, m_impl->measureCodepoints(sub, fontSize));
        }
        const float lh = std::max(lineHeight, static_cast<float>(wrapped.size()) * lineHeight);
        maxLineW = std::max(maxLineW, dashW + gapPx + blockMaxW);
        contentH += lh;
        if (!blocks.empty()) contentH += kLineGapPx;
        blocks.push_back({std::move(wrapped), lh});
    }
    if (blocks.empty()) return false;

    const float wrapperW = std::clamp(maxLineW + 2.0f * kPadX, 280.0f, maxWidthPx);
    const float wrapperH = std::max(minHeightPx, contentH + 2.0f * kPadY);
    const float wrapperTop = vpH - bottomPx - wrapperH;

    const float rawTexW = std::ceil(wrapperW + 2.0f * kShadowPad);
    const float rawTexH = std::ceil(wrapperH + 2.0f * kShadowPad);
    const uint32_t texW = static_cast<uint32_t>(std::clamp(rawTexW, 1.0f, std::min(8192.0f, vpW + 64.0f)));
    const uint32_t texH = static_cast<uint32_t>(std::clamp(rawTexH, 1.0f, std::min(8192.0f, vpH + 64.0f)));

    outLeftPx = leftPx - kShadowPad;
    outTopPx = wrapperTop - kShadowPad;
    outDrawW = static_cast<float>(texW);
    outDrawH = static_cast<float>(texH);

    // 1. Rasterize foreground coverage mask
    std::vector<uint8_t> mask(static_cast<size_t>(texW) * texH, 0);
    const int wi = static_cast<int>(texW);
    const int hi = static_cast<int>(texH);
    auto plotMask = [&](int px, int py, uint8_t cov) {
        if (px < 0 || py < 0 || px >= wi || py >= hi) return;
        uint8_t& dst = mask[static_cast<size_t>(py) * texW + static_cast<size_t>(px)];
        const int blended = static_cast<int>(cov) + ((static_cast<int>(dst) * (255 - static_cast<int>(cov)) + 127) / 255);
        dst = static_cast<uint8_t>(std::min(255, blended));
    };

    const float baselineOffset = fontSize * 1.12f;
    float y = kShadowPad + kPadY;
    const float dashX = kShadowPad + kPadX;
    const float textX = dashX + dashW + gapPx;
    for (const auto& blk : blocks) {
        m_impl->rasterizeRun(dashCps, fontSize, dashX, y + baselineOffset, plotMask);
        float sy = y;
        for (const auto& sub : blk.sublines) {
            m_impl->rasterizeRun(sub, fontSize, textX, sy + baselineOffset, plotMask);
            sy += lineHeight;
        }
        y += blk.height + kLineGapPx;
    }

    // 2. Separable 3-pass box blur (Gaussian approx: r=3 -> sigma=3.46, r=1 -> sigma=1.41)
    std::vector<uint8_t> shadowWide = mask;
    boxBlurAlpha3Pass(shadowWide, texW, texH, 3);

    std::vector<uint8_t> shadowTight = mask;
    boxBlurAlpha3Pass(shadowTight, texW, texH, 1);

    // 3. Composite wide shadow (alpha 0.65) + tight shadow (+1px Y, alpha 0.92) + crisp text
    outImg.width = texW;
    outImg.height = texH;
    outImg.rgba.assign(static_cast<size_t>(texW) * texH * 4u, 0);

    const ColorF wideCol{0.0f, 0.0f, 0.0f, 0.65f};
    const ColorF tightCol{0.0f, 0.0f, 0.0f, 0.92f};
    const ColorF fgCol{style.color[0], style.color[1], style.color[2], 1.0f};
    constexpr float kInv255 = 1.0f / 255.0f;

    for (uint32_t py = 0; py < texH; ++py) {
        uint8_t* outRow = outImg.rgba.data() + static_cast<size_t>(py) * texW * 4u;
        const size_t rowOff = static_cast<size_t>(py) * texW;
        const size_t tightRowOff = (py > 0) ? static_cast<size_t>(py - 1u) * texW : 0u;
        for (uint32_t px = 0; px < texW; ++px) {
            uint8_t* dst = outRow + static_cast<size_t>(px) * 4u;
            const uint8_t sw = shadowWide[rowOff + px];
            if (sw > 0) blendPixelPremul(dst, wideCol, static_cast<float>(sw) * kInv255);
            if (py > 0) {
                const uint8_t st = shadowTight[tightRowOff + px];
                if (st > 0) blendPixelPremul(dst, tightCol, static_cast<float>(st) * kInv255);
            }
            const uint8_t fg = mask[rowOff + px];
            if (fg > 0) blendPixelPremul(dst, fgCol, static_cast<float>(fg) * kInv255);
        }
    }
    return true;
}

bool OverlayRasterizer::rasterizeCornerHud(const std::string& text, RasterImage& outImg) const {
    if (!m_impl || !m_impl->defaultFace() || text.empty()) return false;

    constexpr float kFontSize = 13.0f;
    constexpr float kPadX = 10.0f;
    constexpr float kPadY = 5.0f;

    const std::vector<uint32_t> cps = decodeUtf8(text);
    if (cps.empty()) return false;

    const float textW = m_impl->measureCodepoints(cps, kFontSize);
    float asc = 0.0f, desc = 0.0f;
    m_impl->fontMetrics(kFontSize, asc, desc);
    const float textH = std::max(kFontSize * 1.3f, asc + desc);

    const uint32_t w = std::clamp(static_cast<uint32_t>(std::ceil(textW + kPadX * 2.0f)), 1u, 1024u);
    const uint32_t h = std::clamp(static_cast<uint32_t>(std::ceil(textH + kPadY * 2.0f)), 1u, 128u);

    outImg.width = w;
    outImg.height = h;
    outImg.rgba.assign(static_cast<size_t>(w) * h * 4u, 0);

    fillRoundedRect(outImg, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), 10.0f,
                    ColorF{0.06f, 0.08f, 0.12f, 0.68f});
    const float baselineY = (static_cast<float>(h) + asc - desc) * 0.5f;
    m_impl->drawTextRgba(outImg, cps, kFontSize, kPadX, baselineY, ColorF{0.95f, 0.96f, 0.98f, 1.0f});
    return true;
}

bool OverlayRasterizer::rasterizeDebugHitboxes(float vpW,
                                               float vpH,
                                               const std::vector<DebugHitboxRect>& boxes,
                                               bool editMode,
                                               const std::string& activeKey,
                                               int activeHandle,
                                               const SubtitleStyleConfig* subStyle,
                                               bool subActive,
                                               RasterImage& outImg) const {
    if (vpW <= 1.0f || vpH <= 1.0f || (boxes.empty() && !editMode)) return false;

    const uint32_t w = std::clamp(static_cast<uint32_t>(std::round(vpW)), 1u, 8192u);
    const uint32_t h = std::clamp(static_cast<uint32_t>(std::round(vpH)), 1u, 8192u);
    outImg.width = w;
    outImg.height = h;
    outImg.rgba.assign(static_cast<size_t>(w) * h * 4u, 0);

    const ColorF borderActive{1.0f, 1.0f, 1.0f, 1.0f};
    const ColorF borderIdle{1.0f, 1.0f, 1.0f, 0.86f};
    const ColorF textFg{1.0f, 1.0f, 1.0f, 1.0f};
    const ColorF textShadow{0.0f, 0.0f, 0.0f, 0.85f};
    const ColorF gold{1.0f, 0.843f, 0.0f, 1.0f};
    const ColorF cyan{0.31f, 0.76f, 0.97f, 1.0f};
    const ColorF handleFill{15.0f / 255.0f, 22.0f / 255.0f, 34.0f / 255.0f, 0.94f};
    const ColorF subBgIdle{0.06f, 0.09f, 0.14f, 0.48f};
    const ColorF subBgActive{0.06f, 0.09f, 0.14f, 0.70f};
    const ColorF pillBg{0.05f, 0.08f, 0.13f, 0.86f};

    for (const auto& box : boxes) {
        const uint32_t c = box.rgbaColor;
        const ColorF fillCol{
            static_cast<float>((c >> 0) & 0xFFu) / 255.0f,
            static_cast<float>((c >> 8) & 0xFFu) / 255.0f,
            static_cast<float>((c >> 16) & 0xFFu) / 255.0f,
            static_cast<float>((c >> 24) & 0xFFu) / 255.0f
        };
        const bool isEditActive = editMode && !activeKey.empty() && box.actionKey == activeKey;
        const ColorF bCol = isEditActive ? gold : (box.active ? borderActive : borderIdle);
        drawRotatedRect(outImg, box.centerX, box.centerY, box.halfW, box.halfH, box.angle,
                        true, fillCol, isEditActive ? 2.4f : 1.8f, bCol);

        if (editMode) {
            const float ca = std::cos(box.angle);
            const float sa = std::sin(box.angle);
            auto toWorld = [&](float lx, float ly) -> std::array<float, 2> {
                return {box.centerX + lx * ca - ly * sa, box.centerY + lx * sa + ly * ca};
            };

            const auto rotBase = toWorld(0.0f, -box.halfH);
            const auto rotKnob = toWorld(0.0f, -box.halfH - 22.0f);
            drawLineSegment(outImg, rotBase[0], rotBase[1], rotKnob[0], rotKnob[1], 1.5f, borderIdle);
            const ColorF knobCol = (isEditActive && activeHandle == 1) ? gold : cyan;
            fillCircle(outImg, rotKnob[0], rotKnob[1], 5.0f, knobCol);

            const float corners[4][2] = {
                {-box.halfW, -box.halfH},
                { box.halfW, -box.halfH},
                { box.halfW,  box.halfH},
                {-box.halfW,  box.halfH}
            };
            for (int ci = 0; ci < 4; ++ci) {
                const auto cw = toWorld(corners[ci][0], corners[ci][1]);
                const ColorF hbCol = (isEditActive && activeHandle == 2 + ci) ? gold : borderActive;
                drawRotatedRect(outImg, cw[0], cw[1], 3.0f, 3.0f, box.angle, true, handleFill, 1.3f, hbCol);
            }
        }

        if (m_impl && m_impl->defaultFace() && !box.label.empty()) {
            m_impl->drawTextCentered(outImg, box.label, 13.0f,
                                     box.centerX - 140.0f + 1.0f, box.centerY - 12.0f + 1.0f,
                                     280.0f, 24.0f, textShadow);
            m_impl->drawTextCentered(outImg, box.label, 13.0f,
                                     box.centerX - 140.0f, box.centerY - 12.0f,
                                     280.0f, 24.0f, textFg);
        }
    }

    if (editMode && subStyle) {
        float sx = 0.0f, sy = 0.0f, sw = 0.0f, sh = 0.0f;
        computeSubtitlePreviewRect(vpW, vpH, *subStyle, sx, sy, sw, sh);
        fillRoundedRect(outImg, sx, sy, sw, sh, 0.0f, subActive ? subBgActive : subBgIdle);

        const ColorF sbCol = subActive ? gold : cyan;
        const float sbW = subActive ? 2.2f : 1.6f;
        drawDashedLine(outImg, sx, sy, sx + sw, sy, sbW, 6.0f, 4.0f, sbCol);
        drawDashedLine(outImg, sx + sw, sy, sx + sw, sy + sh, sbW, 6.0f, 4.0f, sbCol);
        drawDashedLine(outImg, sx + sw, sy + sh, sx, sy + sh, sbW, 6.0f, 4.0f, sbCol);
        drawDashedLine(outImg, sx, sy + sh, sx, sy, sbW, 6.0f, 4.0f, sbCol);

        if (m_impl && m_impl->defaultFace()) {
            const std::string sample = "Subtitle Preview (Drag to move)";
            const ColorF subTextCol{subStyle->color[0], subStyle->color[1], subStyle->color[2], 1.0f};
            m_impl->drawTextCentered(outImg, sample, 13.0f, sx + 1.0f, sy + 1.0f, sw, sh, textShadow);
            m_impl->drawTextCentered(outImg, sample, 13.0f, sx, sy, sw, sh, subTextCol);
        }
    }

    if (editMode) {
        const float pillW = std::min(std::max(260.0f, vpW - 260.0f), 560.0f);
        const float pillH = 28.0f;
        const float pillX = std::max(8.0f, (vpW - pillW) * 0.5f);
        const float pillY = 12.0f;
        fillRoundedRect(outImg, pillX, pillY, pillW, pillH, 6.0f, pillBg);
        strokeRoundedRect(outImg, pillX, pillY, pillW, pillH, 6.0f, 1.2f, cyan);
        if (m_impl && m_impl->defaultFace()) {
            m_impl->drawTextCentered(
                outImg,
                "EDIT MODE: Drag box/corners/knob | Drag subtitle | Auto-saves info.json",
                13.0f, pillX + 8.0f, pillY, pillW - 16.0f, pillH, textFg);
        }
    }

    return true;
}

bool OverlayRasterizer::rasterizeSpeechBubble(const std::string& text,
                                              const SpeechBubbleStyle& style,
                                              RasterImage& outImg,
                                              float& outTipOffsetX,
                                              float& outTipOffsetY) const {
    if (!m_impl || !m_impl->defaultFace() || text.empty()) return false;

    const float sc = std::clamp(style.dpiScale, 0.75f, 2.0f);
    const bool isClean = (style.style == "clean" || style.style == "pill");
    const FontFace* regularFace = m_impl->bubbleRegular.loaded ? &m_impl->bubbleRegular : nullptr;
    const FontFace* boldFace = m_impl->bubbleBold.loaded ? &m_impl->bubbleBold : nullptr;

    auto wrapParagraphs = [&](float fontSize, float maxW, const FontFace* face) {
        std::vector<std::vector<uint32_t>> out;
        size_t pos = 0;
        while (pos <= text.size()) {
            const size_t nl = text.find('\n', pos);
            std::string seg = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
            if (!seg.empty() && seg.back() == '\r') seg.pop_back();
            const auto cps = decodeUtf8(seg);
            if (!cps.empty()) {
                auto sub = m_impl->wrapCodepoints(cps, fontSize, maxW, face);
                for (auto& l : sub) out.push_back(std::move(l));
            }
            if (nl == std::string::npos) break;
            pos = nl + 1;
        }
        return out;
    };

    if (isClean) {
        // 1:1 StudioUiHtml.h:L430-L490 Floating Shittim Glass Pill (inline speaker badge + text, no tail)
        const float padTop = std::round(9.0f * sc);
        const float padBot = std::round(9.0f * sc);
        const float padLeft = std::round(11.0f * sc);
        const float padRight = std::round(16.0f * sc);
        const float gap = std::round(10.0f * sc);
        const float badgePadY = std::round(3.0f * sc);
        const float badgePadX = std::round(10.0f * sc);
        const float badgeFontSize = 12.5f * sc;
        const float textFontSize = 13.5f * sc;
        const float lineH = textFontSize * 1.38f;
        const float maxBubbleW = std::min(460.0f * sc, std::max(220.0f * sc, style.viewportW * 0.92f));
        const float shadowPad = std::round(18.0f * sc);

        const std::string spkText = style.speaker.empty() ? (style.isPlana ? "Plana" : "Arona") : style.speaker;
        const std::vector<uint32_t> spkCps = decodeUtf8(spkText);
        const float spkTextW = m_impl->measureCodepoints(spkCps, badgeFontSize, boldFace);
        const float badgeW = std::ceil(spkTextW + badgePadX * 2.0f);
        const float badgeH = std::ceil(badgeFontSize * 1.25f + badgePadY * 2.0f);

        const float maxTextW = std::max(80.0f * sc, maxBubbleW - padLeft - padRight - badgeW - gap);
        const auto wrappedLines = wrapParagraphs(textFontSize, maxTextW, regularFace);
        if (wrappedLines.empty()) return false;

        float textW = 0.0f;
        for (const auto& l : wrappedLines) {
            textW = std::max(textW, m_impl->measureCodepoints(l, textFontSize, regularFace));
        }
        const float textBlockH = static_cast<float>(wrappedLines.size()) * lineH;
        const float boxW = std::ceil(std::min(maxBubbleW, padLeft + badgeW + gap + textW + padRight));
        const float boxH = std::ceil(std::max(badgeH, textBlockH) + padTop + padBot);
        const float cornerR = boxH * 0.5f;

        const float boxX = shadowPad;
        const float boxY = shadowPad;
        const uint32_t texW = static_cast<uint32_t>(std::ceil(boxW + shadowPad * 2.0f));
        const uint32_t texH = static_cast<uint32_t>(std::ceil(boxH + shadowPad * 2.0f));

        if (style.isCloseUp || style.tailSide == 2) {
            outTipOffsetX = boxX + boxW * 0.5f;
            outTipOffsetY = boxY;
        } else if (style.tailSide < 0) {
            outTipOffsetX = boxX + boxW * 0.5f;
            outTipOffsetY = boxY + boxH * 0.5f;
        } else if (style.tailSide == 1) {
            outTipOffsetX = boxX + boxW;
            outTipOffsetY = boxY + boxH * 0.5f;
        } else {
            outTipOffsetX = boxX;
            outTipOffsetY = boxY + boxH * 0.5f;
        }

        const float bCx = boxX + boxW * 0.5f;
        const float bCy = boxY + boxH * 0.5f;
        const float bHx = boxW * 0.5f;
        const float bHy = boxH * 0.5f;

        std::vector<uint8_t> shadowMask(static_cast<size_t>(texW) * texH, 0);
        const float shOffY = 5.0f * sc;
        for (uint32_t py = 0; py < texH; ++py) {
            const float y = static_cast<float>(py) + 0.5f - shOffY;
            for (uint32_t px = 0; px < texW; ++px) {
                const float x = static_cast<float>(px) + 0.5f;
                const float cov = std::clamp(0.5f - sdRoundedBox(x - bCx, y - bCy, bHx, bHy, cornerR), 0.0f, 1.0f);
                if (cov > 0.0f) shadowMask[static_cast<size_t>(py) * texW + px] = floatToByte(cov);
            }
        }
        boxBlurAlpha3Pass(shadowMask, texW, texH, std::max(2, static_cast<int>(std::lround(6.0f * sc))));

        outImg.width = texW;
        outImg.height = texH;
        outImg.rgba.assign(static_cast<size_t>(texW) * texH * 4u, 0);

        const bool darkTheme = style.themeIsPlana;
        const ColorF fillCol = darkTheme ? ColorF{0.09f, 0.075f, 0.16f, 0.88f}
                                         : ColorF{0.965f, 0.985f, 1.0f, 0.90f};
        const ColorF textCol = darkTheme ? ColorF{0.945f, 0.965f, 1.0f, 1.0f}
                                         : ColorF{0.10f, 0.145f, 0.22f, 1.0f};
        ColorF borderCol{};
        ColorF badgeBg{};
        ColorF badgeFg{};
        if (style.isPlana) {
            if (darkTheme) {
                borderCol = {1.0f, 114.0f / 255.0f, 198.0f / 255.0f, 0.48f};
                badgeBg = {1.0f, 114.0f / 255.0f, 198.0f / 255.0f, 0.18f};
                badgeFg = {1.0f, 128.0f / 255.0f, 200.0f / 255.0f, 1.0f};
            } else {
                borderCol = {236.0f / 255.0f, 72.0f / 255.0f, 153.0f / 255.0f, 0.38f};
                badgeBg = {236.0f / 255.0f, 72.0f / 255.0f, 153.0f / 255.0f, 0.15f};
                badgeFg = {219.0f / 255.0f, 39.0f / 255.0f, 119.0f / 255.0f, 1.0f};
            }
        } else {
            if (darkTheme) {
                borderCol = {56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.48f};
                badgeBg = {56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.18f};
                badgeFg = {86.0f / 255.0f, 194.0f / 255.0f, 1.0f, 1.0f};
            } else {
                borderCol = {18.0f / 255.0f, 136.0f / 255.0f, 246.0f / 255.0f, 0.34f};
                badgeBg = {18.0f / 255.0f, 136.0f / 255.0f, 246.0f / 255.0f, 0.14f};
                badgeFg = {18.0f / 255.0f, 136.0f / 255.0f, 246.0f / 255.0f, 1.0f};
            }
        }
        const ColorF shadowCol = darkTheme ? ColorF{0.0f, 0.0f, 0.0f, 0.34f}
                                           : ColorF{15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.16f};

        for (uint32_t py = 0; py < texH; ++py) {
            uint8_t* row = outImg.rgba.data() + static_cast<size_t>(py) * texW * 4u;
            for (uint32_t px = 0; px < texW; ++px) {
                const uint8_t sh = shadowMask[static_cast<size_t>(py) * texW + px];
                if (sh > 0) {
                    blendPixelPremul(row + static_cast<size_t>(px) * 4u, shadowCol, static_cast<float>(sh) * (1.0f / 255.0f));
                }
            }
        }
        fillRoundedRect(outImg, boxX, boxY, boxW, boxH, cornerR, fillCol);
        strokeRoundedRect(outImg, boxX, boxY, boxW, boxH, cornerR, std::max(1.0f, 1.0f * sc), borderCol);

        const float badgeX = boxX + padLeft;
        const float badgeY = boxY + (boxH - badgeH) * 0.5f;
        fillRoundedRect(outImg, badgeX, badgeY, badgeW, badgeH, badgeH * 0.5f, badgeBg);
        float bAsc = 0.0f, bDesc = 0.0f;
        m_impl->fontMetrics(badgeFontSize, bAsc, bDesc, boldFace);
        m_impl->drawTextRgba(outImg, spkCps, badgeFontSize,
                             badgeX + (badgeW - spkTextW) * 0.5f,
                             badgeY + (badgeH + bAsc - bDesc) * 0.5f,
                             badgeFg, boldFace);

        float tAsc = 0.0f, tDesc = 0.0f;
        m_impl->fontMetrics(textFontSize, tAsc, tDesc, regularFace);
        const float textX = badgeX + badgeW + gap;
        float curY = boxY + (boxH - textBlockH) * 0.5f;
        for (const auto& lineCps : wrappedLines) {
            m_impl->drawTextRgba(outImg, lineCps, textFontSize,
                                 textX, curY + (lineH + tAsc - tDesc) * 0.5f,
                                 textCol, regularFace);
            curY += lineH;
        }
        return true;
    }

    // Mode "comic": 1:1 Authentic Blue Archive White Pill Bubble (StudioUiHtml.h:L497-L574)
    // Speaker name hidden; solid #ffffff @ 0.92 alpha; no border; centered #3a3f47 text.
    const bool isCloseUp = style.isCloseUp;
    const float padX = std::round((isCloseUp ? 38.0f : 24.0f) * sc);
    const float padY = std::round((isCloseUp ? 15.0f : 11.0f) * sc);
    const float minW = std::round((isCloseUp ? 320.0f : 72.0f) * sc);
    const float maxW = isCloseUp
                           ? std::max(minW, std::min(480.0f * sc, style.viewportW * 0.46f))
                           : std::round(260.0f * sc);
    const float fontSize = (isCloseUp ? 20.0f : 15.5f) * sc;
    const float lineH = fontSize * (isCloseUp ? 1.38f : 1.35f);
    const float maxTextW = std::max(40.0f * sc, maxW - padX * 2.0f);

    const auto wrappedLines = wrapParagraphs(fontSize, maxTextW, regularFace);
    if (wrappedLines.empty()) return false;

    float maxLineW = 0.0f;
    for (const auto& l : wrappedLines) {
        maxLineW = std::max(maxLineW, m_impl->measureCodepoints(l, fontSize, regularFace));
    }
    const float textBlockH = static_cast<float>(wrappedLines.size()) * lineH;
    const float boxW = std::ceil(std::clamp(maxLineW + padX * 2.0f, minW, maxW));
    const float boxH = std::ceil(textBlockH + padY * 2.0f);
    const float cornerR = boxH * 0.5f;

    const float shadowBlurPx = 18.0f * sc;
    const float shadowOffY = 6.0f * sc;
    const float shadowPadX = std::ceil(shadowBlurPx + 4.0f * sc);
    const float shadowPadTop = std::ceil(shadowBlurPx);
    const float shadowPadBot = std::ceil(shadowBlurPx + shadowOffY + 4.0f * sc);

    // Tail geometry matching exact CSS ::after
    const float sideTailLen = std::round(13.0f * sc);
    const float sideTailHalfH = std::round(7.0f * sc);
    const float sideOverlap = std::round(4.0f * sc);
    const float topTailW = std::round(20.0f * sc);
    const float topTailH = std::round(16.0f * sc);
    const float topOverlap = std::round(2.0f * sc);

    const bool hasTail = isCloseUp || (style.tailSide >= 0);
    const float extraLeft = (!isCloseUp && style.tailSide == 0) ? (sideTailLen - sideOverlap) : 0.0f;
    const float extraRight = (!isCloseUp && style.tailSide == 1) ? (sideTailLen - sideOverlap) : 0.0f;
    const float extraTop = isCloseUp ? (topTailH - topOverlap) : 0.0f;

    const float boxX = shadowPadX + extraLeft;
    const float boxY = shadowPadTop + extraTop;
    const uint32_t texW = static_cast<uint32_t>(std::ceil(boxX + boxW + extraRight + shadowPadX));
    const uint32_t texH = static_cast<uint32_t>(std::ceil(boxY + boxH + shadowPadBot));

    float tx0 = 0.0f, ty0 = 0.0f, tx1 = 0.0f, ty1 = 0.0f, tx2 = 0.0f, ty2 = 0.0f;
    if (isCloseUp) {
        // polygon(86% 0%, 100% 100%, 0% 100%) at left: 11%, bottom: calc(100% - 2px)
        const float tailLeft = boxX + boxW * 0.11f;
        const float yBase = boxY + topOverlap;
        const float yTip = yBase - topTailH;
        tx0 = tailLeft + topTailW * 0.86f; ty0 = yTip;
        tx1 = tailLeft + topTailW;         ty1 = yBase;
        tx2 = tailLeft;                    ty2 = yBase;
        // Match CSS translate(-50%, 0): pill top-center sits at (anchor.x, anchor.y)
        outTipOffsetX = boxX + boxW * 0.5f;
        outTipOffsetY = boxY;
    } else if (style.tailSide < 0) {
        outTipOffsetX = boxX + boxW * 0.5f;
        outTipOffsetY = boxY + boxH * 0.5f;
    } else if (style.tailSide == 1) {
        const float midY = boxY + boxH * 0.5f;
        const float xBase = boxX + boxW - sideOverlap;
        tx0 = xBase + sideTailLen; ty0 = midY;
        tx1 = xBase;               ty1 = midY + sideTailHalfH;
        tx2 = xBase;               ty2 = midY - sideTailHalfH;
        // Match CSS translate(-100%, -50%): pill right-middle sits at (anchor.x, anchor.y)
        outTipOffsetX = boxX + boxW;
        outTipOffsetY = midY;
    } else {
        const float midY = boxY + boxH * 0.5f;
        const float xBase = boxX + sideOverlap;
        tx0 = xBase - sideTailLen; ty0 = midY;
        tx1 = xBase;               ty1 = midY - sideTailHalfH;
        tx2 = xBase;               ty2 = midY + sideTailHalfH;
        // Match CSS translate(0, -50%): pill left-middle sits at (anchor.x, anchor.y)
        outTipOffsetX = boxX;
        outTipOffsetY = midY;
    }

    auto sdTriangle = [](float px, float py, float ax, float ay, float bx, float by, float cx, float cy) -> float {
        const float e0x = bx - ax, e0y = by - ay, v0x = px - ax, v0y = py - ay;
        const float e1x = cx - bx, e1y = cy - by, v1x = px - bx, v1y = py - by;
        const float e2x = ax - cx, e2y = ay - cy, v2x = px - cx, v2y = py - cy;
        auto segDistSq = [](float vx, float vy, float ex, float ey) {
            const float denom = std::max(1e-6f, ex * ex + ey * ey);
            const float t = std::clamp((vx * ex + vy * ey) / denom, 0.0f, 1.0f);
            const float dx = vx - ex * t, dy = vy - ey * t;
            return dx * dx + dy * dy;
        };
        const float d2 = std::min({segDistSq(v0x, v0y, e0x, e0y),
                                   segDistSq(v1x, v1y, e1x, e1y),
                                   segDistSq(v2x, v2y, e2x, e2y)});
        // Winding-independent same-side cross-product test (works for both CW and CCW triangles)
        const float c0 = v0x * e0y - v0y * e0x;
        const float c1 = v1x * e1y - v1y * e1x;
        const float c2 = v2x * e2y - v2y * e2x;
        const bool inside = (c0 >= 0.0f && c1 >= 0.0f && c2 >= 0.0f) ||
                            (c0 <= 0.0f && c1 <= 0.0f && c2 <= 0.0f);
        return inside ? -std::sqrt(d2) : std::sqrt(d2);
    };

    const float bCx = boxX + boxW * 0.5f;
    const float bCy = boxY + boxH * 0.5f;
    const float bHx = boxW * 0.5f;
    const float bHy = boxH * 0.5f;

    // 1. Drop shadow: filter: drop-shadow(0 6px 18px rgba(15, 23, 42, 0.14))
    std::vector<uint8_t> shadowMask(static_cast<size_t>(texW) * texH, 0);
    for (uint32_t py = 0; py < texH; ++py) {
        const float y = static_cast<float>(py) + 0.5f - shadowOffY;
        for (uint32_t px = 0; px < texW; ++px) {
            const float x = static_cast<float>(px) + 0.5f;
            const float dBox = sdRoundedBox(x - bCx, y - bCy, bHx, bHy, cornerR);
            const float dShape = hasTail ? std::min(dBox, sdTriangle(x, y, tx0, ty0, tx1, ty1, tx2, ty2)) : dBox;
            const float cov = std::clamp(0.5f - dShape, 0.0f, 1.0f);
            if (cov > 0.0f) {
                shadowMask[static_cast<size_t>(py) * texW + px] = floatToByte(cov);
            }
        }
    }
    boxBlurAlpha3Pass(shadowMask, texW, texH, std::max(2, static_cast<int>(std::lround(7.5f * sc))));

    outImg.width = texW;
    outImg.height = texH;
    outImg.rgba.assign(static_cast<size_t>(texW) * texH * 4u, 0);

    // Solid #ffffff @ 0.92 opacity (matches .speech-bubble:not(.is-hidden) { opacity: 0.92 }), no border
    const ColorF fillCol{1.0f, 1.0f, 1.0f, 0.92f};
    const ColorF textCol{58.0f / 255.0f, 63.0f / 255.0f, 71.0f / 255.0f, 0.92f};
    const ColorF shadowCol{15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.14f};

    // 2. Unified silhouette fill over soft drop shadow (zero seam between tail and pill)
    for (uint32_t py = 0; py < texH; ++py) {
        const float y = static_cast<float>(py) + 0.5f;
        uint8_t* row = outImg.rgba.data() + static_cast<size_t>(py) * texW * 4u;
        for (uint32_t px = 0; px < texW; ++px) {
            uint8_t* dst = row + static_cast<size_t>(px) * 4u;
            const uint8_t sh = shadowMask[static_cast<size_t>(py) * texW + px];
            if (sh > 0) {
                blendPixelPremul(dst, shadowCol, static_cast<float>(sh) * (1.0f / 255.0f));
            }
            const float x = static_cast<float>(px) + 0.5f;
            const float dBox = sdRoundedBox(x - bCx, y - bCy, bHx, bHy, cornerR);
            const float dShape = hasTail ? std::min(dBox, sdTriangle(x, y, tx0, ty0, tx1, ty1, tx2, ty2)) : dBox;
            const float fillCov = std::clamp(0.5f - dShape, 0.0f, 1.0f);
            if (fillCov > 0.0f) {
                blendPixelPremul(dst, fillCol, fillCov);
            }
        }
    }

    // 3. Centered regular-weight text (#3a3f47)
    float txtAsc = 0.0f, txtDesc = 0.0f;
    m_impl->fontMetrics(fontSize, txtAsc, txtDesc, regularFace);
    float curY = boxY + (boxH - textBlockH) * 0.5f;
    for (const auto& lineCps : wrappedLines) {
        const float lw = m_impl->measureCodepoints(lineCps, fontSize, regularFace);
        const float startX = boxX + (boxW - lw) * 0.5f;
        m_impl->drawTextRgba(outImg, lineCps, fontSize, startX,
                             curY + (lineH + txtAsc - txtDesc) * 0.5f, textCol, regularFace);
        curY += lineH;
    }

    return true;
}

} // namespace ba
