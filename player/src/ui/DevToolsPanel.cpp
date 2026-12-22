#include "ui/DevToolsPanel.h"

#include "audio/AudioEngine.h"
#include "gfx/ClickFxD3D11.h"
#include "gfx/PostProcessD3D11.h"
#include "gfx/VfxLayersD3D11.h"
#include "spine/SpineCharacter.h"
#include "spine/TouchPhysics.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <spine/Animation.h>
#include <spine/AnimationState.h>
#include <spine/Bone.h>
#include <spine/BoneData.h>
#include <spine/Event.h>
#include <spine/EventData.h>
#include <spine/EventTimeline.h>
#include <spine/MeshAttachment.h>
#include <spine/RegionAttachment.h>
#include <spine/Skeleton.h>
#include <spine/SkeletonData.h>
#include <spine/Slot.h>
#include <spine/SlotData.h>
#include <spine/Timeline.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <regex>

namespace ba {

namespace fs = std::filesystem;
using json = nlohmann::ordered_json;

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kRailW = 44.0f;
constexpr float kTimelineH = 76.0f;
constexpr float kFooterH = 42.0f;

// DevBonePicker.vue design tokens
constexpr ImU32 kColRailBg = IM_COL32(11, 17, 27, 240);
constexpr ImU32 kColDrawerBg = IM_COL32(15, 22, 34, 232);
constexpr ImU32 kColHeaderBg = IM_COL32(11, 17, 27, 130);
constexpr ImU32 kColBorder = IM_COL32(148, 163, 184, 42);
constexpr ImU32 kColAccent = IM_COL32(18, 138, 250, 255);
constexpr ImU32 kColAccentSoft = IM_COL32(18, 138, 250, 56);
constexpr ImU32 kColAccentBorder = IM_COL32(18, 138, 250, 120);
constexpr ImU32 kColCyan = IM_COL32(0, 229, 255, 255);
constexpr ImU32 kColGold = IM_COL32(255, 213, 79, 255);
constexpr ImU32 kColGreen = IM_COL32(110, 231, 183, 255);
constexpr ImU32 kColRed = IM_COL32(252, 165, 165, 255);

const char* const kRoles[] = {
    "none", "camera", "pan", "eyeTrack", "talk", "headpat", "headpat2", "cheek"
};
const char* const kPhaseNames[] = {"beforeZoom", "duringZoom", "afterZoom"};
const char* const kPhaseLabels[] = {"Before", "During", "After"};
const char* const kTabTitles[] = {
    "Bones", "Meshes / Slots", "Animations", "PlayRule",
    "Subtitles", "Bokeh", "Glitter", "Post-Processing", "JSON Editor"
};
const char* const kTabTooltips[] = {
    "Bones & Hitboxes", "Meshes / Slots", "Animations", "PlayRule",
    "Subtitles", "Bokeh [B]", "Glitter [G]", "Post-Processing", "Raw JSON Editor"
};

std::string pathToUtf8(const fs::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool containsIcase(const std::string& haystack, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    return toLowerAscii(haystack).find(toLowerAscii(needle)) != std::string::npos;
}

const char* safeName(const spine::String& s) {
    const char* p = s.buffer();
    return p ? p : "";
}

float round2(float v) { return std::round(v * 100.0f) / 100.0f; }
float round3(float v) { return std::round(v * 1000.0f) / 1000.0f; }
float round4(float v) { return std::round(v * 10000.0f) / 10000.0f; }

json jnum(double v, int decimals = 4) {
    if (!std::isfinite(v)) return 0;
    const double scale = std::pow(10.0, decimals);
    double r = std::round(v * scale) / scale;
    if (r == 0.0) r = 0.0;
    const double nearest = std::round(r);
    if (std::abs(r - nearest) < 1e-9 && std::abs(nearest) < 9e15) {
        return static_cast<int64_t>(std::llround(nearest));
    }
    return r;
}

float wrapAnglePi(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    if (std::abs(a) < 0.03f) a = 0.0f;
    return a;
}

std::string formatHexColor(const std::array<float, 3>& rgb) {
    auto ch = [](float v) -> int { return std::clamp(static_cast<int>(std::lround(v * 255.0f)), 0, 255); };
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", ch(rgb[0]), ch(rgb[1]), ch(rgb[2]));
    return buf;
}

bool parseHexColorStr(const std::string& hex, std::array<float, 3>& out) {
    std::string s = hex;
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    if (s.size() == 3) {
        int r = nib(s[0]), g = nib(s[1]), b = nib(s[2]);
        if (r < 0 || g < 0 || b < 0) return false;
        out = {static_cast<float>(r * 17) / 255.0f, static_cast<float>(g * 17) / 255.0f, static_cast<float>(b * 17) / 255.0f};
        return true;
    }
    if (s.size() >= 6) {
        int v[6];
        for (int i = 0; i < 6; ++i) { v[i] = nib(s[i]); if (v[i] < 0) return false; }
        out = {static_cast<float>(v[0] * 16 + v[1]) / 255.0f,
               static_cast<float>(v[2] * 16 + v[3]) / 255.0f,
               static_cast<float>(v[4] * 16 + v[5]) / 255.0f};
        return true;
    }
    return false;
}

ImU32 roleColor(const std::string& role) {
    if (role == "camera") return IM_COL32(79, 195, 247, 255);
    if (role == "pan") return IM_COL32(255, 213, 79, 255);
    if (role == "eyeTrack") return IM_COL32(100, 181, 246, 255);
    if (role == "headpat") return IM_COL32(129, 199, 132, 255);
    if (role == "headpat2") return IM_COL32(77, 182, 172, 255);
    if (role == "cheek") return IM_COL32(255, 183, 77, 255);
    if (role == "talk") return IM_COL32(229, 115, 115, 255);
    return 0;
}

std::string seedRoleFromKey(const std::string& key) {
    const std::string lk = toLowerAscii(key);
    if (lk.rfind("look", 0) == 0) return "eyeTrack";
    if (lk == "pat2") return "headpat2";
    if (lk.rfind("pat", 0) == 0) return "headpat";
    if (lk == "cheek" || lk == "chin") return "cheek";
    return "talk";
}

void writePhysicsJson(json& target, const PhysicsConfig& p) {
    if (!target.is_object()) target = json::object();
    target["maxX"] = jnum(p.maxX, 2);
    target["maxY"] = jnum(p.maxY, 2);
    target["minX"] = jnum(p.minX, 2);
    target["minY"] = jnum(p.minY, 2);
    target["scaleX"] = jnum(p.scaleX, 2);
    target["scaleY"] = jnum(p.scaleY, 2);
    if (!p.mode.empty()) target["mode"] = p.mode;
    else if (target.contains("mode")) target.erase("mode");
    if (!p.followBones.empty()) target["followBones"] = p.followBones;
    else if (target.contains("followBones")) target.erase("followBones");
}

void writeHitboxJson(json& def, const char* key, const HitboxBounds& hb) {
    if (hb.valid) {
        def[key] = json::array({jnum(hb.halfW, 4), jnum(hb.halfH, 4), jnum(hb.offsetX, 4), jnum(hb.offsetY, 4), jnum(hb.angle, 4)});
    } else if (def.contains(key)) {
        def.erase(key);
    }
}

HitboxBounds* hitboxPtrForKey(CharacterConfig& cfg, const std::string& key) {
    if (key == "pat1" || key == "pat") return &cfg.pat1Bounds;
    if (key == "pat2") return &cfg.pat2Bounds;
    if (key == "talk") return &cfg.talkBounds;
    if (key == "talk2") return &cfg.talk2Bounds;
    if (key == "look") return &cfg.lookBounds;
    if (key == "cheek" || key == "chin") return &cfg.cheekBounds;
    return nullptr;
}

HitboxBounds defaultBoundsForKey(const std::string& key) {
    if (key == "talk" || key == "talk2") return {true, 0.06f, 0.08f, 0.0f, 0.06f, 0.0f};
    if (key == "cheek" || key == "chin") return {true, 0.05f, 0.05f, 0.0f, 0.0f, 0.0f};
    return {true, 0.06f, 0.05f, 0.0f, 0.0f, 0.0f};
}

void hitboxColorAndLabel(const std::string& key, const char*& label, ImU32& fillCol) {
    if (key == "pat1" || key == "pat") { label = "PAT 1"; fillCol = IM_COL32(0, 255, 0, 100); }
    else if (key == "pat2") { label = "PAT 2"; fillCol = IM_COL32(0, 220, 140, 100); }
    else if (key == "talk") { label = "TALK"; fillCol = IM_COL32(255, 0, 0, 100); }
    else if (key == "talk2") { label = "TALK 2"; fillCol = IM_COL32(255, 90, 90, 100); }
    else if (key == "cheek" || key == "chin") { label = "CHEEK"; fillCol = IM_COL32(255, 255, 0, 100); }
    else if (key == "look") { label = "LOOK"; fillCol = IM_COL32(255, 255, 255, 70); }
    else { label = key.c_str(); fillCol = IM_COL32(180, 180, 255, 90); }
}

bool readJsonFile(const fs::path& p, json& out) {
    std::error_code ec;
    if (!fs::exists(p, ec)) return false;
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return false;
    json parsed = json::parse(ifs, nullptr, false);
    if (parsed.is_discarded()) return false;
    out = std::move(parsed);
    return true;
}

bool writeJsonAtomic(const fs::path& filePath, const json& doc, std::string& outErr) {
    std::error_code ec;
    fs::create_directories(filePath.parent_path(), ec);
    const fs::path tmpPath = filePath.wstring() + L".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            outErr = "Open failed: " + pathToUtf8(filePath);
            return false;
        }
        ofs << doc.dump(2) << '\n';
        if (!ofs.good()) {
            outErr = "Write failed: " + pathToUtf8(filePath);
            return false;
        }
    }
    fs::rename(tmpPath, filePath, ec);
    if (ec) {
        std::error_code ec2;
        fs::copy_file(tmpPath, filePath, fs::copy_options::overwrite_existing, ec2);
        fs::remove(tmpPath, ec2);
        if (ec2) {
            outErr = "Rename failed: " + ec2.message();
            return false;
        }
    }
    return true;
}

bool writeTextAtomic(const fs::path& filePath, const std::string& content, std::string& outErr) {
    std::error_code ec;
    fs::create_directories(filePath.parent_path(), ec);
    const fs::path tmpPath = filePath.wstring() + L".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            outErr = "Open failed: " + pathToUtf8(filePath);
            return false;
        }
        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!ofs.good()) {
            outErr = "Write failed: " + pathToUtf8(filePath);
            return false;
        }
    }
    fs::rename(tmpPath, filePath, ec);
    if (ec) {
        std::error_code ec2;
        fs::copy_file(tmpPath, filePath, fs::copy_options::overwrite_existing, ec2);
        fs::remove(tmpPath, ec2);
        if (ec2) {
            outErr = "Rename failed: " + ec2.message();
            return false;
        }
    }
    return true;
}

int stdStringInputCallback(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* str = static_cast<std::string*>(data->UserData);
        str->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = str->data();
    }
    return 0;
}

json loadOrCreateEffectJson(const fs::path& filePath, const char* effectName) {
    json parsed;
    if (readJsonFile(filePath, parsed) && parsed.is_object()) return parsed;
    return json{{"m_Name", effectName}, {"m_Enabled", 1}, {"active", 1}};
}

std::string formatRuleGroupHeader(const std::string& key, const std::string& subKey) {
    std::string disp = (key == "pat1") ? "pat" : (key == "chin") ? "cheek" : key;
    if (subKey == "main") return "start " + disp;
    if (subKey == "after") return "end " + disp;
    return disp + " " + subKey;
}

float distToSegmentSq(float px, float py, float x0, float y0, float x1, float y1) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float lenSq = dx * dx + dy * dy;
    if (lenSq <= 1e-6f) return (px - x0) * (px - x0) + (py - y0) * (py - y0);
    const float t = std::clamp(((px - x0) * dx + (py - y0) * dy) / lenSq, 0.0f, 1.0f);
    const float cx = x0 + t * dx;
    const float cy = y0 + t * dy;
    return (px - cx) * (px - cx) + (py - cy) * (py - cy);
}

void drawSvgRailIcon(ImDrawList* dl, ImVec2 center, int iconId, ImU32 col) {
    auto p = [&](float vx, float vy) -> ImVec2 {
        return ImVec2(center.x + (vx - 12.0f) * 0.72f, center.y + (vy - 12.0f) * 0.72f);
    };
    const float t = 1.55f;
    switch (iconId) {
    case 0: // Bones
        dl->AddCircle(p(7, 7), 2.2f, col, 16, t);
        dl->AddCircle(p(17, 17), 2.2f, col, 16, t);
        dl->AddLine(p(8.8f, 8.8f), p(15.2f, 15.2f), col, t);
        break;
    case 1: // Slots (stacked layers)
        dl->AddQuad(p(12, 3), p(20, 7.5f), p(12, 12), p(4, 7.5f), col, t);
        dl->AddLine(p(4, 12), p(12, 16.5f), col, t);
        dl->AddLine(p(12, 16.5f), p(20, 12), col, t);
        dl->AddLine(p(4, 16.5f), p(12, 21), col, t);
        dl->AddLine(p(12, 21), p(20, 16.5f), col, t);
        break;
    case 2: // Animations (play triangle)
        dl->AddTriangle(p(7, 5), p(19, 12), p(7, 19), col, t);
        break;
    case 3: // PlayRule (sliders)
        dl->AddLine(p(4, 6), p(20, 6), col, t);
        dl->AddCircleFilled(p(9, 6), 2.0f, col, 12);
        dl->AddLine(p(4, 12), p(20, 12), col, t);
        dl->AddCircleFilled(p(15, 12), 2.0f, col, 12);
        dl->AddLine(p(4, 18), p(20, 18), col, t);
        dl->AddCircleFilled(p(10, 18), 2.0f, col, 12);
        break;
    case 4: // Subtitles (speech bubble)
        dl->AddLine(p(4, 5), p(20, 5), col, t);
        dl->AddLine(p(20, 5), p(20, 15), col, t);
        dl->AddLine(p(20, 15), p(9, 15), col, t);
        dl->AddLine(p(9, 15), p(4, 19), col, t);
        dl->AddLine(p(4, 19), p(4, 5), col, t);
        dl->AddLine(p(8, 9.5f), p(16, 9.5f), col, t);
        dl->AddLine(p(8, 12.5f), p(13, 12.5f), col, t);
        break;
    case 5: // Bokeh (circles)
        dl->AddCircle(p(9, 10), 3.3f, col, 20, t);
        dl->AddCircle(p(16, 14), 2.6f, col, 20, t);
        dl->AddCircle(p(15, 6.5f), 1.4f, col, 14, t);
        break;
    case 6: // Glitter (4-point sparkles)
        {
            const ImVec2 star[8] = {p(12, 3), p(13.9f, 8.6f), p(19.5f, 10.5f), p(13.9f, 12.4f),
                                    p(12, 18), p(10.1f, 12.4f), p(4.5f, 10.5f), p(10.1f, 8.6f)};
            dl->AddPolyline(star, 8, col, ImDrawFlags_Closed, t);
            dl->AddLine(p(18, 15.5f), p(18, 20.5f), col, 1.3f);
            dl->AddLine(p(15.5f, 18), p(20.5f, 18), col, 1.3f);
        }
        break;
    case 7: // Post-Processing (sun)
        dl->AddCircle(p(12, 12), 3.0f, col, 16, t);
        dl->AddLine(p(12, 2.5f), p(12, 5.5f), col, t);
        dl->AddLine(p(12, 18.5f), p(12, 21.5f), col, t);
        dl->AddLine(p(2.5f, 12), p(5.5f, 12), col, t);
        dl->AddLine(p(18.5f, 12), p(21.5f, 12), col, t);
        dl->AddLine(p(5.2f, 5.2f), p(7.4f, 7.4f), col, t);
        dl->AddLine(p(16.6f, 16.6f), p(18.8f, 18.8f), col, t);
        dl->AddLine(p(5.2f, 18.8f), p(7.4f, 16.6f), col, t);
        dl->AddLine(p(16.6f, 7.4f), p(18.8f, 5.2f), col, t);
        break;
    case 8: // Raw JSON Editor ({ })
        {
            const ImVec2 lb[5] = {p(9.5f, 4.5f), p(7.2f, 6.2f), p(7.2f, 10.2f), p(4.8f, 12.0f), p(7.2f, 13.8f)};
            const ImVec2 lb2[3] = {p(7.2f, 13.8f), p(7.2f, 17.8f), p(9.5f, 19.5f)};
            dl->AddPolyline(lb, 5, col, 0, t);
            dl->AddPolyline(lb2, 3, col, 0, t);
            const ImVec2 rb[5] = {p(14.5f, 4.5f), p(16.8f, 6.2f), p(16.8f, 10.2f), p(19.2f, 12.0f), p(16.8f, 13.8f)};
            const ImVec2 rb2[3] = {p(16.8f, 13.8f), p(16.8f, 17.8f), p(14.5f, 19.5f)};
            dl->AddPolyline(rb, 5, col, 0, t);
            dl->AddPolyline(rb2, 3, col, 0, t);
            dl->AddCircleFilled(p(12.0f, 12.0f), 1.2f, col, 10);
        }
        break;
    case 10: // Flip dock side
        dl->AddLine(p(4, 12), p(20, 12), col, t);
        dl->AddLine(p(8, 7.5f), p(4, 12), col, t);
        dl->AddLine(p(4, 12), p(8, 16.5f), col, t);
        dl->AddLine(p(16, 7.5f), p(20, 12), col, t);
        dl->AddLine(p(20, 12), p(16, 16.5f), col, t);
        break;
    case 11: // Toggle bottom timeline
        dl->AddRect(p(3, 4), p(21, 20), col, 2.0f, 0, t);
        dl->AddLine(p(3, 14.5f), p(21, 14.5f), col, t);
        dl->AddLine(p(10, 14.5f), p(10, 20), col, t);
        break;
    case 12: // Close X
        dl->AddLine(p(17.5f, 6.5f), p(6.5f, 17.5f), col, t);
        dl->AddLine(p(6.5f, 6.5f), p(17.5f, 17.5f), col, t);
        break;
    default:
        break;
    }
}

void pushGlassBtnStyle(bool active, bool committed = false, bool danger = false) {
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.071f, 0.541f, 0.980f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.047f, 0.455f, 0.839f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.240f, 0.647f, 1.0f, 0.9f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    } else if (committed) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.063f, 0.725f, 0.506f, 0.22f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.063f, 0.725f, 0.506f, 0.35f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.063f, 0.725f, 0.506f, 0.60f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.655f, 0.953f, 0.816f, 1.0f));
    } else if (danger) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.239f, 0.133f, 0.161f, 0.88f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.937f, 0.267f, 0.267f, 0.28f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.937f, 0.267f, 0.267f, 0.50f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.996f, 0.792f, 0.792f, 1.0f));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.118f, 0.161f, 0.231f, 0.72f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.200f, 0.255f, 0.333f, 0.86f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.580f, 0.639f, 0.722f, 0.22f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.886f, 0.910f, 0.941f, 1.0f));
    }
}

void popGlassBtnStyle() {
    ImGui::PopStyleColor(4);
}

void drawSectionHeader(const char* label) {
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.561f, 0.639f, 0.741f, 1.0f), "%s", label);
    ImGui::Separator();
}

} // namespace

DevToolsPanel::DevToolsPanel() {
    std::snprintf(m_exportDir, sizeof(m_exportDir), "%s",
                  R"(C:\Users\nanaf\OneDrive\Dokumente\BA-MemorialLobby-FX\public)");
}

DevToolsPanel::~DevToolsPanel() {
    releaseMaskTexture();
}

void DevToolsPanel::releaseMaskTexture() {
    m_maskSrv.Reset();
    m_maskTex.Reset();
    m_maskTexDirty = true;
    m_maskTexPhase = -1;
}

bool DevToolsPanel::ensureMaskTexture(ID3D11Device* device, ID3D11DeviceContext* ctx,
                                      const std::array<uint8_t, 160 * 90>& grid,
                                      bool isBokeh, int phaseIdx) {
    if (!device || !ctx) return false;
    constexpr UINT kW = 160;
    constexpr UINT kH = 90;

    if (!m_maskTex) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = kW;
        desc.Height = kH;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device->CreateTexture2D(&desc, nullptr, &m_maskTex))) return false;
        if (FAILED(device->CreateShaderResourceView(m_maskTex.Get(), nullptr, &m_maskSrv))) {
            m_maskTex.Reset();
            return false;
        }
        m_maskTexDirty = true;
    }

    if (m_maskTexDirty || m_maskTexIsBokeh != isBokeh || m_maskTexPhase != phaseIdx) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(ctx->Map(m_maskTex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            auto* dst = static_cast<uint8_t*>(mapped.pData);
            for (UINT y = 0; y < kH; ++y) {
                uint8_t* row = dst + y * mapped.RowPitch;
                for (UINT x = 0; x < kW; ++x) {
                    const uint8_t on = grid[static_cast<size_t>(y) * kW + x];
                    row[x * 4u + 0u] = on ? 255u : 0u;
                    row[x * 4u + 1u] = 0u;
                    row[x * 4u + 2u] = 0u;
                    row[x * 4u + 3u] = on ? 255u : 0u;
                }
            }
            ctx->Unmap(m_maskTex.Get(), 0);
            m_maskTexDirty = false;
            m_maskTexIsBokeh = isBokeh;
            m_maskTexPhase = phaseIdx;
        }
    }
    return m_maskSrv != nullptr;
}

void DevToolsPanel::setStatus(const std::string& msg, bool isError) {
    m_statusMsg = msg;
    m_statusIsError = isError;
    m_statusTimer = 2.6f;
}

bool DevToolsPanel::isCanvasToolActive(bool open, const DevToolsRuntimeState& runtime) const {
    if (m_pureMode) return true;
    if (runtime.showHitboxes && *runtime.showHitboxes) return true;
    if (!open) return false;
    if (m_pickMode) return true;
    if (m_drawerExpanded && (m_activeTab == Tab::Bokeh || m_activeTab == Tab::Glitter)) return true;
    return false;
}

bool DevToolsPanel::consumesCanvasWheel(bool open, const DevToolsRuntimeState& runtime) const {
    if (open && m_drawerExpanded && (m_activeTab == Tab::Bokeh || m_activeTab == Tab::Glitter)) {
        return true;
    }
    if (runtime.showHitboxes && *runtime.showHitboxes && !m_hoveredHitbox.empty()) {
        return true;
    }
    return false;
}

void DevToolsPanel::setCanvasZoom(float zoom, SpineCharacter& character, VfxLayersD3D11& vfxLayers) {
    m_canvasZoom = std::clamp(round2(zoom), 0.25f, 2.0f);
    character.setDevCanvasZoom(m_canvasZoom);
    vfxLayers.debugViewScale = m_canvasZoom;
}

void DevToolsPanel::toggleTab(bool& open, Tab tab, SpineCharacter& character,
                              VfxLayersD3D11& vfxLayers, const DevToolsRuntimeState& runtime) {
    if (open && m_drawerExpanded && m_activeTab == tab) {
        m_activeTab = Tab::Bones;
    } else {
        open = true;
        m_drawerExpanded = true;
        m_activeTab = tab;
    }
    (void)character;
    (void)vfxLayers;
    (void)runtime;
}

void DevToolsPanel::onClose(SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                            const DevToolsRuntimeState& runtime) {
    m_pickMode = false;
    m_hoveredBone.clear();
    m_hoveredSlot.clear();
    m_hitboxDrag.active = false;
    m_bokehMaskDragging = false;
    m_glitterMaskDragging = false;
    m_bokehManualMode = 0;
    vfxLayers.bokehPhaseLock = -1;
    vfxLayers.glitterPhaseLock = -1;
    vfxLayers.bokehFreeze = false;
    vfxLayers.glitterFreeze = false;
    setCanvasZoom(1.0f, character, vfxLayers);
    if (m_pureMode) {
        m_pureMode = false;
        character.setPureMode(false);
    }
    (void)runtime;
}

void DevToolsPanel::syncCharacterState(const SpineCharacter& character) {
    const auto& cfg = character.config();
    const void* skelData = character.skeleton() ? character.skeleton()->getData() : nullptr;
    if (m_loadedRootDir == cfg.rootDir && m_loadedSkeletonData == skelData) return;

    m_loadedRootDir = cfg.rootDir;
    m_loadedSkeletonData = skelData;
    m_initialPostProcess = cfg.postProcess;
    m_selectedSlots.clear();
    m_lastSelectedSlotIdx = -1;
    m_expandedSlotRule.clear();
    m_hoveredSlot.clear();
    m_hoveredBone.clear();
    m_selectedBone.clear();
    m_hitboxDrag.active = false;
    m_lastSubIdx = -1;
    m_maskTexDirty = true;
    m_jsonFiles.clear();
    m_jsonSelectedIdx = -1;
    m_jsonLoadedRelPath.clear();
    m_jsonEditorText.clear();
    m_jsonValid = true;
    m_jsonDirty = false;
    m_jsonErrorMsg.clear();

    scanSkeleton(character);
    syncEditablePlayRule(character);
}

void DevToolsPanel::scanSkeleton(const SpineCharacter& character) {
    m_boneOrder.clear();
    m_boneNodes.clear();
    m_rootBones.clear();
    m_roleMap.clear();
    m_controlMap.clear();
    m_collapsedBones.clear();
    m_slots.clear();
    m_talkAnims.clear();
    m_hasPat2Anims = false;
    m_hasPinchAnims = false;

    spine::Skeleton* skel = character.skeleton();
    if (!skel) return;
    spine::SkeletonData* data = skel->getData();
    if (!data) return;
    const auto& cfg = character.config();

    // Bones
    auto& bones = data->getBones();
    for (size_t i = 0; i < bones.size(); ++i) {
        spine::BoneData* b = bones[i];
        if (!b) continue;
        std::string name = safeName(b->getName());
        if (name.empty()) continue;
        std::string parentName = b->getParent() ? safeName(b->getParent()->getName()) : "";
        BoneNode node;
        node.name = name;
        node.parent = parentName;
        m_boneOrder.push_back(name);
        m_boneNodes[name] = std::move(node);
        m_roleMap[name] = "none";
    }
    for (const auto& name : m_boneOrder) {
        const std::string& parent = m_boneNodes[name].parent;
        if (!parent.empty() && m_boneNodes.contains(parent)) {
            m_boneNodes[parent].children.push_back(name);
        } else {
            m_rootBones.push_back(name);
        }
    }
    for (const auto& name : m_boneOrder) {
        if (!m_boneNodes[name].children.empty()) m_collapsedBones.insert(name);
    }

    // Seed existing roles from cfg.boneBindings + cameraBone + panBone
    for (const auto& [k, bb] : cfg.boneBindings) {
        if (!bb.control.empty() && bb.control != bb.hitbox) {
            m_controlMap[bb.hitbox] = bb.control;
        }
        if (m_roleMap.contains(bb.hitbox)) {
            m_roleMap[bb.hitbox] = seedRoleFromKey(k);
        }
    }
    if (!cfg.cameraBone.empty() && m_roleMap.contains(cfg.cameraBone)) {
        m_roleMap[cfg.cameraBone] = "camera";
    }
    if (!cfg.panBone.empty() && m_roleMap.contains(cfg.panBone)) {
        m_roleMap[cfg.panBone] = "pan";
    }

    // Animations scan for Talk / Pat2 / Pinch hints
    std::unordered_set<std::string> talkSet;
    const std::regex talkRe("^Talk_\\d+(_[MA])?$", std::regex::icase);
    const std::regex pat2Re("^Pat2(_\\d+)?(_[MA])?$", std::regex::icase);
    const std::regex pinchRe("(?:pinch|^Touch(?:End)?_\\d+(?:_[AM])?$)", std::regex::icase);
    for (const auto& anim : character.animationNames()) {
        if (std::regex_match(anim, talkRe)) {
            std::string stem = anim;
            if (stem.size() > 2 && (stem.ends_with("_M") || stem.ends_with("_A") ||
                                    stem.ends_with("_m") || stem.ends_with("_a"))) {
                stem.resize(stem.size() - 2);
            }
            talkSet.insert(stem);
        }
        if (std::regex_match(anim, pat2Re)) m_hasPat2Anims = true;
        if (std::regex_search(anim, pinchRe)) m_hasPinchAnims = true;
    }
    m_talkAnims.assign(talkSet.begin(), talkSet.end());
    std::sort(m_talkAnims.begin(), m_talkAnims.end());

    // Slots
    auto& slots = skel->getSlots();
    m_slots.reserve(slots.size());
    for (size_t i = 0; i < slots.size(); ++i) {
        spine::Slot* s = slots[i];
        if (!s) continue;
        SlotInfo info;
        info.index = static_cast<int>(i);
        info.name = safeName(s->getData().getName());
        if (spine::Attachment* att = s->getAttachment()) {
            info.attachmentName = safeName(att->getName());
            if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
                info.attachmentType = "Mesh";
                info.isMesh = true;
            } else if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
                info.attachmentType = "Region";
            } else {
                info.attachmentType = "Other";
            }
        }
        m_slots.push_back(std::move(info));
    }

    autoMapBoneRoles(character, false);
}

void DevToolsPanel::autoMapBoneRoles(const SpineCharacter& character, bool overwrite) {
    (void)character;
    auto hasRole = [&](const std::string& role) -> bool {
        for (const auto& [_, r] : m_roleMap) {
            if (r == role) return true;
        }
        return false;
    };
    auto findPriority = [&](const std::vector<std::regex>& list, const std::string& excl) -> std::string {
        for (const auto& re : list) {
            for (const auto& b : m_boneOrder) {
                if (b != excl && std::regex_search(b, re)) return b;
            }
        }
        return {};
    };
    auto assign = [&](const std::string& role, const std::vector<std::regex>& list,
                      const std::string& excl = "") -> std::string {
        if (!overwrite && hasRole(role)) {
            for (const auto& [b, r] : m_roleMap) {
                if (r == role) return b;
            }
        }
        std::string target = findPriority(list, excl);
        if (target.empty()) return {};
        for (auto& [b, r] : m_roleMap) {
            if (r == role) r = "none";
        }
        m_roleMap[target] = role;
        return target;
    };

    assign("eyeTrack", {std::regex("^touch_eye_key$", std::regex::icase),
                        std::regex("^touch_eye$", std::regex::icase),
                        std::regex("eye.*target|look", std::regex::icase),
                        std::regex("^head$", std::regex::icase)});
    const std::string patBone = assign("headpat", {std::regex("^touch_point(_?0?1)?$", std::regex::icase),
                                                   std::regex("pat(_?0?1)?", std::regex::icase),
                                                   std::regex("^head$", std::regex::icase)});
    if (m_hasPat2Anims) {
        assign("headpat2", {std::regex("^touch_point_?0?2$", std::regex::icase),
                            std::regex("pat.*2|touch.*2", std::regex::icase),
                            std::regex("^touch_point$", std::regex::icase)}, patBone);
    } else if (overwrite) {
        for (auto& [_, r] : m_roleMap) if (r == "headpat2") r = "none";
    }
    if (m_hasPinchAnims) {
        assign("cheek", {std::regex("^touch_cheek$", std::regex::icase),
                         std::regex("cheek|pinch", std::regex::icase)});
    } else if (overwrite) {
        for (auto& [_, r] : m_roleMap) if (r == "cheek") r = "none";
    }
}

void DevToolsPanel::setBoneRole(const std::string& boneName, const std::string& role, SpineCharacter& character) {
    if (boneName.empty()) return;
    if (role != "none") {
        for (auto& [k, v] : m_roleMap) {
            if (k != boneName && v == role) v = "none";
        }
    }
    m_roleMap[boneName] = role;
    syncBoneRolesToConfig(character);
}

void DevToolsPanel::syncBoneRolesToConfig(SpineCharacter& character) {
    CharacterConfig& cfg = character.mutableConfig();
    cfg.cameraBone.clear();
    cfg.panBone.clear();
    cfg.pat1Bone.clear();
    cfg.pat2Bone.clear();
    cfg.talkBone.clear();
    cfg.lookBone.clear();
    cfg.cheekBone.clear();

    std::string defaultRotControl;
    for (const auto& b : m_boneOrder) {
        if (toLowerAscii(b) == "touch_point_rot") { defaultRotControl = b; break; }
    }

    auto setBinding = [&](const std::string& key, const std::string& hitbox) {
        std::string ctrl = hitbox;
        if (auto it = m_controlMap.find(hitbox); it != m_controlMap.end() && !it->second.empty()) {
            ctrl = it->second;
        } else if (key == "pat2" && !defaultRotControl.empty() && defaultRotControl != hitbox) {
            ctrl = defaultRotControl;
        }
        cfg.boneBindings[key] = {hitbox, ctrl};
    };

    for (const char* k : {"pat1", "pat2", "talk", "look", "cheek"}) {
        cfg.boneBindings.erase(k);
    }

    for (const auto& name : m_boneOrder) {
        auto it = m_roleMap.find(name);
        if (it == m_roleMap.end() || it->second == "none") continue;
        const std::string& r = it->second;
        if (r == "camera" && cfg.cameraBone.empty()) cfg.cameraBone = name;
        else if (r == "pan" && cfg.panBone.empty()) cfg.panBone = name;
        else if (r == "headpat" && cfg.pat1Bone.empty()) { cfg.pat1Bone = name; setBinding("pat1", name); }
        else if (r == "headpat2" && cfg.pat2Bone.empty()) { cfg.pat2Bone = name; setBinding("pat2", name); }
        else if (r == "cheek" && cfg.cheekBone.empty()) { cfg.cheekBone = name; setBinding("cheek", name); }
        else if (r == "eyeTrack" && cfg.lookBone.empty()) { cfg.lookBone = name; setBinding("look", name); }
        else if (r == "talk" && cfg.talkBone.empty()) { cfg.talkBone = name; setBinding("talk", name); }
    }
    if (auto it = cfg.boneBindings.find("talk2"); it != cfg.boneBindings.end()) {
        cfg.talk2Bone = it->second.hitbox;
    }

    cfg.boneOrder.clear();
    for (const char* k : {"pat1", "pat2", "cheek", "talk", "talk2", "look"}) {
        if (cfg.boneBindings.contains(k)) cfg.boneOrder.emplace_back(k);
    }
    for (const auto& [k, _] : cfg.boneBindings) {
        if (k == "camera" || k == "pan") continue;
        if (std::find(cfg.boneOrder.begin(), cfg.boneOrder.end(), k) == cfg.boneOrder.end()) {
            cfg.boneOrder.push_back(k);
        }
    }
    character.rebuildBoneAnchors();
}

void DevToolsPanel::expandBoneAncestors(const std::string& boneName) {
    auto it = m_boneNodes.find(boneName);
    if (it == m_boneNodes.end()) return;
    std::string p = it->second.parent;
    while (!p.empty()) {
        m_collapsedBones.erase(p);
        auto pit = m_boneNodes.find(p);
        if (pit == m_boneNodes.end()) break;
        p = pit->second.parent;
    }
}

void DevToolsPanel::applySlotOverridesLive(CharacterConfig& cfg, SpineCharacter& character) {
    // Keep wildcards before exact names (1:1 CharacterObject.js / CharacterConfig.cpp)
    std::stable_sort(cfg.slotOverrides.begin(), cfg.slotOverrides.end(),
                     [](const SlotOverrideRule& a, const SlotOverrideRule& b) {
                         const bool aw = a.pattern.find('*') != std::string::npos;
                         const bool bw = b.pattern.find('*') != std::string::npos;
                         return aw && !bw;
                     });
    character.applySlotOverrides(cfg.slotOverrides);
    character.applyPoseNow();
}

void DevToolsPanel::syncEditablePlayRule(const SpineCharacter& character) {
    const CharacterConfig& cfg = character.config();
    m_editablePlayRule = json::object();
    json raw;
    if (readJsonFile(cfg.rootDir / "playRule.json", raw) && raw.is_object()) {
        const json emptyObj = json::object();
        const json* charRule = nullptr;
        if (!cfg.sid.empty() && cfg.sid != "default" && raw.contains(cfg.sid) && raw[cfg.sid].is_object())
            charRule = &raw[cfg.sid];
        else if (!cfg.resourceId.empty() && raw.contains(cfg.resourceId) && raw[cfg.resourceId].is_object())
            charRule = &raw[cfg.resourceId];
        const json& cr = charRule ? *charRule : emptyObj;
        const json& dr = (raw.contains("default") && raw["default"].is_object()) ? raw["default"]
                         : (raw.contains("-1") && raw["-1"].is_object()) ? raw["-1"] : emptyObj;
        const json& er = (raw.contains("0") && raw["0"].is_object()) ? raw["0"] : emptyObj;

        auto pick = [&](const char* k) -> const json* {
            if (cr.contains(k) && !cr[k].is_null()) return &cr[k];
            if (dr.contains(k) && !dr[k].is_null()) return &dr[k];
            return nullptr;
        };
        if (const json* v = pick("start")) m_editablePlayRule["start"] = *v;
        if (const json* v = pick("idle")) m_editablePlayRule["idle"] = *v;
        if (const json* v = pick("home")) m_editablePlayRule["home"] = *v;
        if (const json* v = pick("additionalanim")) m_editablePlayRule["additionalanim"] = *v;
        if (const json* v = pick("idle_r")) m_editablePlayRule["idle_r"] = *v;
        else if (er.contains("idle_r")) m_editablePlayRule["idle_r"] = er["idle_r"];
        if (const json* v = pick("pat1")) m_editablePlayRule["pat1"] = *v;
        else if (const json* p = pick("pat")) m_editablePlayRule["pat1"] = *p;
        if (const json* v = pick("pat2")) m_editablePlayRule["pat2"] = *v;
        else if (er.contains("pat2")) m_editablePlayRule["pat2"] = er["pat2"];
        if (const json* v = pick("look")) m_editablePlayRule["look"] = *v;
        if (const json* v = pick("cheek")) m_editablePlayRule["cheek"] = *v;
        else if (const json* c = pick("chin")) m_editablePlayRule["cheek"] = *c;
        if (const json* v = pick("talkMix")) m_editablePlayRule["talkMix"] = *v;
    }

    auto unwrapMainArr = [&](const char* key) {
        if (!m_editablePlayRule.contains(key)) return;
        json& v = m_editablePlayRule[key];
        if (v.is_object() && v.contains("main") && v["main"].is_array()) {
            json arr = std::move(v["main"]);
            m_editablePlayRule[key] = std::move(arr);
        }
    };
    unwrapMainArr("start");
    unwrapMainArr("idle");

    auto isNonEmptyArr = [&](const char* key) {
        return m_editablePlayRule.contains(key) && m_editablePlayRule[key].is_array() && !m_editablePlayRule[key].empty();
    };

    if ((!isNonEmptyArr("start") || !isNonEmptyArr("idle")) &&
        m_editablePlayRule.contains("home") && m_editablePlayRule["home"].is_object() &&
        m_editablePlayRule["home"].contains("main") && m_editablePlayRule["home"]["main"].is_array()) {
        const json& hm = m_editablePlayRule["home"]["main"];
        json homeStart = json::array();
        json homeIdle = json::array();
        json homeOverlays = json::array();
        for (const auto& item : hm) {
            if (!item.is_object()) continue;
            const int slot = (item.contains("slot") && item["slot"].is_number()) ? item["slot"].get<int>() : 0;
            const std::string nm = (item.contains("name") && item["name"].is_string()) ? item["name"].get<std::string>() : "";
            const bool loop = (item.contains("loop") && item["loop"].is_boolean()) ? item["loop"].get<bool>() : false;
            if (slot != 0) {
                homeOverlays.push_back(item);
            } else if (containsIcase(nm, "start") || (!loop && !containsIcase(nm, "idle"))) {
                homeStart.push_back(item);
            } else {
                homeIdle.push_back(item);
            }
        }
        if (!isNonEmptyArr("start") && !homeStart.empty()) {
            m_editablePlayRule["start"] = std::move(homeStart);
        }
        if (!isNonEmptyArr("idle")) {
            if (!homeIdle.empty()) m_editablePlayRule["idle"] = std::move(homeIdle);
            else if (!hm.empty()) m_editablePlayRule["idle"] = hm;
        }
        if (!homeOverlays.empty() && !isNonEmptyArr("additionalanim")) {
            m_editablePlayRule["additionalanim"] = std::move(homeOverlays);
        }
    }

    const auto& animNames = character.animationNames();
    if (!isNonEmptyArr("start")) {
        std::string startAnim;
        for (const auto& e : cfg.startAnims) {
            if (e.slot == 0 && !e.name.empty()) { startAnim = e.name; break; }
        }
        if (startAnim.empty()) {
            for (const auto& e : cfg.startAnims) {
                if (!e.name.empty()) { startAnim = e.name; break; }
            }
        }
        if (startAnim.empty()) {
            for (const auto& n : animNames) {
                if (toLowerAscii(n) == "start_idle_01") { startAnim = n; break; }
            }
        }
        if (startAnim.empty()) {
            for (const auto& n : animNames) {
                if (containsIcase(n, "start")) { startAnim = n; break; }
            }
        }
        if (!startAnim.empty()) {
            m_editablePlayRule["start"] = json::array({json{{"name", startAnim}, {"slot", 0}}});
        }
    }

    if (!isNonEmptyArr("idle")) {
        std::string idleAnim;
        for (const auto& e : cfg.idleAnims) {
            if (e.slot == 0 && !e.name.empty()) { idleAnim = e.name; break; }
        }
        if (idleAnim.empty()) {
            for (const auto& e : cfg.idleAnims) {
                if (!e.name.empty()) { idleAnim = e.name; break; }
            }
        }
        if (idleAnim.empty()) {
            for (const auto& n : animNames) {
                if (toLowerAscii(n) == "idle_01") { idleAnim = n; break; }
            }
        }
        if (idleAnim.empty()) {
            for (const auto& n : animNames) {
                const std::string low = toLowerAscii(n);
                const bool endsWithR = low.size() >= 2 && low.substr(low.size() - 2) == "_r";
                if (low.find("idle") != std::string::npos && low.find("start") == std::string::npos && !endsWithR) {
                    idleAnim = n;
                    break;
                }
            }
        }
        if (!idleAnim.empty()) {
            m_editablePlayRule["idle"] = json::array({json{{"name", idleAnim}, {"slot", 0}, {"loop", true}}});
        }
    }
}

void DevToolsPanel::applyPlayRuleLive(CharacterConfig& cfg) {
    applyPlayRuleJson(m_editablePlayRule.dump(), cfg);
}

void DevToolsPanel::previewSubtitleRow(const CharacterConfig& cfg, size_t idx, bool withAudio,
                                       const DevToolsRuntimeState& runtime) {
    if (idx >= cfg.subtitles.size()) return;
    m_lastSubIdx = static_cast<int>(idx);
    const auto& entry = cfg.subtitles[idx];
    const std::string prevText = (entry.append && idx > 0) ? cfg.subtitles[idx - 1].subtitle : "";

    if (withAudio && runtime.audio && !entry.file.empty()) {
        fs::path audioPath = entry.audioPath;
        if (audioPath.empty() && runtime.touchPhysics) {
            const auto vr = runtime.touchPhysics->resolveVoice(entry.file);
            if (vr.foundAudio) audioPath = vr.audioPath;
        }
        std::error_code ec;
        if (audioPath.empty()) {
            fs::path p1 = cfg.rootDir / "voice" / fs::path(reinterpret_cast<const char8_t*>(entry.file.c_str()));
            if (fs::exists(p1, ec)) audioPath = p1;
        }
        if (!audioPath.empty() && fs::exists(audioPath, ec)) {
            runtime.audio->playVoice(audioPath);
        }
    }
    if (runtime.touchPhysics) {
        runtime.touchPhysics->previewSubtitle(entry.subtitle, prevText, m_subPinned);
    }
}

static std::vector<std::pair<std::string, std::pair<size_t, size_t>>> detectAMPairsRaw(const json& arr) {
    std::vector<std::pair<std::string, std::pair<size_t, size_t>>> out;
    if (!arr.is_array()) return out;
    std::unordered_map<std::string, std::pair<int, int>> byStem;
    std::vector<std::string> order;
    for (size_t i = 0; i < arr.size(); ++i) {
        if (!arr[i].is_object() || !arr[i].contains("name") || !arr[i]["name"].is_string()) continue;
        const std::string name = arr[i]["name"].get<std::string>();
        if (name.size() < 3 || name[name.size() - 2] != '_') continue;
        const char suf = static_cast<char>(std::toupper(static_cast<unsigned char>(name.back())));
        if (suf != 'A' && suf != 'M') continue;
        const std::string stem = name.substr(0, name.size() - 2);
        auto& slot = byStem[stem];
        if (slot.first == 0 && slot.second == 0) { slot = {-1, -1}; order.push_back(stem); }
        if (suf == 'A') slot.first = static_cast<int>(i);
        else slot.second = static_cast<int>(i);
    }
    for (const auto& stem : order) {
        const auto& p = byStem[stem];
        if (p.first >= 0 && p.second >= 0) {
            out.push_back({stem, {static_cast<size_t>(p.first), static_cast<size_t>(p.second)}});
        }
    }
    return out;
}

void DevToolsPanel::swapAMPairsInArray(json& arr, const std::vector<AMPair>& pairs) {
    if (!arr.is_array()) return;
    for (const auto& p : pairs) {
        if (p.idxA >= arr.size() || p.idxM >= arr.size()) continue;
        json itemA = arr[p.idxA];
        json itemM = arr[p.idxM];
        const json slotA = itemA.contains("slot") ? itemA["slot"] : json(0);
        const json slotM = itemM.contains("slot") ? itemM["slot"] : json(0);
        itemA["slot"] = slotM;
        itemM["slot"] = slotA;
        arr[p.idxA] = std::move(itemM);
        arr[p.idxM] = std::move(itemA);
    }
}

void DevToolsPanel::swapAllAMPairs(CharacterConfig& cfg) {
    int count = 0;
    const std::unordered_set<std::string> nonInteractive = {"start", "idle", "home", "idle_r", "additionalanim", "talkMix"};
    for (auto it = m_editablePlayRule.begin(); it != m_editablePlayRule.end(); ++it) {
        if (nonInteractive.contains(it.key()) || !it.value().is_object()) continue;
        for (auto sit = it.value().begin(); sit != it.value().end(); ++sit) {
            if (!sit.value().is_array()) continue;
            auto raw = detectAMPairsRaw(sit.value());
            if (raw.empty()) continue;
            std::vector<AMPair> pairs;
            for (const auto& r : raw) pairs.push_back({r.first, r.second.first, r.second.second});
            swapAMPairsInArray(sit.value(), pairs);
            count += static_cast<int>(pairs.size());
        }
    }
    if (count > 0) {
        applyPlayRuleLive(cfg);
        setStatus("Swapped " + std::to_string(count) + " _A/_M pairs");
    }
}

// ============================================================================
// Main Draw Entrypoint
// ============================================================================
void DevToolsPanel::draw(bool& open, SpineCharacter& character, PostProcessD3D11& postProcess,
                         VfxLayersD3D11& vfxLayers, ClickFxD3D11& clickFx,
                         const DevToolsRuntimeState& runtime) {
    const ImGuiIO& io = ImGui::GetIO();
    if (m_statusTimer > 0.0f) {
        m_statusTimer -= io.DeltaTime;
        if (m_statusTimer <= 0.0f) m_statusMsg.clear();
    }

    syncCharacterState(character);

    // Keep VFX phase lock / freeze synced with active tab
    if (open && m_drawerExpanded && m_activeTab == Tab::Bokeh) {
        vfxLayers.bokehPhaseLock = m_bokehPhaseLock;
        vfxLayers.glitterPhaseLock = -1;
        vfxLayers.glitterFreeze = false;
        vfxLayers.debugViewScale = m_canvasZoom;
    } else if (open && m_drawerExpanded && m_activeTab == Tab::Glitter) {
        vfxLayers.glitterPhaseLock = m_glitterPhaseLock;
        vfxLayers.bokehPhaseLock = -1;
        vfxLayers.bokehFreeze = false;
        vfxLayers.debugViewScale = m_canvasZoom;
    } else {
        vfxLayers.bokehPhaseLock = -1;
        vfxLayers.glitterPhaseLock = -1;
        vfxLayers.bokehFreeze = false;
        vfxLayers.glitterFreeze = false;
        vfxLayers.debugViewScale = m_canvasZoom;
    }

    // Track tab switch to clear transient hover state
    if (m_activeTab != m_prevTab) {
        m_hoveredSlot.clear();
        m_maskTexDirty = true;
        m_prevTab = m_activeTab;
    }

    if (character.isLoaded()) {
        drawCanvasOverlays(open, character, vfxLayers, runtime);
    }

    if (!open) return;

    const float dispW = io.DisplaySize.x;
    const float dispH = io.DisplaySize.y;
    const float maxDrawerW = std::min(680.0f, std::max(280.0f, dispW * 0.78f));
    m_drawerWidth = std::clamp(m_drawerWidth, 280.0f, maxDrawerW);

    drawRail(open, character, vfxLayers, runtime);
    if (!open) return;

    if (m_drawerExpanded) {
        const float drawerX = m_dockRight ? (dispW - kRailW - m_drawerWidth) : kRailW;
        ImGui::SetNextWindowPos(ImVec2(drawerX, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(m_drawerWidth, dispH), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(kColDrawerBg));

        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar;
        if (ImGui::Begin("##DevToolsDrawer", nullptr, flags)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float borderX = m_dockRight ? drawerX : (drawerX + m_drawerWidth - 1.0f);
            dl->AddLine(ImVec2(borderX, 0.0f), ImVec2(borderX, dispH), kColBorder, 1.0f);

            drawDrawerHeader(character);

            CharacterConfig& cfg = character.mutableConfig();
            const float bodyH = std::max(60.0f, ImGui::GetContentRegionAvail().y - kFooterH);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
            if (ImGui::BeginChild("##DrawerBody", ImVec2(0.0f, bodyH), ImGuiChildFlags_AlwaysUseWindowPadding)) {
                if (!character.isLoaded()) {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "No character loaded.");
                } else {
                    switch (m_activeTab) {
                    case Tab::Bones: drawBonesTab(cfg, character, runtime); break;
                    case Tab::Slots: drawSlotsTab(cfg, character, vfxLayers); break;
                    case Tab::Anims: drawAnimsTab(character, postProcess, vfxLayers, runtime); break;
                    case Tab::PlayRule: drawPlayRuleTab(cfg); break;
                    case Tab::Subtitles: drawSubtitlesTab(cfg, character, runtime); break;
                    case Tab::Bokeh: drawBokehTab(cfg, character, vfxLayers); break;
                    case Tab::Glitter: drawGlitterTab(cfg, character, vfxLayers); break;
                    case Tab::PostProcess: drawPostProcessTab(cfg, postProcess, vfxLayers, clickFx, runtime); break;
                    case Tab::JsonEditor: drawJsonEditorTab(cfg, character, postProcess, vfxLayers, runtime); break;
                    default: break;
                    }
                }
            }
            ImGui::EndChild();
            ImGui::PopStyleVar();

            drawDrawerFooter(cfg, character, postProcess, vfxLayers, runtime);

            if (m_openExportModal) {
                ImGui::OpenPopup("Export to BA-MemorialLobby-FX");
                m_openExportModal = false;
            }
            drawExportModal(cfg);
        }
        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);

        // Inner edge resize handle
        const float edgeX = m_dockRight ? drawerX : (drawerX + m_drawerWidth);
        const bool overEdge = std::abs(io.MousePos.x - edgeX) <= 5.0f && io.MousePos.y >= 0.0f && io.MousePos.y <= dispH;
        if (overEdge || m_resizing) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            ImGui::GetForegroundDrawList()->AddRectFilled(
                ImVec2(edgeX - 2.0f, 0.0f), ImVec2(edgeX + 2.0f, dispH), IM_COL32(18, 138, 250, 120));
        }
        if (overEdge && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_resizing = true;
        }
        if (m_resizing) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                const float nextW = m_dockRight ? (dispW - kRailW - io.MousePos.x) : (io.MousePos.x - kRailW);
                m_drawerWidth = std::clamp(nextW, 280.0f, maxDrawerW);
            } else {
                m_resizing = false;
            }
        }
    }

    drawBottomTimeline(character, runtime);
    if (m_jsonPopoutOpen && character.isLoaded()) {
        drawJsonPopoutWindow(character.mutableConfig(), character, postProcess, vfxLayers, runtime);
    }
}

// ============================================================================
// 44px Vertical Icon Rail
// ============================================================================
void DevToolsPanel::drawRail(bool& open, SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                             const DevToolsRuntimeState& runtime) {
    const ImGuiIO& io = ImGui::GetIO();
    const float dispW = io.DisplaySize.x;
    const float dispH = io.DisplaySize.y;
    const float railX = m_dockRight ? (dispW - kRailW) : 0.0f;

    ImGui::SetNextWindowPos(ImVec2(railX, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(kRailW, dispH), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(5.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 6.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(kColRailBg));

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar;
    if (ImGui::Begin("##DevToolsRail", nullptr, flags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float borderX = m_dockRight ? railX : (railX + kRailW - 1.0f);
        dl->AddLine(ImVec2(borderX, 0.0f), ImVec2(borderX, dispH), kColBorder, 1.0f);

        auto railBtn = [&](const char* id, int iconId, const char* tooltip, bool active, bool selected, bool isClose = false) -> bool {
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const bool pressed = ImGui::InvisibleButton(id, ImVec2(34.0f, 34.0f));
            const bool hovered = ImGui::IsItemHovered();
            const ImVec2 pMax(pos.x + 34.0f, pos.y + 34.0f);

            ImU32 bg = 0;
            ImU32 bd = 0;
            ImU32 ic = IM_COL32(148, 163, 184, 255);
            if (isClose && hovered) {
                bg = IM_COL32(239, 68, 68, 48);
                bd = IM_COL32(239, 68, 68, 100);
                ic = kColRed;
            } else if (active) {
                bg = kColAccentSoft;
                bd = kColAccentBorder;
                ic = IM_COL32(255, 255, 255, 255);
            } else if (hovered) {
                bg = IM_COL32(148, 163, 184, 34);
                ic = IM_COL32(241, 245, 249, 255);
            } else if (selected) {
                bg = IM_COL32(148, 163, 184, 20);
                ic = IM_COL32(203, 213, 225, 255);
            }
            if (bg) dl->AddRectFilled(pos, pMax, bg, 6.0f);
            if (bd) dl->AddRect(pos, pMax, bd, 6.0f, 0, 1.0f);
            if (active) {
                const float barX = m_dockRight ? (railX + kRailW - 3.0f) : railX;
                dl->AddRectFilled(ImVec2(barX, pos.y + 6.0f), ImVec2(barX + 3.0f, pMax.y - 6.0f), kColAccent, 2.0f);
            }
            drawSvgRailIcon(dl, ImVec2(pos.x + 17.0f, pos.y + 17.0f), iconId, ic);
            if (hovered && tooltip) ImGui::SetTooltip("%s", tooltip);
            return pressed;
        };

        for (int i = 0; i < static_cast<int>(Tab::Count); ++i) {
            char bid[24]{};
            std::snprintf(bid, sizeof(bid), "##rail_%d", i);
            const bool isSel = (static_cast<int>(m_activeTab) == i);
            if (railBtn(bid, i, kTabTooltips[i], isSel && m_drawerExpanded, isSel)) {
                if (isSel) m_drawerExpanded = !m_drawerExpanded;
                else { m_activeTab = static_cast<Tab>(i); m_drawerExpanded = true; }
            }
        }

        // Bottom utility buttons
        const float footerTopY = std::max(ImGui::GetCursorPosY() + 8.0f, dispH - 124.0f);
        ImGui::SetCursorPosY(footerTopY);
        if (railBtn("##rail_flip", 10, m_dockRight ? "Dock Left" : "Dock Right", false, false)) {
            m_dockRight = !m_dockRight;
        }
        if (railBtn("##rail_tl", 11, "Toggle Bottom Timeline", m_timelineOpen, false)) {
            m_timelineOpen = !m_timelineOpen;
        }
        if (railBtn("##rail_close", 12, "Hide All (F2)", false, false, true)) {
            open = false;
            onClose(character, vfxLayers, runtime);
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
}

// ============================================================================
// Header & Sticky Footer
// ============================================================================
void DevToolsPanel::drawDrawerHeader(const SpineCharacter& character) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    constexpr float kHdrH = 48.0f;
    dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + kHdrH), kColHeaderBg);
    dl->AddLine(ImVec2(p0.x, p0.y + kHdrH), ImVec2(p0.x + w, p0.y + kHdrH), kColBorder, 1.0f);

    const char* title = kTabTitles[std::clamp(static_cast<int>(m_activeTab), 0, static_cast<int>(Tab::Count) - 1)];
    ImGui::SetCursorScreenPos(ImVec2(p0.x + 12.0f, p0.y + 8.0f));
    ImGui::TextColored(ImVec4(0.973f, 0.980f, 0.988f, 1.0f), "%s", title);

    if (!m_statusMsg.empty()) {
        const ImVec2 sz = ImGui::CalcTextSize(m_statusMsg.c_str());
        const float bx = p0.x + w - sz.x - 24.0f;
        const float by = p0.y + 7.0f;
        const ImU32 bg = m_statusIsError ? IM_COL32(239, 68, 68, 48) : IM_COL32(16, 185, 129, 46);
        const ImU32 bd = m_statusIsError ? IM_COL32(239, 68, 68, 120) : IM_COL32(16, 185, 129, 110);
        const ImU32 tc = m_statusIsError ? kColRed : kColGreen;
        dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + sz.x + 14.0f, by + sz.y + 4.0f), bg, 9.0f);
        dl->AddRect(ImVec2(bx, by), ImVec2(bx + sz.x + 14.0f, by + sz.y + 4.0f), bd, 9.0f);
        dl->AddText(ImVec2(bx + 7.0f, by + 2.0f), tc, m_statusMsg.c_str());
    }

    auto hasRole = [&](const char* r) {
        for (const auto& [_, val] : m_roleMap) if (val == r) return true;
        return false;
    };
    std::string badge = "look " + std::string(hasRole("eyeTrack") ? "ok" : "-") +
                        " | pat " + std::string(hasRole("headpat") ? "ok" : "-");
    if (m_hasPat2Anims) badge += " | pat2 " + std::string(hasRole("headpat2") ? "ok" : "?");
    if (m_hasPinchAnims) badge += " | cheek " + std::string(hasRole("cheek") ? "ok" : "?");
    badge += " | talk: " + std::to_string(m_talkAnims.size());
    if (character.isLoaded() && !character.config().sid.empty()) {
        badge += " | " + character.config().sid;
    }

    ImGui::SetCursorScreenPos(ImVec2(p0.x + 12.0f, p0.y + 28.0f));
    ImGui::TextColored(ImVec4(0.580f, 0.639f, 0.722f, 1.0f), "%s", badge.c_str());
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + kHdrH));
}

void DevToolsPanel::drawDrawerFooter(CharacterConfig& cfg, SpineCharacter& character,
                                     PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                                     const DevToolsRuntimeState& runtime) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + kFooterH), kColHeaderBg);
    dl->AddLine(p0, ImVec2(p0.x + w, p0.y), kColBorder, 1.0f);

    ImGui::SetCursorScreenPos(ImVec2(p0.x + 10.0f, p0.y + 9.0f));
    std::string err;

    switch (m_activeTab) {
    case Tab::Bones: {
        bool hbOn = runtime.showHitboxes && *runtime.showHitboxes;
        pushGlassBtnStyle(hbOn);
        if (ImGui::Button(hbOn ? "Hitboxes: ON" : "Hitboxes: OFF", ImVec2(110.0f, 24.0f)) && runtime.showHitboxes) {
            *runtime.showHitboxes = !*runtime.showHitboxes;
        }
        popGlassBtnStyle();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save info.json", ImVec2(-10.0f, 24.0f))) {
            if (saveInfoJson(cfg, cfg.rootDir / "info.json", err)) setStatus("Saved info.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::Slots: {
        pushGlassBtnStyle(false);
        if (ImGui::Button("Copy info.json", ImVec2(120.0f, 24.0f))) {
            const json doc = json{{cfg.sid.empty() ? "default" : cfg.sid, buildInfoEntryJson(cfg)}};
            ImGui::SetClipboardText(doc.dump(2).c_str());
            setStatus("Copied info.json");
        }
        popGlassBtnStyle();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save info.json", ImVec2(-10.0f, 24.0f))) {
            if (saveInfoJson(cfg, cfg.rootDir / "info.json", err)) setStatus("Saved info.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::Anims: {
        pushGlassBtnStyle(false);
        if (ImGui::Button("Reset Idle", ImVec2(110.0f, 24.0f))) {
            character.resetToIdlePose();
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear T1", ImVec2(-10.0f, 24.0f))) {
            character.clearTrack(1);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::PlayRule: {
        int totalPairs = 0;
        const std::unordered_set<std::string> nonInt = {"start", "idle", "home", "idle_r", "additionalanim", "talkMix"};
        for (auto it = m_editablePlayRule.begin(); it != m_editablePlayRule.end(); ++it) {
            if (nonInt.contains(it.key()) || !it.value().is_object()) continue;
            for (auto sit = it.value().begin(); sit != it.value().end(); ++sit) {
                if (sit.value().is_array()) totalPairs += static_cast<int>(detectAMPairsRaw(sit.value()).size());
            }
        }
        ImGui::BeginDisabled(totalPairs == 0);
        pushGlassBtnStyle(false);
        if (ImGui::Button("Swap All _A <-> _M", ImVec2(150.0f, 24.0f))) {
            swapAllAMPairs(cfg);
        }
        popGlassBtnStyle();
        ImGui::EndDisabled();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save playRule.json", ImVec2(-10.0f, 24.0f))) {
            if (savePlayRuleJson(cfg, err)) setStatus("Saved playRule.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::Subtitles: {
        ImGui::TextColored(ImVec4(0.580f, 0.639f, 0.722f, 1.0f), "%zu lines", cfg.subtitles.size());
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save subtitles.json", ImVec2(-10.0f, 24.0f))) {
            if (saveSubtitlesJson(cfg, err)) setStatus("Saved subtitles.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::Bokeh: {
        pushGlassBtnStyle(false);
        if (ImGui::Button("Copy bokeh.json", ImVec2(126.0f, 24.0f))) {
            ImGui::SetClipboardText(buildBokehJsonSnippet(vfxLayers, nullptr).dump(2).c_str());
            setStatus("Copied bokeh.json");
        }
        popGlassBtnStyle();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save bokeh.json", ImVec2(-10.0f, 24.0f))) {
            if (saveBokehJson(cfg, vfxLayers, err)) setStatus("Saved bokeh.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::Glitter: {
        pushGlassBtnStyle(false);
        if (ImGui::Button("Copy glitter.json", ImVec2(126.0f, 24.0f))) {
            ImGui::SetClipboardText(buildGlitterJsonSnippet(vfxLayers, nullptr).dump(2).c_str());
            setStatus("Copied glitter.json");
        }
        popGlassBtnStyle();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save glitter.json", ImVec2(-10.0f, 24.0f))) {
            if (saveGlitterJson(cfg, vfxLayers, err)) setStatus("Saved glitter.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::PostProcess: {
        pushGlassBtnStyle(false);
        if (ImGui::Button("Reset URP", ImVec2(78.0f, 24.0f))) {
            cfg.postProcess = m_initialPostProcess;
            postProcess.stopIntro(cfg.postProcess);
            setStatus("URP reset");
        }
        ImGui::SameLine();
        if (ImGui::Button("Export WE...", ImVec2(88.0f, 24.0f))) {
            m_openExportModal = true;
        }
        popGlassBtnStyle();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save effects", ImVec2(-10.0f, 24.0f))) {
            if (saveEffectsJson(cfg, err)) setStatus("Saved effects/*.json!");
            else setStatus("Err: " + err, true);
        }
        popGlassBtnStyle();
        break;
    }
    case Tab::JsonEditor: {
        pushGlassBtnStyle(false);
        ImGui::BeginDisabled(m_jsonLoadedRelPath.empty());
        if (ImGui::Button("Reload", ImVec2(78.0f, 24.0f))) {
            loadSelectedJsonFile(cfg);
            setStatus("Reloaded JSON");
        }
        ImGui::EndDisabled();
        popGlassBtnStyle();
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_jsonValid || m_jsonLoadedRelPath.empty());
        pushGlassBtnStyle(true);
        if (ImGui::Button("Save & Apply", ImVec2(-10.0f, 24.0f))) {
            if (saveAndApplyRawJson(cfg, character, postProcess, vfxLayers, runtime, err)) {
                setStatus("Saved & applied!");
            } else {
                setStatus("Err: " + err, true);
            }
        }
        popGlassBtnStyle();
        ImGui::EndDisabled();
        break;
    }
    default:
        break;
    }
}

// ============================================================================
// Bottom Timeline Scrubber (DevBonePicker.vue)
// ============================================================================
void DevToolsPanel::drawBottomTimeline(SpineCharacter& character, const DevToolsRuntimeState& runtime) {
    const ImGuiIO& io = ImGui::GetIO();
    const float dispW = io.DisplaySize.x;
    const float dispH = io.DisplaySize.y;
    const float sideOffset = totalDockWidth();

    if (!m_timelineOpen) {
        const float px = m_dockRight ? (dispW - sideOffset - 98.0f) : (sideOffset + 10.0f);
        ImGui::SetNextWindowPos(ImVec2(px, dispH - 36.0f), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(kColDrawerBg));
        ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(kColBorder));
        if (ImGui::Begin("##TimelinePill", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing)) {
            if (ImGui::Button("^ Timeline")) m_timelineOpen = true;
        }
        ImGui::End();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(4);
        return;
    }

    const float tlX = m_dockRight ? 0.0f : sideOffset;
    const float tlW = std::max(260.0f, dispW - sideOffset);
    ImGui::SetNextWindowPos(ImVec2(tlX, dispH - kTimelineH), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(tlW, kTimelineH), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImGui::ColorConvertU32ToFloat4(kColDrawerBg));

    if (ImGui::Begin("##DevToolsTimeline", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddLine(ImVec2(tlX, dispH - kTimelineH), ImVec2(tlX + tlW, dispH - kTimelineH), kColBorder, 1.0f);

        const SpineCharacter::TrackInfo info = character.getTrackInfo(m_timelineTrack);

        // Top row
        pushGlassBtnStyle(m_timelineTrack == 0);
        if (ImGui::Button("T0", ImVec2(32.0f, 22.0f))) m_timelineTrack = 0;
        popGlassBtnStyle();
        ImGui::SameLine(0.0f, 2.0f);
        pushGlassBtnStyle(m_timelineTrack == 1);
        if (ImGui::Button("T1", ImVec2(32.0f, 22.0f))) m_timelineTrack = 1;
        popGlassBtnStyle();

        ImGui::SameLine();
        pushGlassBtnStyle(false);
        if (ImGui::Button("Clear T1")) character.clearTrack(1);
        ImGui::SameLine();
        if (ImGui::Button("Reset Idle")) character.resetToIdlePose();
        popGlassBtnStyle();

        ImGui::SameLine();
        pushGlassBtnStyle(m_timelineLoop);
        if (ImGui::Button(m_timelineLoop ? "Loop: ON" : "Loop: OFF")) m_timelineLoop = !m_timelineLoop;
        popGlassBtnStyle();

        ImGui::SameLine();
        pushGlassBtnStyle(m_pureMode);
        if (ImGui::Button(m_pureMode ? "Isolate: ON" : "Isolate: OFF")) {
            m_pureMode = !m_pureMode;
            if (m_pureMode && runtime.touchPhysics) runtime.touchPhysics->resetTouchState();
            character.setPureMode(m_pureMode);
        }
        popGlassBtnStyle();

        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.576f, 0.773f, 0.992f, 1.0f), "T%d: %s",
                           m_timelineTrack, info.name.empty() ? "-" : info.name.c_str());

        ImGui::SameLine(std::max(0.0f, ImGui::GetWindowWidth() - 34.0f));
        pushGlassBtnStyle(false, false, true);
        if (ImGui::Button("v##tl_hide", ImVec2(24.0f, 22.0f))) m_timelineOpen = false;
        popGlassBtnStyle();

        // Scrub row
        const bool hasTrack = !info.name.empty();
        ImGui::BeginDisabled(!hasTrack);
        pushGlassBtnStyle(false);
        if (ImGui::Button(info.paused ? "Play" : "Pause", ImVec2(48.0f, 22.0f))) {
            character.setTrackPaused(m_timelineTrack, !info.paused);
        }
        ImGui::SameLine();
        if (ImGui::Button("-0.05s")) { character.setTrackPaused(m_timelineTrack, true); character.seekTrack(m_timelineTrack, info.time - 0.05f); }
        ImGui::SameLine();
        if (ImGui::Button("-1f")) { character.setTrackPaused(m_timelineTrack, true); character.seekTrack(m_timelineTrack, info.time - 1.0f / 60.0f); }
        ImGui::SameLine();
        if (ImGui::Button("+1f")) { character.setTrackPaused(m_timelineTrack, true); character.seekTrack(m_timelineTrack, info.time + 1.0f / 60.0f); }
        ImGui::SameLine();
        if (ImGui::Button("+0.05s")) { character.setTrackPaused(m_timelineTrack, true); character.seekTrack(m_timelineTrack, info.time + 0.05f); }
        popGlassBtnStyle();
        ImGui::EndDisabled();

        ImGui::SameLine();
        const float sliderW = std::max(80.0f, ImGui::GetContentRegionAvail().x - 215.0f);
        const ImVec2 sliderPos = ImGui::GetCursorScreenPos();
        float curTime = info.time;
        ImGui::SetNextItemWidth(sliderW);
        ImGui::BeginDisabled(info.duration <= 0.0f);
        if (ImGui::SliderFloat("##tl_scrub", &curTime, 0.0f, std::max(0.001f, info.duration), "")) {
            character.setTrackPaused(m_timelineTrack, true);
            character.seekTrack(m_timelineTrack, curTime);
        }
        ImGui::EndDisabled();

        // Draw introCuts & Spine EventTimeline markers above scrubber
        if (info.duration > 0.0f && character.animationState()) {
            const float trackY0 = sliderPos.y - 4.0f;
            const float trackY1 = sliderPos.y + 22.0f;

            // Intro cuts
            const auto& cuts = character.config().introCuts;
            for (size_t i = 0; i < cuts.size(); ++i) {
                if (cuts[i].start < 0.0f || cuts[i].start > info.duration) continue;
                const float frac = cuts[i].start / info.duration;
                const float mx = sliderPos.x + frac * sliderW;
                dl->AddLine(ImVec2(mx, trackY0), ImVec2(mx, trackY1), IM_COL32(96, 165, 250, 220), 1.5f);
                if (io.MousePos.x >= mx - 4.0f && io.MousePos.x <= mx + 4.0f &&
                    io.MousePos.y >= trackY0 && io.MousePos.y <= trackY1) {
                    ImGui::SetTooltip("Cut %zu: %s (%.2fs)", i + 1, cuts[i].name.c_str(), cuts[i].start);
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        character.setTrackPaused(m_timelineTrack, true);
                        character.seekTrack(m_timelineTrack, cuts[i].start);
                    }
                }
            }

            // Spine EventTimeline markers
            if (spine::TrackEntry* te = character.animationState()->getCurrent(m_timelineTrack)) {
                if (spine::Animation* anim = te->getAnimation()) {
                    auto& tls = anim->getTimelines();
                    for (size_t ti = 0; ti < tls.size(); ++ti) {
                        if (!tls[ti] || !tls[ti]->getRTTI().instanceOf(spine::EventTimeline::rtti)) continue;
                        auto* et = static_cast<spine::EventTimeline*>(tls[ti]);
                        auto& evs = et->getEvents();
                        for (size_t ei = 0; ei < evs.size(); ++ei) {
                            spine::Event* ev = evs[ei];
                            if (!ev) continue;
                            const float t = ev->getTime();
                            if (t < 0.0f || t > info.duration) continue;
                            const float mx = sliderPos.x + (t / info.duration) * sliderW;
                            dl->AddTriangleFilled(ImVec2(mx, trackY0 + 3.0f),
                                                  ImVec2(mx - 3.5f, trackY0 - 2.0f),
                                                  ImVec2(mx + 3.5f, trackY0 - 2.0f),
                                                  IM_COL32(250, 204, 21, 240));
                            dl->AddLine(ImVec2(mx, trackY0 + 3.0f), ImVec2(mx, trackY1), IM_COL32(250, 204, 21, 130), 1.0f);
                            if (io.MousePos.x >= mx - 4.0f && io.MousePos.x <= mx + 4.0f &&
                                io.MousePos.y >= trackY0 - 3.0f && io.MousePos.y <= trackY1) {
                                const char* en = safeName(ev->getData().getName());
                                const char* sv = safeName(ev->getStringValue());
                                ImGui::SetTooltip("Event: %s%s%s @ %.3fs", en, sv[0] ? " | " : "", sv, t);
                                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                                    character.setTrackPaused(m_timelineTrack, true);
                                    character.seekTrack(m_timelineTrack, t);
                                }
                            }
                        }
                    }
                }
            }
        }

        ImGui::SameLine();
        if (!m_editingTimelineTime) m_timelineManualSec = info.time;
        ImGui::SetNextItemWidth(62.0f);
        if (ImGui::InputFloat("##tl_time", &m_timelineManualSec, 0.0f, 0.0f, "%.3f",
                              ImGuiInputTextFlags_EnterReturnsTrue)) {
            character.setTrackPaused(m_timelineTrack, true);
            character.seekTrack(m_timelineTrack, m_timelineManualSec);
            m_editingTimelineTime = false;
        }
        m_editingTimelineTime = ImGui::IsItemActive();

        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.580f, 0.639f, 0.722f, 1.0f), "/ %.3fs", info.duration);
        ImGui::SameLine();
        pushGlassBtnStyle(false);
        if (ImGui::Button("Copy") && hasTrack) {
            char buf[32]{};
            std::snprintf(buf, sizeof(buf), "%.3f", info.time);
            ImGui::SetClipboardText(buf);
            setStatus("Copied time");
        }
        popGlassBtnStyle();
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

// ============================================================================
// Canvas Overlays & Direct Manipulation
// ============================================================================
void DevToolsPanel::drawCanvasOverlays(bool open, SpineCharacter& character,
                                       VfxLayersD3D11& vfxLayers,
                                       const DevToolsRuntimeState& runtime) {
    const ImGuiIO& io = ImGui::GetIO();
    const float vpW = std::max(1.0f, character.viewportWidth());
    const float vpH = std::max(1.0f, character.viewportHeight());
    const float dispW = std::max(1.0f, io.DisplaySize.x);
    const float dispH = std::max(1.0f, io.DisplaySize.y);

    StageViewportRect stage = runtime.stage;
    if (stage.logW <= 0.0f || stage.logH <= 0.0f || stage.sceneW <= 0.0f || stage.sceneH <= 0.0f) {
        stage = {0.0f, 0.0f, dispW, dispH, 0.0f, 0.0f, vpW, vpH, vpW, vpH, false};
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->PushClipRect(ImVec2(stage.logX, stage.logY),
                     ImVec2(stage.logX + stage.logW, stage.logY + stage.logH), true);

    if (open && m_drawerExpanded && m_activeTab == Tab::Bokeh) {
        drawVfxMaskOverlay(true, character, vfxLayers, runtime, stage);
    } else if (open && m_drawerExpanded && m_activeTab == Tab::Glitter) {
        drawVfxMaskOverlay(false, character, vfxLayers, runtime, stage);
    }

    if (open && m_pickMode) {
        drawBonePickerOverlay(character, stage);
    } else if (runtime.showHitboxes && *runtime.showHitboxes &&
               !(open && m_drawerExpanded && (m_activeTab == Tab::Bokeh || m_activeTab == Tab::Glitter))) {
        drawAndEditHitboxes(character, runtime, stage);
    }

    if (open && !m_hoveredSlot.empty()) {
        drawHoveredSlotOverlay(character, stage);
    }

    dl->PopClipRect();
}

void DevToolsPanel::drawBonePickerOverlay(SpineCharacter& character, const StageViewportRect& stage) {
    spine::Skeleton* skel = character.skeleton();
    if (!skel) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImGuiIO& io = ImGui::GetIO();
    auto& bones = skel->getBones();

    auto toUi = [&](float wx, float wy) -> ImVec2 {
        float sx = 0.0f, sy = 0.0f, lx = 0.0f, ly = 0.0f;
        character.worldToScreen(wx, wy, sx, sy);
        stage.scenePhysToWindowLog(sx, sy, lx, ly);
        return ImVec2(lx, ly);
    };

    std::string nearestName;
    float bestDistSq = 1e18f;
    const bool allowPick = !io.WantCaptureMouse && !m_resizing &&
                           (!stage.fitted || stage.containsWindowLog(io.MousePos.x, io.MousePos.y));

    for (size_t i = 0; i < bones.size(); ++i) {
        spine::Bone* b = bones[i];
        if (!b) continue;
        const std::string name = safeName(b->getData().getName());
        const ImVec2 p0 = toUi(b->getWorldX(), b->getWorldY());
        const float len = b->getData().getLength();
        const bool hasLen = (len > 0.0f);
        const ImVec2 p1 = hasLen ? toUi(b->getWorldX() + b->getA() * len, b->getWorldY() + b->getC() * len) : p0;

        if (allowPick) {
            const float d2 = hasLen
                                 ? distToSegmentSq(io.MousePos.x, io.MousePos.y, p0.x, p0.y, p1.x, p1.y)
                                 : (p0.x - io.MousePos.x) * (p0.x - io.MousePos.x) + (p0.y - io.MousePos.y) * (p0.y - io.MousePos.y);
            if (d2 < bestDistSq) { bestDistSq = d2; nearestName = name; }
        }

        const bool isSel = (m_selectedBone == name);
        const bool isHov = (m_hoveredBone == name);
        auto rit = m_roleMap.find(name);
        const ImU32 rCol = (rit != m_roleMap.end()) ? roleColor(rit->second) : 0;
        const ImU32 col = isSel ? kColGold : isHov ? kColCyan
                          : rCol ? rCol
                          : (hasLen ? IM_COL32(239, 68, 68, 225) : IM_COL32(34, 197, 94, 235));
        if (hasLen) dl->AddLine(p0, p1, col, (isSel || isHov) ? 2.4f : 1.5f);
        else dl->AddCircleFilled(p0, (isSel || isHov) ? 3.8f : 2.6f, col, 12);
    }

    if (allowPick) {
        m_hoveredBone = (bestDistSq < 1800.0f) ? nearestName : "";
        if (!m_hoveredBone.empty() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_selectedBone = m_hoveredBone;
            expandBoneAncestors(m_selectedBone);
            m_scrollToSelectedBone = true;
        }
    }

    auto drawCrosshair = [&](const std::string& bName, ImU32 col) {
        if (bName.empty()) return;
        spine::Bone* b = skel->findBone(bName.c_str());
        if (!b) return;
        const ImVec2 p = toUi(b->getWorldX(), b->getWorldY());
        dl->AddCircle(p, 7.0f, col, 20, 1.5f);
        dl->AddLine(ImVec2(p.x - 13.0f, p.y), ImVec2(p.x + 13.0f, p.y), col, 1.5f);
        dl->AddLine(ImVec2(p.x, p.y - 13.0f), ImVec2(p.x, p.y + 13.0f), col, 1.5f);

        auto rit = m_roleMap.find(bName);
        std::string label = (rit != m_roleMap.end() && rit->second != "none")
                                ? (bName + " [" + rit->second + "]")
                                : bName;
        const ImVec2 sz = ImGui::CalcTextSize(label.c_str());
        const ImVec2 tp(p.x + 10.0f, p.y - 16.0f);
        dl->AddRectFilled(ImVec2(tp.x - 3.0f, tp.y - 1.0f), ImVec2(tp.x + sz.x + 3.0f, tp.y + sz.y + 1.0f),
                          IM_COL32(0, 0, 0, 200), 2.0f);
        dl->AddText(tp, col, label.c_str());
    };
    if (!m_hoveredBone.empty() && m_hoveredBone != m_selectedBone) drawCrosshair(m_hoveredBone, kColCyan);
    if (!m_selectedBone.empty()) drawCrosshair(m_selectedBone, kColGold);
}

void DevToolsPanel::drawAndEditHitboxes(SpineCharacter& character, const DevToolsRuntimeState& runtime,
                                        const StageViewportRect& stage) {
    (void)runtime;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImGuiIO& io = ImGui::GetIO();
    CharacterConfig& cfg = character.mutableConfig();
    const auto& boneMap = character.touchBoneMap();
    const float vpW = std::max(1.0f, character.viewportWidth());
    const float vpH = std::max(1.0f, character.viewportHeight());
    float mxPhys = 0.0f, myPhys = 0.0f;
    stage.windowLogToScenePhys(io.MousePos.x, io.MousePos.y, mxPhys, myPhys);
    const bool allowInput = !io.WantCaptureMouse && !m_resizing &&
                            (!stage.fitted || stage.containsWindowLog(io.MousePos.x, io.MousePos.y));

    m_hoveredHitbox.clear();

    struct BoxDrawItem {
        std::string key;
        std::string boneName;
        float cx, cy, hw, hh, angle;
        bool validOnCfg;
    };
    std::vector<BoxDrawItem> items;
    const char* keys[] = {"pat1", "pat2", "talk", "talk2", "look", "cheek"};
    for (const char* k : keys) {
        auto bit = boneMap.find(k);
        if (bit == boneMap.end() || !bit->second.bone) continue;
        HitboxBounds* hb = hitboxPtrForKey(cfg, k);
        if (!hb) continue;
        const HitboxBounds eff = hb->valid ? *hb : (std::string(k) == "look" ? HitboxBounds{} : defaultBoundsForKey(k));
        if (!eff.valid) continue;
        items.push_back({
            k,
            safeName(bit->second.bone->getData().getName()),
            bit->second.screenX + eff.offsetX * vpW,
            bit->second.screenY + eff.offsetY * vpH,
            eff.halfW * vpW,
            eff.halfH * vpH,
            eff.angle,
            hb->valid
        });
    }

    // Handle active drag first
    if (m_hitboxDrag.active) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (HitboxBounds* hb = hitboxPtrForKey(cfg, m_hitboxDrag.key)) {
                hb->valid = true;
                const float dx = mxPhys - m_hitboxDrag.startPhysX;
                const float dy = myPhys - m_hitboxDrag.startPhysY;
                if (m_hitboxDrag.mode == 0) {
                    hb->offsetX = m_hitboxDrag.origOffX + dx / vpW;
                    hb->offsetY = m_hitboxDrag.origOffY + dy / vpH;
                } else if (m_hitboxDrag.mode == 1) {
                    const float ang = std::atan2(myPhys - m_hitboxDrag.centerPhysY,
                                                 mxPhys - m_hitboxDrag.centerPhysX) + kPi * 0.5f;
                    hb->angle = wrapAnglePi(ang);
                } else {
                    const float c = std::cos(-m_hitboxDrag.origAngle);
                    const float s = std::sin(-m_hitboxDrag.origAngle);
                    const float ldx = dx * c - dy * s;
                    const float ldy = dx * s + dy * c;
                    // Handle indices: 2=TL,3=TC,4=TR,5=MR,6=BR,7=BC,8=BL,9=ML
                    const int hm = m_hitboxDrag.mode;
                    const bool hasL = (hm == 2 || hm == 8 || hm == 9);
                    const bool hasR = (hm == 4 || hm == 5 || hm == 6);
                    const bool hasT = (hm == 2 || hm == 3 || hm == 4);
                    const bool hasB = (hm == 6 || hm == 7 || hm == 8);
                    float nextHW = m_hitboxDrag.origHalfW;
                    float nextHH = m_hitboxDrag.origHalfH;
                    if (hasR) nextHW += ldx * 0.5f / vpW;
                    if (hasL) nextHW -= ldx * 0.5f / vpW;
                    if (hasB) nextHH += ldy * 0.5f / vpH;
                    if (hasT) nextHH -= ldy * 0.5f / vpH;
                    hb->halfW = std::max(12.0f / vpW, nextHW);
                    hb->halfH = std::max(12.0f / vpH, nextHH);
                }
            }
        } else {
            m_hitboxDrag.active = false;
        }
    }

    for (const auto& item : items) {
        const float c = std::cos(item.angle);
        const float s = std::sin(item.angle);
        auto rotPt = [&](float lx, float ly) -> ImVec2 {
            float uiX = 0.0f, uiY = 0.0f;
            stage.scenePhysToWindowLog(item.cx + lx * c - ly * s, item.cy + lx * s + ly * c, uiX, uiY);
            return ImVec2(uiX, uiY);
        };
        const ImVec2 corners[4] = {
            rotPt(-item.hw, -item.hh), rotPt(item.hw, -item.hh),
            rotPt(item.hw, item.hh), rotPt(-item.hw, item.hh)
        };
        const ImVec2 handles[8] = {
            rotPt(-item.hw, -item.hh), rotPt(0.0f, -item.hh), rotPt(item.hw, -item.hh),
            rotPt(item.hw, 0.0f), rotPt(item.hw, item.hh), rotPt(0.0f, item.hh),
            rotPt(-item.hw, item.hh), rotPt(-item.hw, 0.0f)
        };
        const ImVec2 rotBase = rotPt(0.0f, -item.hh);
        const ImVec2 rotKnob = rotPt(0.0f, -item.hh - 22.0f / std::max(1e-4f, stage.scaleY()));

        const char* label = item.key.c_str();
        ImU32 fillCol = IM_COL32(255, 255, 255, 90);
        hitboxColorAndLabel(item.key, label, fillCol);
        const bool isActive = (m_hitboxDrag.active && m_hitboxDrag.key == item.key);

        dl->AddConvexPolyFilled(corners, 4, fillCol);
        dl->AddPolyline(corners, 4, isActive ? kColGold : IM_COL32(255, 255, 255, 220), ImDrawFlags_Closed, isActive ? 2.4f : 1.8f);
        dl->AddLine(rotBase, rotKnob, IM_COL32(255, 255, 255, 210), 1.5f);
        dl->AddCircleFilled(rotKnob, 5.0f, isActive && m_hitboxDrag.mode == 1 ? kColGold : kColCyan, 14);
        for (int h = 0; h < 8; ++h) {
            dl->AddRectFilled(ImVec2(handles[h].x - 4.0f, handles[h].y - 4.0f),
                              ImVec2(handles[h].x + 4.0f, handles[h].y + 4.0f),
                              IM_COL32(15, 22, 34, 240));
            dl->AddRect(ImVec2(handles[h].x - 4.0f, handles[h].y - 4.0f),
                        ImVec2(handles[h].x + 4.0f, handles[h].y + 4.0f),
                        IM_COL32(255, 255, 255, 235), 0.0f, 0, 1.3f);
        }

        const std::string fullLabel = std::string(label) + " (" + item.boneName + ")";
        const ImVec2 lsz = ImGui::CalcTextSize(fullLabel.c_str());
        float centerLogX = 0.0f, centerLogY = 0.0f;
        stage.scenePhysToWindowLog(item.cx, item.cy, centerLogX, centerLogY);
        const ImVec2 lp(centerLogX - lsz.x * 0.5f, centerLogY - lsz.y * 0.5f);
        dl->AddRectFilled(ImVec2(lp.x - 3.0f, lp.y - 1.0f), ImVec2(lp.x + lsz.x + 3.0f, lp.y + lsz.y + 1.0f),
                          IM_COL32(0, 0, 0, 165), 2.0f);
        dl->AddText(lp, IM_COL32(255, 255, 255, 255), fullLabel.c_str());

        if (!allowInput || m_hitboxDrag.active) continue;

        // Check rotation knob
        const float rd2 = (io.MousePos.x - rotKnob.x) * (io.MousePos.x - rotKnob.x) +
                          (io.MousePos.y - rotKnob.y) * (io.MousePos.y - rotKnob.y);
        if (rd2 <= 64.0f) {
            m_hoveredHitbox = item.key;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                HitboxBounds* hb = hitboxPtrForKey(cfg, item.key);
                const HitboxBounds cur = (hb && hb->valid) ? *hb : defaultBoundsForKey(item.key);
                m_hitboxDrag = {true, item.key, 1, mxPhys, myPhys, item.cx, item.cy,
                                cur.offsetX, cur.offsetY, cur.halfW, cur.halfH, cur.angle};
            }
            continue;
        }
        // Check 8 resize handles
        int hitHandle = -1;
        for (int h = 0; h < 8; ++h) {
            if (std::abs(io.MousePos.x - handles[h].x) <= 7.0f &&
                std::abs(io.MousePos.y - handles[h].y) <= 7.0f) {
                hitHandle = h;
                break;
            }
        }
        if (hitHandle >= 0) {
            m_hoveredHitbox = item.key;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                HitboxBounds* hb = hitboxPtrForKey(cfg, item.key);
                const HitboxBounds cur = (hb && hb->valid) ? *hb : defaultBoundsForKey(item.key);
                m_hitboxDrag = {true, item.key, 2 + hitHandle, mxPhys, myPhys, item.cx, item.cy,
                                cur.offsetX, cur.offsetY, cur.halfW, cur.halfH, cur.angle};
            }
            continue;
        }
        // Check inside rotated box
        const float dx = mxPhys - item.cx;
        const float dy = myPhys - item.cy;
        const float lx = dx * c + dy * s;
        const float ly = -dx * s + dy * c;
        if (std::abs(lx) <= item.hw && std::abs(ly) <= item.hh) {
            m_hoveredHitbox = item.key;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                HitboxBounds* hb = hitboxPtrForKey(cfg, item.key);
                const HitboxBounds cur = (hb && hb->valid) ? *hb : defaultBoundsForKey(item.key);
                m_hitboxDrag = {true, item.key, 0, mxPhys, myPhys, item.cx, item.cy,
                                cur.offsetX, cur.offsetY, cur.halfW, cur.halfH, cur.angle};
            } else if (std::abs(io.MouseWheel) > 0.0f) {
                if (HitboxBounds* hb = hitboxPtrForKey(cfg, item.key)) {
                    if (!hb->valid) *hb = defaultBoundsForKey(item.key);
                    hb->valid = true;
                    if (io.KeyShift) {
                        hb->angle = wrapAnglePi(hb->angle + ((io.MouseWheel > 0.0f) ? -0.05f : 0.05f));
                    } else {
                        const float f = (io.MouseWheel > 0.0f) ? 1.06f : 0.94f;
                        hb->halfW = std::max(12.0f / vpW, hb->halfW * f);
                        hb->halfH = std::max(12.0f / vpH, hb->halfH * f);
                    }
                }
            }
        }
    }
}

void DevToolsPanel::drawHoveredSlotOverlay(const SpineCharacter& character, const StageViewportRect& stage) {
    spine::Skeleton* skel = character.skeleton();
    if (!skel) return;
    spine::Slot* slot = skel->findSlot(m_hoveredSlot.c_str());
    if (!slot || !slot->getAttachment()) return;
    spine::Attachment* att = slot->getAttachment();

    spine::Vector<float> verts;
    const unsigned short* tris = nullptr;
    size_t triCount = 0;
    size_t hullPts = 0;

    if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
        auto* reg = static_cast<spine::RegionAttachment*>(att);
        verts.setSize(8, 0.0f);
        reg->computeWorldVertices(*slot, verts, 0, 2);
        hullPts = 4;
    } else if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
        auto* mesh = static_cast<spine::MeshAttachment*>(att);
        const size_t wlen = mesh->getWorldVerticesLength();
        if (wlen < 4) return;
        verts.setSize(wlen, 0.0f);
        mesh->computeWorldVertices(*slot, 0, wlen, verts, 0, 2);
        tris = mesh->getTriangles().buffer();
        triCount = mesh->getTriangles().size();
        hullPts = mesh->getHullLength() / 2;
    } else {
        return;
    }

    std::vector<ImVec2> pts;
    pts.reserve(verts.size() / 2);
    float minX = 1e9f, minY = 1e9f;
    for (size_t i = 0; i + 1 < verts.size(); i += 2) {
        float sx = 0.0f, sy = 0.0f, lx = 0.0f, ly = 0.0f;
        character.worldToScreen(verts[i], verts[i + 1], sx, sy);
        stage.scenePhysToWindowLog(sx, sy, lx, ly);
        ImVec2 p(lx, ly);
        minX = std::min(minX, p.x);
        minY = std::min(minY, p.y);
        pts.push_back(p);
    }
    if (pts.size() < 3) return;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (tris && triCount >= 3) {
        for (size_t i = 0; i + 2 < triCount; i += 3) {
            if (tris[i] < pts.size() && tris[i + 1] < pts.size() && tris[i + 2] < pts.size()) {
                dl->AddTriangleFilled(pts[tris[i]], pts[tris[i + 1]], pts[tris[i + 2]], IM_COL32(0, 229, 255, 45));
            }
        }
    } else if (pts.size() == 4) {
        dl->AddQuadFilled(pts[0], pts[1], pts[2], pts[3], IM_COL32(0, 229, 255, 45));
    }

    const size_t outline = (hullPts >= 3 && hullPts <= pts.size()) ? hullPts : 0;
    if (outline >= 3) {
        dl->AddPolyline(pts.data(), static_cast<int>(outline), kColCyan, ImDrawFlags_Closed, 1.5f);
    } else if (tris && triCount >= 3) {
        for (size_t i = 0; i + 2 < triCount; i += 3) {
            if (tris[i] < pts.size() && tris[i + 1] < pts.size() && tris[i + 2] < pts.size()) {
                dl->AddTriangle(pts[tris[i]], pts[tris[i + 1]], pts[tris[i + 2]], IM_COL32(0, 229, 255, 160), 0.9f);
            }
        }
    }

    const ImVec2 sz = ImGui::CalcTextSize(m_hoveredSlot.c_str());
    const ImVec2 tp(minX, std::max(stage.logY + 14.0f, minY - 16.0f));
    dl->AddRectFilled(ImVec2(tp.x - 3.0f, tp.y - 1.0f), ImVec2(tp.x + sz.x + 3.0f, tp.y + sz.y + 1.0f),
                      IM_COL32(0, 0, 0, 200), 2.0f);
    dl->AddText(tp, kColCyan, m_hoveredSlot.c_str());
}

void DevToolsPanel::drawVfxMaskOverlay(bool isBokeh, SpineCharacter& character, VfxLayersD3D11& vfxLayers,
                                       const DevToolsRuntimeState& runtime, const StageViewportRect& stage) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImGuiIO& io = ImGui::GetIO();
    const float vpW = std::max(1.0f, character.viewportWidth());
    const float vpH = std::max(1.0f, character.viewportHeight());
    const float stageW = std::max(1.0f, stage.logW);
    const float stageH = std::max(1.0f, stage.logH);
    const float vs = std::clamp(m_canvasZoom, 0.25f, 2.0f);
    const MaskLagOffset lag = character.maskLagOffset();
    const float camScale = std::max(0.05f, lag.scale);
    const int phase = isBokeh ? m_bokehPhase : m_glitterPhase;
    const bool showMask = isBokeh ? m_bokehShowMask : m_glitterShowMask;

    // 1. Semi-transparent 160x90 mask texture overlay
    if (showMask && ensureMaskTexture(runtime.device, runtime.context,
                                      vfxLayers.maskGrid(isBokeh, phase), isBokeh, phase)) {
        const float drawW = stageW * camScale * vs;
        const float drawH = stageH * camScale * vs;
        const float cx = stage.logX + stageW * 0.5f + lag.x * stageW * vs;
        const float cy = stage.logY + stageH * 0.5f + lag.y * stageH * vs;
        const ImVec2 p0(cx - drawW * 0.5f, cy - drawH * 0.5f);
        const ImVec2 p1(cx + drawW * 0.5f, cy + drawH * 0.5f);
        dl->AddImage(reinterpret_cast<ImTextureID>(m_maskSrv.Get()), p0, p1,
                     ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32(255, 255, 255, 72));
    }

    // 2. Viewport bounds rect when zoomed out
    if (vs < 0.999f) {
        const float bw = stageW * vs;
        const float bh = stageH * vs;
        const ImVec2 b0(stage.logX + (stageW - bw) * 0.5f, stage.logY + (stageH - bh) * 0.5f);
        const ImVec2 b1(b0.x + bw, b0.y + bh);
        dl->AddRect(b0, b1, IM_COL32(56, 189, 248, 220), 0.0f, 0, 2.0f);
        char zbuf[64]{};
        std::snprintf(zbuf, sizeof(zbuf), "VIEWPORT BOUNDS (100%%) - Zoom: %d%%", static_cast<int>(std::lround(vs * 100.0f)));
        dl->AddText(ImVec2(b0.x + 6.0f, std::max(stage.logY + 4.0f, b0.y - 16.0f)), IM_COL32(56, 189, 248, 240), zbuf);
    }

    // 3. Bokeh clearance rings & manual markers
    if (isBokeh && m_bokehShowBounds) {
        std::vector<VfxLayersD3D11::DebugBokehCircle> circles;
        vfxLayers.getBokehClearanceCircles(phase, vpW, vpH, lag, character.cameraConfig().l2dScale, circles);
        const float rScale = (stage.scaleX() + stage.scaleY()) * 0.5f;
        for (const auto& c : circles) {
            float lx = 0.0f, ly = 0.0f;
            stage.scenePhysToWindowLog(c.screenX, c.screenY, lx, ly);
            const ImVec2 cp(lx, ly);
            const float r = c.radiusPx * rScale;
            const ImU32 col = (c.layerIdx == 0) ? IM_COL32(56, 189, 248, 190) : IM_COL32(250, 204, 21, 190);
            dl->AddCircle(cp, r, col, 32, 1.4f);
            dl->AddCircle(cp, r * c.spacingRatio, (c.layerIdx == 0) ? IM_COL32(56, 189, 248, 90) : IM_COL32(250, 204, 21, 90), 24, 1.0f);
            dl->AddCircleFilled(cp, 2.5f, IM_COL32(255, 255, 255, 255), 8);
            char lbl[40]{};
            std::snprintf(lbl, sizeof(lbl), "%c#%d%s", c.layerIdx == 0 ? 'L' : 'S', c.slotIndex, c.isManual ? "*" : "");
            dl->AddText(ImVec2(cp.x + 5.0f, cp.y - 14.0f), col, lbl);
        }
    }

    // 4. Interactive painting / manual placement
    float& brushSize = isBokeh ? m_bokehBrushSize : m_glitterBrushSize;
    int brushMode = isBokeh ? m_bokehBrushMode : m_glitterBrushMode;
    bool& dragging = isBokeh ? m_bokehMaskDragging : m_glitterMaskDragging;
    bool& dragErase = isBokeh ? m_bokehDragErase : m_glitterDragErase;

    const bool inStage = !stage.fitted || stage.containsWindowLog(io.MousePos.x, io.MousePos.y);
    const bool allowInput = !io.WantCaptureMouse && !m_resizing && inStage;
    if (!allowInput) {
        if (dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            dragging = false;
            if (isBokeh) vfxLayers.rebuildBokehPools();
            else vfxLayers.rebuildGlitterPools();
        }
        return;
    }

    // Mouse wheel: Ctrl+Wheel zooms viewport, plain wheel resizes brush
    if (std::abs(io.MouseWheel) > 0.0f) {
        if (io.KeyCtrl) {
            setCanvasZoom(m_canvasZoom + (io.MouseWheel > 0.0f ? 0.05f : -0.05f), character, vfxLayers);
        } else {
            brushSize = std::clamp(brushSize + (io.MouseWheel > 0.0f ? 2.0f : -2.0f), 3.0f, 45.0f);
        }
    }

    if (isBokeh && m_bokehManualMode != 0) {
        const ImU32 crossCol = (m_bokehManualMode == 1) ? kColGreen : kColRed;
        dl->AddCircle(io.MousePos, 10.0f, crossCol, 16, 1.5f);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const int layerIdx = io.KeyShift ? 1 : 0;
            float px = 0.0f, py = 0.0f;
            stage.windowLogToScenePhys(io.MousePos.x, io.MousePos.y, px, py);
            if (m_bokehManualMode == 1) {
                float nx = 0.5f, ny = 0.5f;
                vfxLayers.screenToBokehManualNorm(layerIdx, phase, px, py, vpW, vpH, lag,
                                                  character.cameraConfig().l2dScale, nx, ny);
                vfxLayers.addBokehManualPoint(layerIdx, phase, nx, ny);
                setStatus("Added manual bokeh");
            } else {
                if (vfxLayers.deleteNearestBokehManualPoint(layerIdx, phase, px, py, vpW, vpH, lag,
                                                            character.cameraConfig().l2dScale)) {
                    setStatus("Deleted manual bokeh");
                }
            }
        }
        return;
    }

    // Brush ring cursor
    const float brushUiPx = (brushSize / static_cast<float>(VfxLayersD3D11::kMaskW)) * stageW * camScale * vs;
    const ImU32 ringCol = (brushMode == 0) ? IM_COL32(255, 59, 59, 235) : IM_COL32(56, 189, 248, 235);
    dl->AddCircle(io.MousePos, brushUiPx, ringCol, 32, 2.0f);

    auto paintAtMouse = [&](bool erase) {
        const float screenNx = (io.MousePos.x - stage.logX) / stageW;
        const float screenNy = (io.MousePos.y - stage.logY) / stageH;
        const float unzoomedX = 0.5f + (screenNx - 0.5f) / vs;
        const float unzoomedY = 0.5f + (screenNy - 0.5f) / vs;
        const float nx = std::clamp(0.5f + (unzoomedX - 0.5f - lag.x) / camScale, 0.0f, 1.0f);
        const float ny = std::clamp(0.5f + (unzoomedY - 0.5f - lag.y) / camScale, 0.0f, 1.0f);
        vfxLayers.paintMaskCircle(isBokeh, phase, nx, ny, brushSize, erase);
        m_maskTexDirty = true;
    };

    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        dragging = true;
        dragErase = (brushMode == 1);
        paintAtMouse(dragErase);
    } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        dragging = true;
        dragErase = true;
        paintAtMouse(true);
    } else if (dragging) {
        if (ImGui::IsMouseDown(dragErase ? ImGuiMouseButton_Right : ImGuiMouseButton_Left) ||
            ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            paintAtMouse(dragErase);
        } else {
            dragging = false;
            if (isBokeh) vfxLayers.rebuildBokehPools();
            else vfxLayers.rebuildGlitterPools();
        }
    }
}

// ============================================================================
// Tab 0 — Bones & Hitboxes
// ============================================================================
void DevToolsPanel::drawBonesTab(CharacterConfig& cfg, SpineCharacter& character,
                                 const DevToolsRuntimeState& runtime) {
    (void)runtime;
    // Toolbar
    pushGlassBtnStyle(m_pickMode, m_pickMode);
    if (ImGui::Button(m_pickMode ? "Show Bones: ON" : "Show Bones: OFF")) m_pickMode = !m_pickMode;
    popGlassBtnStyle();
    ImGui::SameLine();
    pushGlassBtnStyle(false);
    if (ImGui::Button("Re-Scan")) scanSkeleton(character);
    ImGui::SameLine();
    if (ImGui::Button("Auto-Map")) {
        autoMapBoneRoles(character, true);
        syncBoneRolesToConfig(character);
        setStatus("Auto-mapped bones");
    }
    if (ImGui::Button("Expand All")) m_collapsedBones.clear();
    ImGui::SameLine();
    if (ImGui::Button("Collapse All")) {
        for (const auto& n : m_boneOrder) if (!m_boneNodes[n].children.empty()) m_collapsedBones.insert(n);
    }
    popGlassBtnStyle();

    if (!m_talkAnims.empty()) {
        std::string talkLine = "Talk (" + std::to_string(m_talkAnims.size()) + "): ";
        for (size_t i = 0; i < m_talkAnims.size(); ++i) {
            if (i > 0) talkLine += ", ";
            talkLine += m_talkAnims[i];
        }
        ImGui::TextWrapped("%s", talkLine.c_str());
    }

    // Bone role quick selectors
    if (ImGui::CollapsingHeader("Bone Roles", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto roleCombo = [&](const char* label, std::string& target, const char* bindKey) {
            const char* cur = target.empty() ? "(none)" : target.c_str();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.62f);
            if (ImGui::BeginCombo(label, cur)) {
                if (ImGui::Selectable("(none)", target.empty())) {
                    target.clear();
                    if (bindKey) cfg.boneBindings.erase(bindKey);
                    character.rebuildBoneAnchors();
                }
                for (const auto& b : m_boneOrder) {
                    if (ImGui::Selectable(b.c_str(), target == b)) {
                        target = b;
                        if (bindKey) {
                            const std::string role = seedRoleFromKey(bindKey);
                            setBoneRole(b, role, character);
                        } else if (std::strcmp(label, "cameraBone") == 0) {
                            setBoneRole(b, "camera", character);
                        } else if (std::strcmp(label, "panBone") == 0) {
                            setBoneRole(b, "pan", character);
                        }
                    }
                }
                ImGui::EndCombo();
            }
        };
        roleCombo("pat1", cfg.pat1Bone, "pat1");
        roleCombo("pat2", cfg.pat2Bone, "pat2");
        roleCombo("talk", cfg.talkBone, "talk");
        roleCombo("talk2", cfg.talk2Bone, "talk2");
        roleCombo("look", cfg.lookBone, "look");
        roleCombo("cheek", cfg.cheekBone, "cheek");
        roleCombo("cameraBone", cfg.cameraBone, nullptr);
        roleCombo("panBone", cfg.panBone, nullptr);
    }

    // Bone hierarchy tree
    if (ImGui::CollapsingHeader("Bone Hierarchy", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##bone_search", "Search bones...", m_boneSearch, sizeof(m_boneSearch));

        std::unordered_set<std::string> visibleSet;
        const bool filtering = (m_boneSearch[0] != '\0');
        if (filtering) {
            for (const auto& n : m_boneOrder) {
                if (containsIcase(n, m_boneSearch)) {
                    std::string cur = n;
                    while (!cur.empty() && !visibleSet.contains(cur)) {
                        visibleSet.insert(cur);
                        auto it = m_boneNodes.find(cur);
                        cur = (it != m_boneNodes.end()) ? it->second.parent : "";
                    }
                }
            }
        }

        if (ImGui::BeginChild("##BoneTree", ImVec2(0.0f, 210.0f), ImGuiChildFlags_Borders)) {
            std::function<void(const std::string&, int)> drawNode = [&](const std::string& name, int depth) {
                if (filtering && !visibleSet.contains(name)) return;
                const auto& node = m_boneNodes[name];
                const bool hasKids = !node.children.empty();
                const bool collapsed = !filtering && m_collapsedBones.contains(name);
                const bool isSel = (m_selectedBone == name);

                ImGui::PushID(name.c_str());
                ImGui::Indent(static_cast<float>(depth) * 12.0f);

                if (hasKids) {
                    if (ImGui::SmallButton(collapsed ? ">" : "v")) {
                        if (collapsed) m_collapsedBones.erase(name);
                        else m_collapsedBones.insert(name);
                    }
                    ImGui::SameLine(0.0f, 4.0f);
                } else {
                    ImGui::Dummy(ImVec2(14.0f, 0.0f));
                    ImGui::SameLine(0.0f, 4.0f);
                }

                const float comboW = 92.0f;
                const float selW = std::max(60.0f, ImGui::GetContentRegionAvail().x - comboW - 6.0f);
                if (ImGui::Selectable(name.c_str(), isSel, 0, ImVec2(selW, 0.0f))) {
                    m_selectedBone = name;
                }
                if (ImGui::IsItemHovered()) m_hoveredBone = name;
                if (isSel && m_scrollToSelectedBone) {
                    ImGui::SetScrollHereY(0.5f);
                    m_scrollToSelectedBone = false;
                }

                ImGui::SameLine();
                ImGui::SetNextItemWidth(comboW);
                std::string curRole = m_roleMap.contains(name) ? m_roleMap[name] : "none";
                if (ImGui::BeginCombo("##role", curRole.c_str())) {
                    for (const char* r : kRoles) {
                        if (ImGui::Selectable(r, curRole == r)) setBoneRole(name, r, character);
                    }
                    ImGui::EndCombo();
                }

                ImGui::Unindent(static_cast<float>(depth) * 12.0f);
                ImGui::PopID();

                if (hasKids && !collapsed) {
                    for (const auto& ch : node.children) drawNode(ch, depth + 1);
                }
            };
            for (const auto& root : m_rootBones) drawNode(root, 0);
        }
        ImGui::EndChild();
    }

    // Hitbox bounds
    if (ImGui::CollapsingHeader("Hitbox Bounds", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto editBounds = [&](const char* label, HitboxBounds& hb) {
            ImGui::PushID(label);
            if (!hb.valid) {
                ImGui::TextDisabled("%s", label);
                ImGui::SameLine();
                if (ImGui::SmallButton("+ Add")) hb = defaultBoundsForKey(label);
            } else {
                ImGui::Text("%s", label);
                ImGui::SameLine();
                if (ImGui::SmallButton("Clear")) hb.valid = false;
                ImGui::DragFloat("offX", &hb.offsetX, 0.002f, -1.0f, 1.0f, "%.4f");
                ImGui::DragFloat("offY", &hb.offsetY, 0.002f, -1.0f, 1.0f, "%.4f");
                ImGui::DragFloat("halfW", &hb.halfW, 0.002f, 0.005f, 1.0f, "%.4f");
                ImGui::DragFloat("halfH", &hb.halfH, 0.002f, 0.005f, 1.0f, "%.4f");
                ImGui::DragFloat("angle", &hb.angle, 0.01f, -kPi, kPi, "%.4f");
            }
            ImGui::PopID();
        };
        editBounds("pat1Bounds", cfg.pat1Bounds);
        editBounds("pat2Bounds", cfg.pat2Bounds);
        editBounds("talkBounds", cfg.talkBounds);
        editBounds("talk2Bounds", cfg.talk2Bounds);
        editBounds("lookBounds", cfg.lookBounds);
        editBounds("cheekBounds", cfg.cheekBounds);
    }

    // Touch & Eye Physics
    if (ImGui::CollapsingHeader("Touch & Eye Physics")) {
        auto drawPhys = [&](const char* id, PhysicsConfig& p, bool showMode, char* followBuf, size_t bufSz) {
            ImGui::PushID(id);
            if (showMode) {
                const char* modeLabel = p.mode.empty() ? "axis (default)" : p.mode.c_str();
                if (ImGui::BeginCombo("mode", modeLabel)) {
                    if (ImGui::Selectable("axis (default)", p.mode.empty())) p.mode.clear();
                    if (ImGui::Selectable("follow", p.mode == "follow")) p.mode = "follow";
                    ImGui::EndCombo();
                }
            }
            ImGui::DragFloat("maxX", &p.maxX, 1.0f);
            ImGui::DragFloat("maxY", &p.maxY, 1.0f);
            ImGui::DragFloat("minX", &p.minX, 1.0f);
            ImGui::DragFloat("minY", &p.minY, 1.0f);
            ImGui::DragFloat("scaleX", &p.scaleX, 1.0f);
            ImGui::DragFloat("scaleY", &p.scaleY, 1.0f);
            if (showMode && followBuf) {
                ImGui::TextColored(ImVec4(0.580f, 0.639f, 0.722f, 1.0f), "followBones (%zu):", p.followBones.size());
                int removeIdx = -1;
                for (size_t i = 0; i < p.followBones.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Text("%s", p.followBones[i].c_str());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("x")) removeIdx = static_cast<int>(i);
                    ImGui::PopID();
                }
                if (removeIdx >= 0) p.followBones.erase(p.followBones.begin() + removeIdx);
                ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 52.0f);
                ImGui::InputTextWithHint("##fb_add", "bone or pattern*", followBuf, bufSz);
                ImGui::SameLine();
                if (ImGui::Button("+Add") && followBuf[0] != '\0') {
                    p.followBones.emplace_back(followBuf);
                    followBuf[0] = '\0';
                }
            }
            ImGui::PopID();
        };

        if (ImGui::TreeNodeEx("lookClamp", ImGuiTreeNodeFlags_DefaultOpen)) {
            drawPhys("lookClamp", cfg.lookClamp, false, nullptr, 0);
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("pat1Physics")) {
            drawPhys("pat1Physics", cfg.pat1Physics, true, m_pat1FollowBuf, sizeof(m_pat1FollowBuf));
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("pat2Physics")) {
            ImGui::Checkbox("Enable pat2Physics", &cfg.hasPat2Physics);
            if (cfg.hasPat2Physics) {
                drawPhys("pat2Physics", cfg.pat2Physics, true, m_pat2FollowBuf, sizeof(m_pat2FollowBuf));
            }
            ImGui::TreePop();
        }
    }
}

// ============================================================================
// Tab 1 — Meshes / Slots
// ============================================================================
void DevToolsPanel::drawSlotsTab(CharacterConfig& cfg, SpineCharacter& character, VfxLayersD3D11& vfxLayers) {
    // Viewport Zoom bar
    ImGui::Text("Zoom");
    ImGui::SameLine();
    pushGlassBtnStyle(false);
    if (ImGui::Button("-##zoom_m")) setCanvasZoom(m_canvasZoom - 0.1f, character, vfxLayers);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - 135.0f));
    float z = m_canvasZoom;
    if (ImGui::SliderFloat("##slot_zoom", &z, 0.25f, 2.0f, "%.2fx")) {
        setCanvasZoom(z, character, vfxLayers);
    }
    ImGui::SameLine();
    if (ImGui::Button("+##zoom_p")) setCanvasZoom(m_canvasZoom + 0.1f, character, vfxLayers);
    ImGui::SameLine();
    if (ImGui::Button("1.0x")) setCanvasZoom(1.0f, character, vfxLayers);
    popGlassBtnStyle();

    // Wildcard rule creator
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 102.0f);
    bool addPat = ImGui::InputTextWithHint("##new_pat", "Pattern (e.g. fx*)", m_newPattern, sizeof(m_newPattern),
                                           ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("+ Add Pattern") || addPat) {
        if (m_newPattern[0] != '\0') {
            std::string pat(m_newPattern);
            auto it = std::find_if(cfg.slotOverrides.begin(), cfg.slotOverrides.end(),
                                   [&](const SlotOverrideRule& r) { return r.pattern == pat; });
            if (it == cfg.slotOverrides.end()) {
                SlotOverrideRule nr;
                nr.pattern = pat;
                nr.hasAlphaMult = true;
                nr.alphaMult = 1.0f;
                cfg.slotOverrides.push_back(nr);
                applySlotOverridesLive(cfg, character);
            }
            m_newPattern[0] = '\0';
        }
    }

    auto findRule = [&](const std::string& pat) -> SlotOverrideRule* {
        for (auto& r : cfg.slotOverrides) if (r.pattern == pat) return &r;
        return nullptr;
    };
    auto effectiveAlpha = [&](const std::string& slotName) -> float {
        float val = 1.0f;
        for (const auto& r : cfg.slotOverrides) {
            if (r.pattern.find('*') != std::string::npos && matchSlotPattern(slotName, r.pattern)) {
                if (r.hasVisible && !r.visible) val = 0.0f;
                else if (r.hasForceAlpha) val = r.forceAlpha;
                else if (r.hasAlphaMult) val = r.alphaMult;
            }
        }
        if (const auto* r = findRule(slotName)) {
            if (r->hasVisible && !r->visible) val = 0.0f;
            else if (r->hasForceAlpha) val = r->forceAlpha;
            else if (r->hasAlphaMult) val = r->alphaMult;
        }
        return val;
    };
    auto isOverridden = [&](const std::string& slotName) -> bool {
        for (const auto& r : cfg.slotOverrides) {
            if (r.pattern == slotName || (r.pattern.find('*') != std::string::npos && matchSlotPattern(slotName, r.pattern)))
                return true;
        }
        return false;
    };
    auto drawRuleDetails = [&](SlotOverrideRule& r) {
        ImGui::PushID(("det_" + r.pattern).c_str());
        bool dirty = false;
        if (ImGui::Checkbox("vis", &r.hasVisible)) { if (r.hasVisible) r.visible = true; dirty = true; }
        if (r.hasVisible) { ImGui::SameLine(); if (ImGui::Checkbox("on", &r.visible)) dirty = true; }
        ImGui::SameLine();
        if (ImGui::Checkbox("force", &r.hasForceAlpha)) dirty = true;
        if (r.hasForceAlpha) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(70.0f);
            if (ImGui::SliderFloat("##fa", &r.forceAlpha, 0.0f, 1.0f, "%.2f")) dirty = true;
        }
        if (ImGui::Checkbox("tint", &r.hasTint)) dirty = true;
        if (r.hasTint) {
            ImGui::SameLine();
            if (ImGui::ColorEdit3("##tc", r.tint.data(), ImGuiColorEditFlags_NoInputs)) dirty = true;
        }
        if (dirty) applySlotOverridesLive(cfg, character);
        ImGui::PopID();
    };

    // Wildcard rules list
    int removeWc = -1;
    bool wcExist = false;
    for (const auto& r : cfg.slotOverrides) if (r.pattern.find('*') != std::string::npos) wcExist = true;
    if (wcExist) {
        drawSectionHeader("Wildcard Rules");
        for (size_t i = 0; i < cfg.slotOverrides.size(); ++i) {
            auto& r = cfg.slotOverrides[i];
            if (r.pattern.find('*') == std::string::npos) continue;
            ImGui::PushID(static_cast<int>(i));
            ImGui::TextColored(ImVec4(0.561f, 0.780f, 1.0f, 1.0f), "%s", r.pattern.c_str());
            ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - 108.0f));
            if (ImGui::SliderFloat("##wa", &r.alphaMult, 0.0f, 1.0f, "%.2f")) {
                r.hasAlphaMult = true;
                applySlotOverridesLive(cfg, character);
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("0")) { r.hasAlphaMult = true; r.alphaMult = 0.0f; applySlotOverridesLive(cfg, character); }
            ImGui::SameLine();
            if (ImGui::SmallButton("...")) {
                m_expandedSlotRule = (m_expandedSlotRule == r.pattern) ? "" : r.pattern;
            }
            ImGui::SameLine();
            pushGlassBtnStyle(false, false, true);
            if (ImGui::SmallButton("x")) removeWc = static_cast<int>(i);
            popGlassBtnStyle();
            if (m_expandedSlotRule == r.pattern) drawRuleDetails(r);
            ImGui::PopID();
        }
        if (removeWc >= 0) {
            cfg.slotOverrides.erase(cfg.slotOverrides.begin() + removeWc);
            applySlotOverridesLive(cfg, character);
        }
    }

    // Search & filter
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##slot_search", "Search slots / meshes...", m_slotSearch, sizeof(m_slotSearch));

    const char* filters[] = {"All", "Mesh", "FX_*", "Overridden"};
    for (int i = 0; i < 4; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, 2.0f);
        pushGlassBtnStyle(m_slotFilter == i);
        if (ImGui::Button(filters[i])) m_slotFilter = i;
        popGlassBtnStyle();
    }

    std::vector<const SlotInfo*> visible;
    for (const auto& s : m_slots) {
        if (m_slotFilter == 1 && !s.isMesh) continue;
        if (m_slotFilter == 2 && toLowerAscii(s.name).rfind("fx_", 0) != 0) continue;
        if (m_slotFilter == 3 && !isOverridden(s.name)) continue;
        if (m_slotSearch[0] != '\0' &&
            !containsIcase(s.name, m_slotSearch) &&
            !containsIcase(s.attachmentName, m_slotSearch)) continue;
        visible.push_back(&s);
    }

    if (ImGui::SmallButton("Select Vis")) {
        for (const auto* s : visible) m_selectedSlots.insert(s->name);
    }
    ImGui::SameLine();
    std::string clrLbl = "Clear (" + std::to_string(m_selectedSlots.size()) + ")";
    if (ImGui::SmallButton(clrLbl.c_str())) {
        m_selectedSlots.clear();
        m_lastSelectedSlotIdx = -1;
    }

    // Batch bar
    if (!m_selectedSlots.empty()) {
        ImGui::Text("Sel: %zu", m_selectedSlots.size());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(std::max(50.0f, ImGui::GetContentRegionAvail().x - 135.0f));
        if (ImGui::SliderFloat("##batch_a", &m_batchAlpha, 0.0f, 1.0f, "%.2f")) {
            for (const auto& name : m_selectedSlots) {
                if (auto* r = findRule(name)) { r->hasAlphaMult = true; r->alphaMult = round2(m_batchAlpha); }
                else {
                    SlotOverrideRule nr; nr.pattern = name; nr.hasAlphaMult = true; nr.alphaMult = round2(m_batchAlpha);
                    cfg.slotOverrides.push_back(nr);
                }
            }
            applySlotOverridesLive(cfg, character);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("0##b0")) {
            m_batchAlpha = 0.0f;
            for (const auto& name : m_selectedSlots) {
                if (auto* r = findRule(name)) { r->hasAlphaMult = true; r->alphaMult = 0.0f; }
                else { SlotOverrideRule nr; nr.pattern = name; nr.hasAlphaMult = true; nr.alphaMult = 0.0f; cfg.slotOverrides.push_back(nr); }
            }
            applySlotOverridesLive(cfg, character);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Reset##br")) {
            std::erase_if(cfg.slotOverrides, [&](const SlotOverrideRule& r) { return m_selectedSlots.contains(r.pattern); });
            m_batchAlpha = 1.0f;
            applySlotOverridesLive(cfg, character);
        }
    }

    ImGui::Separator();
    m_hoveredSlot.clear();
    const ImGuiIO& io = ImGui::GetIO();

    for (size_t idx = 0; idx < visible.size(); ++idx) {
        const SlotInfo& s = *visible[idx];
        ImGui::PushID(s.index);
        const bool ov = isOverridden(s.name);
        const bool checked = m_selectedSlots.contains(s.name);

        ImGui::BeginGroup();
        bool chk = checked;
        if (ImGui::Checkbox("##chk", &chk)) {
            if (io.KeyShift && m_lastSelectedSlotIdx >= 0 && m_lastSelectedSlotIdx < static_cast<int>(visible.size())) {
                const int a = std::min(m_lastSelectedSlotIdx, static_cast<int>(idx));
                const int b = std::max(m_lastSelectedSlotIdx, static_cast<int>(idx));
                for (int j = a; j <= b; ++j) m_selectedSlots.insert(visible[j]->name);
            } else if (chk) {
                m_selectedSlots.insert(s.name);
            } else {
                m_selectedSlots.erase(s.name);
            }
            m_lastSelectedSlotIdx = static_cast<int>(idx);
        }
        ImGui::SameLine();
        ImGui::TextColored(ov ? ImVec4(0.431f, 0.906f, 0.718f, 1.0f) : ImVec4(0.886f, 0.910f, 0.941f, 1.0f),
                           "%s", s.name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("[%s] %s", s.attachmentType, s.attachmentName.empty() ? "-" : s.attachmentName.c_str());

        float a = effectiveAlpha(s.name);
        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - 140.0f));
        if (ImGui::SliderFloat("##sa", &a, 0.0f, 1.0f, "%.2f")) {
            if (auto* r = findRule(s.name)) { r->hasAlphaMult = true; r->alphaMult = round2(a); }
            else { SlotOverrideRule nr; nr.pattern = s.name; nr.hasAlphaMult = true; nr.alphaMult = round2(a); cfg.slotOverrides.push_back(nr); }
            applySlotOverridesLive(cfg, character);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("0")) {
            if (auto* r = findRule(s.name)) { r->hasAlphaMult = true; r->alphaMult = 0.0f; }
            else { SlotOverrideRule nr; nr.pattern = s.name; nr.hasAlphaMult = true; nr.alphaMult = 0.0f; cfg.slotOverrides.push_back(nr); }
            applySlotOverridesLive(cfg, character);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("R")) {
            std::erase_if(cfg.slotOverrides, [&](const SlotOverrideRule& r) { return r.pattern == s.name; });
            applySlotOverridesLive(cfg, character);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("...")) {
            if (!findRule(s.name)) {
                SlotOverrideRule nr; nr.pattern = s.name; nr.hasAlphaMult = true; nr.alphaMult = round2(a);
                cfg.slotOverrides.push_back(nr);
            }
            m_expandedSlotRule = (m_expandedSlotRule == s.name) ? "" : s.name;
        }
        ImGui::SameLine();
        const bool exactExists = (findRule(s.name) != nullptr);
        pushGlassBtnStyle(false, exactExists);
        if (ImGui::SmallButton(exactExists ? "vOv" : "+Ov")) {
            if (exactExists) std::erase_if(cfg.slotOverrides, [&](const SlotOverrideRule& r) { return r.pattern == s.name; });
            else { SlotOverrideRule nr; nr.pattern = s.name; nr.hasAlphaMult = true; nr.alphaMult = round2(a); cfg.slotOverrides.push_back(nr); }
            applySlotOverridesLive(cfg, character);
        }
        popGlassBtnStyle();
        if (m_expandedSlotRule == s.name) {
            if (auto* r = findRule(s.name)) drawRuleDetails(*r);
        }
        ImGui::EndGroup();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_RectOnly)) m_hoveredSlot = s.name;
        ImGui::Separator();
        ImGui::PopID();
    }
}

// ============================================================================
// Tab 2 — Animations
// ============================================================================
void DevToolsPanel::drawAnimsTab(SpineCharacter& character, PostProcessD3D11& postProcess,
                                 VfxLayersD3D11& vfxLayers, const DevToolsRuntimeState& runtime) {
    const SpineCharacter::TrackInfo t0 = character.getTrackInfo(0);
    ImGui::TextColored(ImVec4(0.576f, 0.773f, 0.992f, 1.0f), "Track 0: %s", t0.name.empty() ? "-" : t0.name.c_str());
    ImGui::TextDisabled("%.2fs / %.2fs", t0.time, t0.duration);

    if (runtime.paused) {
        pushGlassBtnStyle(*runtime.paused);
        if (ImGui::Button(*runtime.paused ? "Resume" : "Pause", ImVec2(76.0f, 0.0f))) {
            *runtime.paused = !*runtime.paused;
            if (runtime.audio) runtime.audio->setPaused(*runtime.paused);
            if (runtime.touchPhysics) runtime.touchPhysics->setPaused(*runtime.paused);
        }
        popGlassBtnStyle();
    }
    if (runtime.timeScale) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##spd", runtime.timeScale, 0.1f, 2.0f, "Speed %.2fx");
    }

    pushGlassBtnStyle(false);
    if (ImGui::Button("Replay Intro")) {
        if (runtime.audio) runtime.audio->stopVoice();
        if (runtime.touchPhysics) {
            runtime.touchPhysics->reset();
            runtime.touchPhysics->bindCharacter(character);
        }
        vfxLayers.resetTimeline();
        character.replayIntro();
        postProcess.playStartIntro(character.config().postProcess, character.config().postProcessIntroMs * 0.001f);
    }
    ImGui::SameLine();
    if (ImGui::Button("Play Idle")) character.playIdle();
    ImGui::SameLine();
    if (ImGui::Button("Talk Preview") && runtime.touchPhysics && runtime.audio) {
        runtime.touchPhysics->triggerTalk(character, *runtime.audio);
    }
    popGlassBtnStyle();

    ImGui::SetNextItemWidth(68.0f);
    ImGui::InputInt("Track", &m_animTrack);
    m_animTrack = std::clamp(m_animTrack, 0, 4);
    ImGui::SameLine();
    ImGui::Checkbox("Loop", &m_animLoop);
    ImGui::SameLine();
    if (ImGui::Button("Clear Track")) character.clearTrack(m_animTrack);

    ImGui::Separator();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##anim_search", "Search animations...", m_animSearch, sizeof(m_animSearch));

    const char* af[] = {"All", "Unmapped", "Mapped"};
    for (int i = 0; i < 3; ++i) {
        if (i > 0) ImGui::SameLine(0.0f, 2.0f);
        pushGlassBtnStyle(m_animFilter == i);
        if (ImGui::Button(af[i])) m_animFilter = i;
        popGlassBtnStyle();
    }

    // Build mapped set from editable playRule + Talk_* pattern
    std::unordered_set<std::string> mapped;
    std::function<void(const json&)> collect = [&](const json& n) {
        if (n.is_array()) { for (const auto& e : n) collect(e); }
        else if (n.is_object()) {
            if (n.contains("name") && n["name"].is_string()) {
                std::string nm = n["name"].get<std::string>();
                if (nm != "None") mapped.insert(toLowerAscii(nm));
            }
            for (auto it = n.begin(); it != n.end(); ++it) collect(it.value());
        }
    };
    collect(m_editablePlayRule);
    const std::regex talkRe("^Talk_\\d+(_[AM])?$", std::regex::icase);

    spine::SkeletonData* sd = character.skeleton() ? character.skeleton()->getData() : nullptr;
    const auto& anims = character.animationNames();
    int shown = 0;
    for (const auto& name : anims) {
        const bool isMapped = mapped.contains(toLowerAscii(name)) || std::regex_match(name, talkRe);
        if (m_animFilter == 1 && isMapped) continue;
        if (m_animFilter == 2 && !isMapped) continue;
        if (m_animSearch[0] != '\0' && !containsIcase(name, m_animSearch)) continue;
        ++shown;

        float dur = 0.0f;
        if (sd) {
            if (spine::Animation* a = sd->findAnimation(name.c_str())) dur = a->getDuration();
        }
        ImGui::PushID(name.c_str());
        if (ImGui::SmallButton(">")) character.playAnimation(name, m_animTrack, m_animLoop);
        ImGui::SameLine();
        if (ImGui::Selectable(name.c_str(), t0.name == name, 0, ImVec2(std::max(80.0f, ImGui::GetContentRegionAvail().x - 102.0f), 0.0f))) {
            ImGui::SetClipboardText(name.c_str());
            setStatus("Copied " + name);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%.2fs", dur);
        ImGui::SameLine();
        ImGui::TextColored(isMapped ? ImVec4(0.431f, 0.906f, 0.718f, 1.0f) : ImVec4(0.580f, 0.639f, 0.722f, 1.0f),
                           isMapped ? "M" : "-");
        ImGui::PopID();
    }
    ImGui::TextDisabled("%d / %zu", shown, anims.size());
}

// ============================================================================
// Tab 3 — PlayRule
// ============================================================================
void DevToolsPanel::drawPlayRuleTab(CharacterConfig& cfg) {
    if (!m_editablePlayRule.is_object()) m_editablePlayRule = json::object();

    // Start / Idle Fade
    auto findFadeEntry = [&](const char* sectionKey) -> json* {
        if (!m_editablePlayRule.contains(sectionKey) || !m_editablePlayRule[sectionKey].is_array()) return nullptr;
        json* firstObj = nullptr;
        for (auto& e : m_editablePlayRule[sectionKey]) {
            if (!e.is_object()) continue;
            if (!firstObj) firstObj = &e;
            if (!e.contains("slot") || (e["slot"].is_number() && e["slot"].get<int>() == 0)) {
                return &e;
            }
        }
        return firstObj;
    };

    auto drawFadeRow = [&](const char* id, const char* label, json* entry, const char* effectKey) {
        if (!entry) return;
        const bool enabled = entry->contains("effect") && (*entry)["effect"].is_object() &&
                             (*entry)["effect"].contains(effectKey);
        ImGui::PushID(id);
        bool chk = enabled;
        std::string full = std::string(label) + " (" +
                           ((entry->contains("name") && (*entry)["name"].is_string()) ? (*entry)["name"].get<std::string>() : "?") + ")";
        if (ImGui::Checkbox(full.c_str(), &chk)) {
            if (chk) {
                if (!entry->contains("effect") || !(*entry)["effect"].is_object()) (*entry)["effect"] = json::object();
                (*entry)["effect"][effectKey] = json{{"delay", 0}, {"duration", 0.2}, {"color", "#FFFFFF"}};
            } else if (entry->contains("effect")) {
                (*entry)["effect"].erase(effectKey);
                if ((*entry)["effect"].empty()) entry->erase("effect");
            }
            applyPlayRuleLive(cfg);
        }
        if (chk && entry->contains("effect") && (*entry)["effect"].is_object() && (*entry)["effect"].contains(effectKey)) {
            json& rawFx = (*entry)["effect"][effectKey];
            json* fxPtr = nullptr;
            if (rawFx.is_object()) {
                fxPtr = &rawFx;
            } else if (rawFx.is_array()) {
                for (auto it = rawFx.rbegin(); it != rawFx.rend(); ++it) {
                    if (it->is_object()) { fxPtr = &(*it); break; }
                }
            }
            if (fxPtr) {
                json& fx = *fxPtr;
                float delay = fx.contains("delay") && fx["delay"].is_number() ? fx["delay"].get<float>() : 0.0f;
                float dur = fx.contains("duration") && fx["duration"].is_number() ? fx["duration"].get<float>() : 0.2f;
                std::string colStr = fx.contains("color") && fx["color"].is_string() ? fx["color"].get<std::string>() : "#FFFFFF";
                std::array<float, 3> rgb = {1.0f, 1.0f, 1.0f};
                parseHexColorStr(colStr, rgb);

                ImGui::Indent(18.0f);
                ImGui::SetNextItemWidth(64.0f);
                if (ImGui::DragFloat("delay", &delay, 0.05f, 0.0f, 30.0f, "%.2f")) {
                    fx["delay"] = jnum(std::max(0.0f, delay), 3);
                    applyPlayRuleLive(cfg);
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(64.0f);
                if (ImGui::DragFloat("dur", &dur, 0.05f, 0.0f, 30.0f, "%.2f")) {
                    fx["duration"] = jnum(std::max(0.0f, dur), 3);
                    applyPlayRuleLive(cfg);
                }
                if (ImGui::ColorEdit3("##swatch", rgb.data(), ImGuiColorEditFlags_NoInputs)) {
                    fx["color"] = formatHexColor(rgb);
                    applyPlayRuleLive(cfg);
                }
                ImGui::SameLine();
                char hexBuf[16]{};
                std::snprintf(hexBuf, sizeof(hexBuf), "%s", colStr.c_str());
                ImGui::SetNextItemWidth(82.0f);
                if (ImGui::InputText("##hex", hexBuf, sizeof(hexBuf))) {
                    std::array<float, 3> parsed{};
                    if (parseHexColorStr(hexBuf, parsed)) {
                        fx["color"] = formatHexColor(parsed);
                    } else {
                        fx["color"] = std::string(hexBuf);
                    }
                    applyPlayRuleLive(cfg);
                }
                ImGui::Unindent(18.0f);
            }
        }
        ImGui::PopID();
    };

    json* startFadeEntry = findFadeEntry("start");
    json* idleFadeEntry = findFadeEntry("idle");
    if (startFadeEntry || idleFadeEntry) {
        drawSectionHeader("Start / Idle Fade");
        drawFadeRow("start_fo", "start fadeOut", startFadeEntry, "fadeOut");
        drawFadeRow("idle_fi", "idle fadeIn", idleFadeEntry, "fadeIn");
    }

    // Interactive Rule Groups in INTERACTIVE_ORDER
    const std::unordered_set<std::string> nonInt = {"start", "idle", "home", "idle_r", "additionalanim", "talkMix"};
    const std::vector<std::string> prefOrder = {"pat1", "pat", "pat2", "look", "cheek", "chin", "pinch"};
    std::vector<std::string> orderedKeys;
    for (const auto& k : prefOrder) {
        if (m_editablePlayRule.contains(k) && m_editablePlayRule[k].is_object()) orderedKeys.push_back(k);
    }
    for (auto it = m_editablePlayRule.begin(); it != m_editablePlayRule.end(); ++it) {
        if (nonInt.contains(it.key()) || !it.value().is_object()) continue;
        if (std::find(orderedKeys.begin(), orderedKeys.end(), it.key()) == orderedKeys.end()) {
            orderedKeys.push_back(it.key());
        }
    }

    for (const auto& key : orderedKeys) {
        json& sec = m_editablePlayRule[key];
        std::vector<std::string> subKeys;
        for (const char* sk : {"main", "after"}) {
            if (sec.contains(sk) && sec[sk].is_array() && !sec[sk].empty()) subKeys.emplace_back(sk);
        }
        for (auto sit = sec.begin(); sit != sec.end(); ++sit) {
            if (!sit.value().is_array() || sit.value().empty()) continue;
            if (sit.key() != "main" && sit.key() != "after") subKeys.push_back(sit.key());
        }

        for (const auto& sk : subKeys) {
            json& arr = sec[sk];
            auto rawPairs = detectAMPairsRaw(arr);
            const std::string header = formatRuleGroupHeader(key, sk);
            ImGui::PushID((key + "." + sk).c_str());
            drawSectionHeader(header.c_str());
            if (!rawPairs.empty()) {
                ImGui::SameLine();
                pushGlassBtnStyle(false);
                if (ImGui::SmallButton("Swap _A <-> _M")) {
                    std::vector<AMPair> pairs;
                    for (const auto& rp : rawPairs) pairs.push_back({rp.first, rp.second.first, rp.second.second});
                    swapAMPairsInArray(arr, pairs);
                    applyPlayRuleLive(cfg);
                    setStatus("Swapped " + header);
                }
                popGlassBtnStyle();
            }

            for (size_t i = 0; i < arr.size(); ++i) {
                if (!arr[i].is_object() || !arr[i].contains("name") || !arr[i]["name"].is_string()) continue;
                const std::string nm = arr[i]["name"].get<std::string>();
                if (nm.empty() || nm == "None") continue;
                int slot = arr[i].contains("slot") && arr[i]["slot"].is_number() ? arr[i]["slot"].get<int>() : 0;
                ImGui::PushID(static_cast<int>(i));
                ImGui::Text("%s", nm.c_str());
                ImGui::SameLine(std::max(120.0f, ImGui::GetContentRegionAvail().x - 86.0f));
                ImGui::TextDisabled("slot");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(54.0f);
                if (ImGui::InputInt("##slot", &slot, 0, 0)) {
                    arr[i]["slot"] = std::max(0, slot);
                    applyPlayRuleLive(cfg);
                }
                ImGui::PopID();
            }
            ImGui::PopID();
        }
    }
}

// ============================================================================
// Tab 4 — Subtitles
// ============================================================================
void DevToolsPanel::drawSubtitlesTab(CharacterConfig& cfg, SpineCharacter& character,
                                     const DevToolsRuntimeState& runtime) {
    (void)character;
    pushGlassBtnStyle(m_subPinned);
    if (ImGui::Button(m_subPinned ? "Pin: ON" : "Pin: OFF")) {
        m_subPinned = !m_subPinned;
        if (runtime.touchPhysics) runtime.touchPhysics->setSubtitlePinned(m_subPinned);
        if (m_lastSubIdx >= 0 && m_lastSubIdx < static_cast<int>(cfg.subtitles.size())) {
            previewSubtitleRow(cfg, static_cast<size_t>(m_lastSubIdx), false, runtime);
        }
    }
    popGlassBtnStyle();
    ImGui::SameLine();
    pushGlassBtnStyle(false);
    if (ImGui::Button("+ Add Line")) {
        SubtitleLine line;
        line.anim = "Talk_01";
        line.file = toLowerAscii(cfg.sid.empty() ? "ch0000" : cfg.sid) + "_memoriallobby_1_1.ogg";
        cfg.subtitles.push_back(std::move(line));
    }
    popGlassBtnStyle();
    ImGui::Separator();

    int deleteIdx = -1;
    for (size_t i = 0; i < cfg.subtitles.size(); ++i) {
        SubtitleLine& entry = cfg.subtitles[i];
        ImGui::PushID(static_cast<int>(i));

        if (ImGui::SmallButton(">")) previewSubtitleRow(cfg, i, true, runtime);
        ImGui::SameLine();

        char animBuf[64]{};
        std::snprintf(animBuf, sizeof(animBuf), "%s", entry.anim.c_str());
        ImGui::SetNextItemWidth(74.0f);
        if (ImGui::InputText("##anim", animBuf, sizeof(animBuf))) entry.anim = animBuf;
        ImGui::SameLine();

        char fileBuf[160]{};
        std::snprintf(fileBuf, sizeof(fileBuf), "%s", entry.file.c_str());
        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - 62.0f));
        if (ImGui::InputText("##file", fileBuf, sizeof(fileBuf))) entry.file = fileBuf;
        ImGui::SameLine();

        if (ImGui::Checkbox("+", &entry.append)) previewSubtitleRow(cfg, i, false, runtime);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Append to previous line");
        ImGui::SameLine();
        pushGlassBtnStyle(false, false, true);
        if (ImGui::SmallButton("x")) deleteIdx = static_cast<int>(i);
        popGlassBtnStyle();

        char textBuf[512]{};
        std::snprintf(textBuf, sizeof(textBuf), "%s", entry.subtitle.c_str());
        if (ImGui::InputTextMultiline("##sub", textBuf, sizeof(textBuf), ImVec2(-1.0f, 38.0f))) {
            entry.subtitle = textBuf;
            previewSubtitleRow(cfg, i, false, runtime);
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    if (deleteIdx >= 0) {
        cfg.subtitles.erase(cfg.subtitles.begin() + deleteIdx);
        if (m_lastSubIdx == deleteIdx) m_lastSubIdx = -1;
    }
}

// ============================================================================
// Tab 5 — Bokeh (1:1 BokehDebugHud.vue + BokehLayer.vue)
// ============================================================================
void DevToolsPanel::drawBokehTab(CharacterConfig& cfg, SpineCharacter& character, VfxLayersD3D11& vfx) {
    // Viewport Zoom
    drawSectionHeader("Viewport Zoom");
    float z = m_canvasZoom;
    ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x - 102.0f));
    if (ImGui::SliderFloat("##bz", &z, 0.25f, 2.0f, "%.0f%%", ImGuiSliderFlags_None)) {
        setCanvasZoom(z, character, vfx);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("50%")) setCanvasZoom(0.5f, character, vfx);
    ImGui::SameLine();
    if (ImGui::SmallButton("100%")) setCanvasZoom(1.0f, character, vfx);

    // Phase Mask
    const auto counts = vfx.bokehMaskValidCounts();
    char phHdr[64]{};
    std::snprintf(phHdr, sizeof(phHdr), "Phase Mask (%zu px)", counts[m_bokehPhase]);
    drawSectionHeader(phHdr);
    for (int p = 0; p < 3; ++p) {
        if (p > 0) ImGui::SameLine(0.0f, 2.0f);
        pushGlassBtnStyle(m_bokehPhase == p);
        if (ImGui::Button(kPhaseLabels[p], ImVec2((ImGui::GetContentRegionAvail().x) / (3 - p) - 2.0f, 0.0f))) {
            m_bokehPhase = p;
            m_bokehPhaseLock = p;
            m_maskTexDirty = true;
        }
        popGlassBtnStyle();
    }

    auto drawLayerRow = [&](const char* lbl, int layerIdx) {
        auto& pc = vfx.bokehPhaseCfg(layerIdx, m_bokehPhase);
        ImGui::PushID(lbl);
        ImGui::Text("%s", lbl);
        ImGui::SameLine(52.0f);
        ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - 134.0f));
        if (ImGui::SliderFloat("##sp", &pc.minSpacingRatio, 0.1f, 2.0f, "%.2f")) vfx.rebuildBokehPools();
        ImGui::SameLine();
        pushGlassBtnStyle(!pc.isGradient);
        if (ImGui::SmallButton("Sol")) pc.isGradient = false;
        popGlassBtnStyle();
        ImGui::SameLine(0.0f, 2.0f);
        pushGlassBtnStyle(pc.isGradient);
        if (ImGui::SmallButton("Grd")) pc.isGradient = true;
        popGlassBtnStyle();
        ImGui::SameLine();
        if (ImGui::SmallButton("R")) vfx.resetBokehSpacing(layerIdx, m_bokehPhase);
        ImGui::PopID();
    };
    drawLayerRow("Large", 0);
    drawLayerRow("Small", 1);

    float cld = vfx.bokehCrossLayerMinDist();
    if (ImGui::SliderFloat("Cross-Layer Dist", &cld, 0.0f, 1.5f, "%.2f")) vfx.setBokehCrossLayerMinDist(cld);
    if (ImGui::Button("Copy Mask to All Phases", ImVec2(-1.0f, 0.0f))) {
        vfx.copyMaskToAllPhases(true, m_bokehPhase);
        setStatus("Copied mask to all phases");
    }

    // Scale & Opacity
    drawSectionHeader("Scale & Opacity");
    auto& lc = vfx.bokehPhaseCfg(0, m_bokehPhase);
    auto& sc = vfx.bokehPhaseCfg(1, m_bokehPhase);
    if (ImGui::SliderFloat("L Size", &lc.sizeScale, 0.25f, 3.0f, "%.2f")) vfx.rebuildBokehPools();
    ImGui::SliderFloat("L Opacity", &lc.opacityScale, 0.0f, 3.0f, "%.2f");
    if (ImGui::SliderFloat("S Size", &sc.sizeScale, 0.25f, 3.0f, "%.2f")) vfx.rebuildBokehPools();
    ImGui::SliderFloat("S Opacity", &sc.opacityScale, 0.0f, 3.0f, "%.2f");
    if (ImGui::Button("Reset Phase Scales", ImVec2(-1.0f, 0.0f))) vfx.resetBokehPhaseScales(m_bokehPhase);

    // Mask Brush
    drawSectionHeader("Mask Brush");
    pushGlassBtnStyle(m_bokehManualMode == 0 && m_bokehBrushMode == 0);
    if (ImGui::Button("Paint", ImVec2(76.0f, 0.0f))) { m_bokehManualMode = 0; m_bokehBrushMode = 0; }
    popGlassBtnStyle();
    ImGui::SameLine(0.0f, 2.0f);
    pushGlassBtnStyle(m_bokehManualMode == 0 && m_bokehBrushMode == 1);
    if (ImGui::Button("Erase", ImVec2(76.0f, 0.0f))) { m_bokehManualMode = 0; m_bokehBrushMode = 1; }
    popGlassBtnStyle();
    ImGui::SliderFloat("Brush Size", &m_bokehBrushSize, 3.0f, 45.0f, "%.0f");

    std::string err;
    if (ImGui::Button("Default")) { vfx.resetMaskToDefault(true, m_bokehPhase); m_maskTexDirty = true; }
    ImGui::SameLine();
    pushGlassBtnStyle(false, false, true);
    if (ImGui::Button("Clear")) { vfx.clearMask(true, m_bokehPhase); m_maskTexDirty = true; }
    popGlassBtnStyle();
    ImGui::SameLine();
    if (ImGui::Button("Save Mask")) {
        if (vfx.saveMaskPng(true, m_bokehPhase, cfg.rootDir, err)) setStatus("Saved bokeh mask!");
        else setStatus("Err: " + err, true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save All")) {
        bool ok = true;
        for (int p = 0; p < 3; ++p) if (!vfx.saveMaskPng(true, p, cfg.rootDir, err)) { ok = false; break; }
        setStatus(ok ? "Saved 3 bokeh masks!" : ("Err: " + err), !ok);
    }

    // Manual Placement
    char manHdr[64]{};
    std::snprintf(manHdr, sizeof(manHdr), "Manual Placement (%zu)", vfx.bokehManualCountForPhase(m_bokehPhase));
    drawSectionHeader(manHdr);
    pushGlassBtnStyle(m_bokehManualMode == 1);
    if (ImGui::Button("Place")) m_bokehManualMode = (m_bokehManualMode == 1) ? 0 : 1;
    popGlassBtnStyle();
    ImGui::SameLine();
    pushGlassBtnStyle(m_bokehManualMode == 2);
    if (ImGui::Button("Delete")) m_bokehManualMode = (m_bokehManualMode == 2) ? 0 : 2;
    popGlassBtnStyle();
    ImGui::SameLine();
    pushGlassBtnStyle(false, false, true);
    if (ImGui::Button("Clear Manual")) vfx.clearBokehManualPoints(m_bokehPhase);
    popGlassBtnStyle();
    ImGui::SameLine();
    ImGui::TextDisabled("Shift: Small");

    // Seed
    drawSectionHeader("Seed");
    int seed = static_cast<int>(vfx.bokehSeed());
    ImGui::SetNextItemWidth(100.0f);
    if (ImGui::InputInt("##bseed", &seed, 0, 0)) vfx.setBokehSeed(static_cast<uint32_t>(std::max(1, seed)));
    ImGui::SameLine();
    if (ImGui::SmallButton("-1")) vfx.setBokehSeed(std::max(1u, vfx.bokehSeed() - 1u));
    ImGui::SameLine();
    if (ImGui::SmallButton("+1")) vfx.setBokehSeed(vfx.bokehSeed() + 1u);
    ImGui::SameLine();
    pushGlassBtnStyle(true);
    if (ImGui::SmallButton("Reroll")) vfx.setBokehSeed(static_cast<uint32_t>(1 + (std::rand() % 99999)));
    popGlassBtnStyle();
    ImGui::SameLine();
    if (ImGui::SmallButton("Rebuild")) vfx.rebuildBokehPools();

    // Playback
    drawSectionHeader("Playback");
    ImGui::TextDisabled("Elapsed: %.1fs", vfx.elapsedTime());
    const char* lockLabels[] = {"Auto (Timeline)", "Lock: beforeZoom", "Lock: duringZoom", "Lock: afterZoom"};
    int lockIdx = m_bokehPhaseLock + 1;
    if (ImGui::Combo("Phase Lock", &lockIdx, lockLabels, 4)) m_bokehPhaseLock = lockIdx - 1;
    pushGlassBtnStyle(vfx.bokehFreeze);
    if (ImGui::Button(vfx.bokehFreeze ? "Resume" : "Freeze")) vfx.bokehFreeze = !vfx.bokehFreeze;
    popGlassBtnStyle();
    ImGui::SameLine();
    ImGui::Checkbox("Show Mask", &m_bokehShowMask);
    ImGui::SameLine();
    ImGui::Checkbox("Show Bounds", &m_bokehShowBounds);
}

// ============================================================================
// Tab 6 — Glitter (1:1 GlitterLayer.vue)
// ============================================================================
void DevToolsPanel::drawGlitterTab(CharacterConfig& cfg, SpineCharacter& character, VfxLayersD3D11& vfx) {
    drawSectionHeader("Viewport Zoom");
    float z = m_canvasZoom;
    ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x - 102.0f));
    if (ImGui::SliderFloat("##gz", &z, 0.25f, 2.0f, "%.0f%%")) setCanvasZoom(z, character, vfx);
    ImGui::SameLine();
    if (ImGui::SmallButton("50%##g50")) setCanvasZoom(0.5f, character, vfx);
    ImGui::SameLine();
    if (ImGui::SmallButton("100%##g100")) setCanvasZoom(1.0f, character, vfx);

    const auto counts = vfx.glitterMaskValidCounts();
    char phHdr[64]{};
    std::snprintf(phHdr, sizeof(phHdr), "Phase Mask (%zu px)", counts[m_glitterPhase]);
    drawSectionHeader(phHdr);
    for (int p = 0; p < 3; ++p) {
        if (p > 0) ImGui::SameLine(0.0f, 2.0f);
        pushGlassBtnStyle(m_glitterPhase == p);
        if (ImGui::Button(kPhaseLabels[p], ImVec2((ImGui::GetContentRegionAvail().x) / (3 - p) - 2.0f, 0.0f))) {
            m_glitterPhase = p;
            m_glitterPhaseLock = p;
            m_maskTexDirty = true;
        }
        popGlassBtnStyle();
    }
    if (ImGui::Button("Copy Mask to All Phases", ImVec2(-1.0f, 0.0f))) {
        vfx.copyMaskToAllPhases(false, m_glitterPhase);
        setStatus("Copied glitter mask to all");
    }

    drawSectionHeader("Mask Brush");
    pushGlassBtnStyle(m_glitterBrushMode == 0);
    if (ImGui::Button("Paint", ImVec2(76.0f, 0.0f))) m_glitterBrushMode = 0;
    popGlassBtnStyle();
    ImGui::SameLine(0.0f, 2.0f);
    pushGlassBtnStyle(m_glitterBrushMode == 1);
    if (ImGui::Button("Erase", ImVec2(76.0f, 0.0f))) m_glitterBrushMode = 1;
    popGlassBtnStyle();
    ImGui::SliderFloat("Brush Size", &m_glitterBrushSize, 3.0f, 45.0f, "%.0f");

    std::string err;
    if (ImGui::Button("Full")) { vfx.resetMaskToDefault(false, m_glitterPhase); m_maskTexDirty = true; }
    ImGui::SameLine();
    pushGlassBtnStyle(false, false, true);
    if (ImGui::Button("Clear")) { vfx.clearMask(false, m_glitterPhase); m_maskTexDirty = true; }
    popGlassBtnStyle();
    ImGui::SameLine();
    if (ImGui::Button("Save Mask")) {
        if (vfx.saveMaskPng(false, m_glitterPhase, cfg.rootDir, err)) setStatus("Saved glitter mask!");
        else setStatus("Err: " + err, true);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save All")) {
        bool ok = true;
        for (int p = 0; p < 3; ++p) if (!vfx.saveMaskPng(false, p, cfg.rootDir, err)) { ok = false; break; }
        setStatus(ok ? "Saved 3 glitter masks!" : ("Err: " + err), !ok);
    }

    drawSectionHeader("Parameters");
    auto& gc = vfx.glitterPhaseCfg(m_glitterPhase);
    if (ImGui::SliderInt("Count", &gc.count, 0, 180)) vfx.rebuildGlitterPools();
    ImGui::SliderFloat("Min Size", &gc.minSize, 0.5f, 6.0f, "%.1f");
    ImGui::SliderFloat("Max Size", &gc.maxSize, 1.0f, 8.0f, "%.1f");
    ImGui::SliderFloat("Opacity", &gc.opacity, 0.05f, 1.0f, "%.2f");
    ImGui::SliderFloat("Speed", &gc.speed, 0.0f, 0.05f, "%.3f");
    ImGui::SliderFloat("Twinkle", &gc.twinkleSpeed, 0.2f, 6.0f, "%.1f");

    drawSectionHeader("Seed & Playback");
    int seed = static_cast<int>(vfx.glitterSeed());
    ImGui::SetNextItemWidth(100.0f);
    if (ImGui::InputInt("##gseed", &seed, 0, 0)) vfx.setGlitterSeed(static_cast<uint32_t>(std::max(1, seed)));
    ImGui::SameLine();
    if (ImGui::SmallButton("-1")) vfx.setGlitterSeed(std::max(1u, vfx.glitterSeed() - 1u));
    ImGui::SameLine();
    if (ImGui::SmallButton("+1")) vfx.setGlitterSeed(vfx.glitterSeed() + 1u);
    ImGui::SameLine();
    pushGlassBtnStyle(true);
    if (ImGui::SmallButton("Reroll")) vfx.setGlitterSeed(static_cast<uint32_t>(1 + (std::rand() % 99999)));
    popGlassBtnStyle();
    if (ImGui::Button("Rebuild Pools")) vfx.rebuildGlitterPools();
    ImGui::SameLine();
    if (ImGui::Button("Reset Phase")) vfx.resetGlitterPhase(m_glitterPhase);

    const char* lockLabels[] = {"Auto (Timeline)", "Lock: beforeZoom", "Lock: duringZoom", "Lock: afterZoom"};
    int lockIdx = m_glitterPhaseLock + 1;
    if (ImGui::Combo("Phase Lock", &lockIdx, lockLabels, 4)) m_glitterPhaseLock = lockIdx - 1;
    pushGlassBtnStyle(vfx.glitterFreeze);
    if (ImGui::Button(vfx.glitterFreeze ? "Resume" : "Freeze")) vfx.glitterFreeze = !vfx.glitterFreeze;
    popGlassBtnStyle();
    ImGui::SameLine();
    ImGui::Checkbox("Show Mask", &m_glitterShowMask);
}

// ============================================================================
// Tab 7 — Post-Processing
// ============================================================================
void DevToolsPanel::drawPostProcessTab(CharacterConfig& cfg, PostProcessD3D11& postProcess,
                                       VfxLayersD3D11& vfxLayers, ClickFxD3D11& clickFx,
                                       const DevToolsRuntimeState& runtime) {
    PostProcessParams& pp = cfg.postProcess;

    if (runtime.enablePostProcess) {
        ImGui::Checkbox("Post-Processing (Master)", runtime.enablePostProcess);
        ImGui::SameLine();
        ImGui::TextDisabled("[%s]", postProcess.bufferLabel());
    }

    if (ImGui::Checkbox("Eco / iGPU Mode", &pp.ecoMode)) clickFx.setEcoMode(pp.ecoMode);
    ImGui::SameLine();
    ImGui::Checkbox("HDR 16F", &pp.toggleHdr);
    ImGui::Checkbox("4x MSAA", &pp.toggleMsaa);
    ImGui::SameLine();
    ImGui::Checkbox("Linear Space", &pp.toggleLinear);

    drawSectionHeader("VFX Layers");
    ImGui::Checkbox("Bokeh", &vfxLayers.enableBokeh);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::SliderFloat("##bop", &vfxLayers.userBokehOpacity, 0.0f, 1.0f, "Opacity %.2f");

    ImGui::Checkbox("Glitter", &vfxLayers.enableGlitter);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::SliderFloat("##gop", &vfxLayers.userGlitterOpacity, 0.0f, 1.0f, "Opacity %.2f");

    bool fxEn = clickFx.isEnabled();
    if (ImGui::Checkbox("BA Click FX", &fxEn)) clickFx.setEnabled(fxEn);
    bool fxCk = clickFx.isClickEnabled();
    ImGui::SameLine();
    if (ImGui::Checkbox("Click", &fxCk)) clickFx.setClickEnabled(fxCk);
    bool fxTr = clickFx.isTrailEnabled();
    ImGui::SameLine();
    if (ImGui::Checkbox("Trail", &fxTr)) clickFx.setTrailEnabled(fxTr);

    drawSectionHeader("URP Passes");
    pushGlassBtnStyle(false);
    if (ImGui::Button("All ON")) {
        pp.toggleColorAdj = pp.toggleLGG = pp.toggleCA = pp.toggleDOF = pp.togglePanini = true;
        if (runtime.enablePostProcess) *runtime.enablePostProcess = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("All OFF")) {
        pp.toggleColorAdj = pp.toggleLGG = pp.toggleCA = pp.toggleDOF = pp.togglePanini = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("Replay URP Intro")) {
        postProcess.playStartIntro(pp, cfg.postProcessIntroMs * 0.001f);
    }
    popGlassBtnStyle();

    if (ImGui::CollapsingHeader("Color Adjustments", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Enable ColorAdj", &pp.toggleColorAdj);
        if (ImGui::SliderFloat("Exposure", &pp.postExposure, -3.0f, 5.0f, "%.2f")) pp.useColorAdj = true;
        if (ImGui::SliderFloat("Contrast", &pp.contrast, -100.0f, 100.0f, "%.0f")) pp.useColorAdj = true;
        if (ImGui::SliderFloat("Saturation", &pp.saturation, -100.0f, 100.0f, "%.0f")) pp.useColorAdj = true;
        if (ImGui::ColorEdit3("Filter RGB", pp.colorFilter.data())) {
            pp.useColorAdj = true;
            pp.colorFilterEdited = true;
        }
    }
    if (ImGui::CollapsingHeader("Lift / Gamma / Gain")) {
        ImGui::Checkbox("Enable LGG", &pp.toggleLGG);
        if (ImGui::SliderFloat4("Lift", pp.lift.data(), -1.0f, 2.0f, "%.2f")) pp.useLGG = true;
        if (ImGui::SliderFloat4("Gamma", pp.gamma.data(), -1.0f, 2.0f, "%.2f")) pp.useLGG = true;
        if (ImGui::SliderFloat4("Gain", pp.gain.data(), -1.0f, 2.0f, "%.2f")) pp.useLGG = true;
    }
    if (ImGui::CollapsingHeader("Chromatic Aberration")) {
        ImGui::Checkbox("Enable CA", &pp.toggleCA);
        if (ImGui::SliderFloat("Intensity", &pp.caIntensity, 0.0f, 1.0f, "%.2f")) pp.useCA = true;
    }
    if (ImGui::CollapsingHeader("Depth of Field")) {
        ImGui::Checkbox("Enable DOF", &pp.toggleDOF);
        if (ImGui::SliderFloat("Max Radius", &pp.dofRadius, 0.0f, 6.0f, "%.2f")) {
            pp.useDOF = true;
            pp.baseDofRadius = pp.dofRadius;
        }
    }
    if (ImGui::CollapsingHeader("Panini Projection")) {
        ImGui::Checkbox("Enable Panini", &pp.togglePanini);
        if (ImGui::SliderFloat("Distance", &pp.paniniDistance, 0.0f, 1.0f, "%.2f")) pp.usePanini = true;
        if (ImGui::SliderFloat("CropToFit", &pp.paniniCrop, 0.0f, 1.0f, "%.2f")) pp.usePanini = true;
    }
}

void DevToolsPanel::drawExportModal(const CharacterConfig& cfg) {
    if (ImGui::BeginPopupModal("Export to BA-MemorialLobby-FX", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Target public/ folder:");
        ImGui::SetNextItemWidth(420.0f);
        ImGui::InputText("##exp_dir", m_exportDir, sizeof(m_exportDir));
        ImGui::Checkbox("Sync full character folder assets", &m_syncAssets);
        ImGui::Spacing();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Export Now", ImVec2(120.0f, 0.0f))) {
            exportToWeb(cfg);
            ImGui::CloseCurrentPopup();
        }
        popGlassBtnStyle();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(90.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

// ============================================================================
// Atomic JSON Serializers (1:1 WebView2 Schema Preservation)
// ============================================================================
json DevToolsPanel::buildInfoEntryJson(const CharacterConfig& cfg) const {
    json entry = json::object();
    if (!cfg.cameraBone.empty()) entry["cameraBone"] = cfg.cameraBone;
    if (!cfg.panBone.empty()) entry["panBone"] = cfg.panBone;

    json bones = json::object();
    auto setB = [&](const char* k, const std::string& hb) {
        if (hb.empty()) return;
        auto it = m_controlMap.find(hb);
        if (it != m_controlMap.end() && !it->second.empty() && it->second != hb) {
            bones[k] = json{{"hitbox", hb}, {"control", it->second}};
        } else {
            bones[k] = hb;
        }
    };
    setB("pat1", cfg.pat1Bone);
    setB("pat2", cfg.pat2Bone);
    setB("talk", cfg.talkBone);
    setB("talk2", cfg.talk2Bone);
    setB("look", cfg.lookBone);
    setB("cheek", cfg.cheekBone);
    entry["bones"] = std::move(bones);

    writePhysicsJson(entry["lookClamp"], cfg.lookClamp);
    writePhysicsJson(entry["pat1Physics"], cfg.pat1Physics);
    if (cfg.hasPat2Physics) writePhysicsJson(entry["pat2Physics"], cfg.pat2Physics);

    writeHitboxJson(entry, "pat1Bounds", cfg.pat1Bounds);
    writeHitboxJson(entry, "pat2Bounds", cfg.pat2Bounds);
    writeHitboxJson(entry, "talkBounds", cfg.talkBounds);
    writeHitboxJson(entry, "talk2Bounds", cfg.talk2Bounds);
    writeHitboxJson(entry, "lookBounds", cfg.lookBounds);
    writeHitboxJson(entry, "cheekBounds", cfg.cheekBounds);

    if (!cfg.slotOverrides.empty()) {
        json ov = json::object();
        for (const auto& r : cfg.slotOverrides) {
            if (r.pattern.empty()) continue;
            const bool onlyAlpha = r.hasAlphaMult && !r.hasVisible && !r.hasForceAlpha && !r.hasTint;
            if (onlyAlpha) {
                ov[r.pattern] = jnum(r.alphaMult, 2);
            } else {
                json obj = json::object();
                if (r.hasVisible) obj["visible"] = r.visible;
                if (r.hasAlphaMult) obj["alphaMult"] = jnum(r.alphaMult, 2);
                if (r.hasForceAlpha) obj["forceAlpha"] = jnum(r.forceAlpha, 2);
                if (r.hasTint) obj["tint"] = json::array({r.tint[0], r.tint[1], r.tint[2]});
                ov[r.pattern] = std::move(obj);
            }
        }
        entry["slotOverrides"] = std::move(ov);
    }
    return entry;
}

bool DevToolsPanel::saveInfoJson(const CharacterConfig& cfg, const fs::path& infoPath, std::string& outErr) {
    try {
        json root = json::object();
        readJsonFile(infoPath, root);
        if (!root.is_object()) root = json::object();
        const std::string targetKey = (!cfg.sid.empty() && root.contains(cfg.sid) && root[cfg.sid].is_object())
                                          ? cfg.sid : "default";
        if (!root.contains(targetKey) || !root[targetKey].is_object()) root[targetKey] = json::object();
        json& dst = root[targetKey];

        const json patch = buildInfoEntryJson(cfg);
        if (!patch.contains("cameraBone")) dst.erase("cameraBone");
        if (!patch.contains("panBone")) dst.erase("panBone");
        if (!patch.contains("slotOverrides")) dst.erase("slotOverrides");
        for (const char* bk : {"pat1Bounds", "pat2Bounds", "talkBounds", "talk2Bounds", "lookBounds", "cheekBounds"}) {
            if (!patch.contains(bk)) dst.erase(bk);
        }
        for (auto it = patch.begin(); it != patch.end(); ++it) {
            if (it.key() == "bones" && dst.contains("bones") && dst["bones"].is_object()) {
                dst["bones"] = it.value();
            } else {
                dst[it.key()] = it.value();
            }
        }
        if (!writeJsonAtomic(infoPath, root, outErr)) return false;
        if (infoPath == (cfg.rootDir / "info.json")) reloadJsonEditorFromDisk(cfg);
        return true;
    } catch (const std::exception& ex) {
        outErr = ex.what();
        return false;
    }
}

bool DevToolsPanel::savePlayRuleJson(const CharacterConfig& cfg, std::string& outErr) {
    try {
        const fs::path p = cfg.rootDir / "playRule.json";
        json existing = json::object();
        readJsonFile(p, existing);
        if (!existing.is_object()) existing = json::object();

        std::string targetKey = "default";
        if (!cfg.sid.empty() && cfg.sid != "default" && existing.contains(cfg.sid)) targetKey = cfg.sid;
        else if (!cfg.resourceId.empty() && existing.contains(cfg.resourceId)) targetKey = cfg.resourceId;
        else if (!cfg.sid.empty() && cfg.sid != "default" && !existing.contains("default")) targetKey = cfg.sid;

        json prev = (existing.contains(targetKey) && existing[targetKey].is_object())
                        ? existing[targetKey] : json::object();
        json next = prev;
        const std::unordered_set<std::string> nonInt = {"start", "idle", "home", "idle_r", "additionalanim", "talkMix"};
        for (auto it = m_editablePlayRule.begin(); it != m_editablePlayRule.end(); ++it) {
            if (nonInt.contains(it.key()) || it.value().is_null()) continue;
            if (it.key() == "pat1" && prev.contains("pat") && !prev.contains("pat1")) {
                next["pat"] = it.value();
                continue;
            }
            if (it.key() == "cheek" && prev.contains("chin") && !prev.contains("cheek")) {
                next["chin"] = it.value();
                continue;
            }
            next[it.key()] = it.value();
        }
        if (m_editablePlayRule.contains("start") && m_editablePlayRule["start"].is_array()) {
            next["start"] = m_editablePlayRule["start"];
        }
        if (m_editablePlayRule.contains("idle") && m_editablePlayRule["idle"].is_array()) {
            next["idle"] = m_editablePlayRule["idle"];
        }
        if (m_editablePlayRule.contains("additionalanim") && m_editablePlayRule["additionalanim"].is_array() &&
            !m_editablePlayRule["additionalanim"].empty() && !prev.contains("additionalanim")) {
            next["additionalanim"] = m_editablePlayRule["additionalanim"];
        }
        existing[targetKey] = std::move(next);
        if (!writeJsonAtomic(p, existing, outErr)) return false;
        reloadJsonEditorFromDisk(cfg);
        return true;
    } catch (const std::exception& ex) {
        outErr = ex.what();
        return false;
    }
}

bool DevToolsPanel::saveSubtitlesJson(const CharacterConfig& cfg, std::string& outErr) {
    try {
        const fs::path p = cfg.rootDir / "subtitles.json";
        json rows = json::array();
        for (const auto& s : cfg.subtitles) {
            json row{{"anim", s.anim}, {"file", s.file}, {"subtitle", s.subtitle}};
            if (s.append) row["append"] = true;
            if (s.reset) row["reset"] = true;
            if (s.charSpeedMs > 0.0f) row["charSpeedMs"] = jnum(s.charSpeedMs, 2);
            rows.push_back(std::move(row));
        }

        json existing;
        const bool hadFile = readJsonFile(p, existing);
        if (hadFile && existing.is_array()) {
            if (!writeJsonAtomic(p, rows, outErr)) return false;
            reloadJsonEditorFromDisk(cfg);
            return true;
        }
        if (!hadFile || !existing.is_object()) existing = json::object();
        const std::string key = (!cfg.sid.empty() && existing.contains(cfg.sid)) ? cfg.sid : "default";
        existing[key] = std::move(rows);
        if (!writeJsonAtomic(p, existing, outErr)) return false;
        reloadJsonEditorFromDisk(cfg);
        return true;
    } catch (const std::exception& ex) {
        outErr = ex.what();
        return false;
    }
}

json DevToolsPanel::buildBokehJsonSnippet(const VfxLayersD3D11& vfx, const json* existingEntry) const {
    json out = (existingEntry && existingEntry->is_object()) ? *existingEntry : json::object();
    out["seed"] = vfx.bokehSeed();
    out["crossLayerMinDist"] = jnum(vfx.bokehCrossLayerMinDist(), 2);
    if (!out.contains("ringCenter")) out["ringCenter"] = jnum(vfx.bokehRingCenter(), 2);
    if (!out.contains("ringFalloff")) out["ringFalloff"] = jnum(vfx.bokehRingFalloff(), 2);

    json tl = (out.contains("timeline") && out["timeline"].is_object()) ? out["timeline"] : json::object();
    tl["zoomStart"] = jnum(vfx.bokehZoomStart(), 3);
    tl["zoomEnd"] = jnum(vfx.bokehZoomEnd(), 3);
    out["timeline"] = std::move(tl);

    json masks = (out.contains("masks") && out["masks"].is_object()) ? out["masks"] : json::object();
    for (int p = 0; p < 3; ++p) {
        if (!masks.contains(kPhaseNames[p])) {
            masks[kPhaseNames[p]] = std::string("./masks/bokeh_") + kPhaseNames[p] + ".png";
        }
    }
    out["masks"] = std::move(masks);

    const char* lNames[] = {"large", "small"};
    json layers = (out.contains("layers") && out["layers"].is_object()) ? out["layers"] : json::object();
    json sizeScale = json::object();
    json opScale = json::object();
    for (int l = 0; l < 2; ++l) {
        json lObj = (layers.contains(lNames[l]) && layers[lNames[l]].is_object()) ? layers[lNames[l]] : json::object();
        json ssL = json::object();
        json osL = json::object();
        for (int p = 0; p < 3; ++p) {
            const auto& pc = vfx.bokehPhaseCfg(l, p);
            json pObj = (lObj.contains(kPhaseNames[p]) && lObj[kPhaseNames[p]].is_object())
                            ? lObj[kPhaseNames[p]] : json::object();
            pObj["count"] = pc.count;
            pObj["minSpacingRatio"] = jnum(pc.minSpacingRatio, 2);
            pObj["shape"] = pc.isGradient ? "gradient" : "solid";
            pObj["edgeSoftness"] = jnum(pc.edgeSoftness, 2);
            lObj[kPhaseNames[p]] = std::move(pObj);
            ssL[kPhaseNames[p]] = jnum(pc.sizeScale, 2);
            osL[kPhaseNames[p]] = jnum(pc.opacityScale, 2);
        }
        layers[lNames[l]] = std::move(lObj);
        sizeScale[lNames[l]] = std::move(ssL);
        opScale[lNames[l]] = std::move(osL);
    }
    out["layers"] = std::move(layers);

    json manual = json::array();
    for (int l = 0; l < 2; ++l) {
        for (int p = 0; p < 3; ++p) {
            for (const auto& pt : vfx.bokehManualPoints(l, p)) {
                manual.push_back(json{{"phase", kPhaseNames[p]}, {"layer", lNames[l]},
                                      {"x", jnum(pt.x, 4)}, {"y", jnum(pt.y, 4)}});
            }
        }
    }
    out["manualPositions"] = std::move(manual);
    out["sizeScale"] = std::move(sizeScale);
    out["opacityScale"] = std::move(opScale);
    return out;
}

bool DevToolsPanel::saveBokehJson(const CharacterConfig& cfg, const VfxLayersD3D11& vfx, std::string& outErr) {
    try {
        const fs::path p = cfg.rootDir / "bokeh.json";
        json existing = json::object();
        readJsonFile(p, existing);
        if (!existing.is_object()) existing = json::object();
        const std::string key = (!cfg.sid.empty() && existing.contains(cfg.sid)) ? cfg.sid : "default";
        const json* prev = existing.contains(key) ? &existing[key] : nullptr;
        existing[key] = buildBokehJsonSnippet(vfx, prev);
        if (!writeJsonAtomic(p, existing, outErr)) return false;
        reloadJsonEditorFromDisk(cfg);
        return true;
    } catch (const std::exception& ex) {
        outErr = ex.what();
        return false;
    }
}

json DevToolsPanel::buildGlitterJsonSnippet(const VfxLayersD3D11& vfx, const json* existingEntry) const {
    json out = (existingEntry && existingEntry->is_object()) ? *existingEntry : json::object();
    out["seed"] = vfx.glitterSeed();
    json tl = (out.contains("timeline") && out["timeline"].is_object()) ? out["timeline"] : json::object();
    tl["zoomStart"] = jnum(vfx.glitterZoomStart(), 3);
    tl["zoomEnd"] = jnum(vfx.glitterZoomEnd(), 3);
    out["timeline"] = std::move(tl);

    json masks = (out.contains("masks") && out["masks"].is_object()) ? out["masks"] : json::object();
    for (int p = 0; p < 2; ++p) {
        if (!masks.contains(kPhaseNames[p])) {
            masks[kPhaseNames[p]] = std::string("./masks/glitter_") + kPhaseNames[p] + ".png";
        }
    }
    out["masks"] = std::move(masks);

    json layers = (out.contains("layers") && out["layers"].is_object()) ? out["layers"] : json::object();
    for (int p = 0; p < 3; ++p) {
        const auto& gc = vfx.glitterPhaseCfg(p);
        json pObj = (layers.contains(kPhaseNames[p]) && layers[kPhaseNames[p]].is_object())
                        ? layers[kPhaseNames[p]] : json::object();
        pObj["enabled"] = gc.enabled;
        pObj["count"] = gc.count;
        pObj["minSize"] = jnum(gc.minSize, 2);
        pObj["maxSize"] = jnum(gc.maxSize, 2);
        pObj["opacity"] = jnum(gc.opacity, 2);
        pObj["speed"] = jnum(gc.speed, 4);
        pObj["twinkleSpeed"] = jnum(gc.twinkleSpeed, 2);
        layers[kPhaseNames[p]] = std::move(pObj);
    }
    out["layers"] = std::move(layers);
    return out;
}

bool DevToolsPanel::saveGlitterJson(const CharacterConfig& cfg, const VfxLayersD3D11& vfx, std::string& outErr) {
    try {
        const fs::path p = cfg.rootDir / "glitter.json";
        json existing = json::object();
        readJsonFile(p, existing);
        if (!existing.is_object()) existing = json::object();
        const std::string key = (!cfg.sid.empty() && existing.contains(cfg.sid)) ? cfg.sid : "default";
        const json* prev = existing.contains(key) ? &existing[key] : nullptr;
        existing[key] = buildGlitterJsonSnippet(vfx, prev);
        if (!writeJsonAtomic(p, existing, outErr)) return false;
        reloadJsonEditorFromDisk(cfg);
        return true;
    } catch (const std::exception& ex) {
        outErr = ex.what();
        return false;
    }
}

bool DevToolsPanel::saveEffectsJson(const CharacterConfig& cfg, std::string& outErr) {
    try {
        const fs::path fxDir = cfg.rootDir / "effects";
        const PostProcessParams& pp = cfg.postProcess;

        if (pp.useColorAdj) {
            const fs::path p = fxDir / "ColorAdjustments.json";
            json doc = loadOrCreateEffectJson(p, "ColorAdjustments");
            doc["contrast"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.contrast, 4)}};
            doc["saturation"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.saturation, 4)}};
            doc["colorFilter"] = {
                {"m_OverrideState", 1},
                {"m_Value", {{"r", jnum(pp.colorFilter[0], 4)}, {"g", jnum(pp.colorFilter[1], 4)}, {"b", jnum(pp.colorFilter[2], 4)}, {"a", 1}}}
            };
            if (!doc.contains("postExposure") || std::abs(pp.postExposure) > 0.0001f) {
                doc["postExposure"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.postExposure, 4)}};
            }
            if (!writeJsonAtomic(p, doc, outErr)) return false;
        }
        if (pp.useLGG) {
            const fs::path p = fxDir / "LiftGammaGain.json";
            json doc = loadOrCreateEffectJson(p, "LiftGammaGain");
            doc["lift"] = {{"m_OverrideState", 1}, {"m_Value", {{"x", jnum(pp.lift[0], 4)}, {"y", jnum(pp.lift[1], 4)}, {"z", jnum(pp.lift[2], 4)}, {"w", jnum(pp.lift[3], 4)}}}};
            doc["gamma"] = {{"m_OverrideState", 1}, {"m_Value", {{"x", jnum(pp.gamma[0], 4)}, {"y", jnum(pp.gamma[1], 4)}, {"z", jnum(pp.gamma[2], 4)}, {"w", jnum(pp.gamma[3], 4)}}}};
            doc["gain"] = {{"m_OverrideState", 1}, {"m_Value", {{"x", jnum(pp.gain[0], 4)}, {"y", jnum(pp.gain[1], 4)}, {"z", jnum(pp.gain[2], 4)}, {"w", jnum(pp.gain[3], 4)}}}};
            if (!writeJsonAtomic(p, doc, outErr)) return false;
        }
        if (pp.useCA) {
            const fs::path p = fxDir / "ChromaticAberration.json";
            json doc = loadOrCreateEffectJson(p, "ChromaticAberration");
            doc["intensity"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.caIntensity, 4)}};
            if (!writeJsonAtomic(p, doc, outErr)) return false;
        }
        if (pp.useDOF) {
            const fs::path p = fxDir / "DepthOfField.json";
            json doc = loadOrCreateEffectJson(p, "DepthOfField");
            doc["gaussianMaxRadius"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.dofRadius > 0.0001f ? pp.dofRadius : pp.baseDofRadius, 4)}};
            if (!writeJsonAtomic(p, doc, outErr)) return false;
        }
        if (pp.usePanini) {
            const fs::path p = fxDir / "PaniniProjection.json";
            json doc = loadOrCreateEffectJson(p, "PaniniProjection");
            doc["distance"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.paniniDistance, 4)}};
            doc["cropToFit"] = {{"m_OverrideState", 1}, {"m_Value", jnum(pp.paniniCrop, 4)}};
            if (!writeJsonAtomic(p, doc, outErr)) return false;
        }
        reloadJsonEditorFromDisk(cfg);
        return true;
    } catch (const std::exception& ex) {
        outErr = ex.what();
        return false;
    }
}

bool DevToolsPanel::exportToWeb(const CharacterConfig& cfg) {
    const fs::path srcInfo = cfg.rootDir / "info.json";
    std::string err;
    if (!saveInfoJson(cfg, srcInfo, err)) {
        setStatus("Export failed", true);
        return false;
    }
    const fs::path targetDir(m_exportDir);
    std::error_code ec;
    if (fs::weakly_canonical(cfg.rootDir, ec) == fs::weakly_canonical(targetDir, ec)) {
        setStatus("Exported (in-place)");
        return true;
    }
    fs::create_directories(targetDir, ec);
    if (ec) { setStatus("Export mkdir failed", true); return false; }
    if (m_syncAssets) {
        fs::copy(cfg.rootDir, targetDir, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        if (ec) { setStatus("Asset sync failed", true); return false; }
        setStatus("Exported + synced");
    } else {
        fs::copy_file(srcInfo, targetDir / "info.json", fs::copy_options::overwrite_existing, ec);
        if (ec) { setStatus("Copy info failed", true); return false; }
        setStatus("Exported info.json");
    }
    return true;
}

// ============================================================================
// Tab 9 - Raw JSON Editor (Direct Character .json Editing + Live Hot-Reload)
// ============================================================================
void DevToolsPanel::refreshJsonFileList(const CharacterConfig& cfg) {
    const std::string prevSel = m_jsonLoadedRelPath;
    m_jsonFiles.clear();
    if (cfg.rootDir.empty()) return;

    std::error_code ec;
    const char* kPriority[] = {
        "info.json", "playRule.json", "subtitles.json",
        "bokeh.json", "glitter.json", "project.json"
    };
    std::unordered_set<std::string> seen;
    for (const char* name : kPriority) {
        if (fs::exists(cfg.rootDir / name, ec)) {
            m_jsonFiles.emplace_back(name);
            seen.insert(toLowerAscii(name));
        }
    }

    std::vector<std::string> extraTop;
    if (fs::exists(cfg.rootDir, ec)) {
        for (const auto& ent : fs::directory_iterator(cfg.rootDir, ec)) {
            if (!ent.is_regular_file(ec)) continue;
            const std::string ext = toLowerAscii(pathToUtf8(ent.path().extension()));
            if (ext != ".json") continue;
            const std::string fn = pathToUtf8(ent.path().filename());
            if (seen.insert(toLowerAscii(fn)).second) {
                extraTop.push_back(fn);
            }
        }
    }
    std::sort(extraTop.begin(), extraTop.end());
    for (auto& fn : extraTop) m_jsonFiles.push_back(std::move(fn));

    const fs::path fxDir = cfg.rootDir / "effects";
    if (fs::exists(fxDir, ec) && fs::is_directory(fxDir, ec)) {
        std::vector<std::string> fxFiles;
        for (const auto& ent : fs::directory_iterator(fxDir, ec)) {
            if (!ent.is_regular_file(ec)) continue;
            const std::string ext = toLowerAscii(pathToUtf8(ent.path().extension()));
            if (ext != ".json") continue;
            fxFiles.push_back("effects/" + pathToUtf8(ent.path().filename()));
        }
        std::sort(fxFiles.begin(), fxFiles.end());
        for (auto& fn : fxFiles) m_jsonFiles.push_back(std::move(fn));
    }

    m_jsonSelectedIdx = -1;
    if (!prevSel.empty()) {
        for (size_t i = 0; i < m_jsonFiles.size(); ++i) {
            if (m_jsonFiles[i] == prevSel) {
                m_jsonSelectedIdx = static_cast<int>(i);
                break;
            }
        }
    }
    if (m_jsonSelectedIdx < 0 && !m_jsonFiles.empty()) {
        m_jsonSelectedIdx = 0;
    }
}

void DevToolsPanel::validateJsonEditorBuffer() {
    if (m_jsonEditorText.empty()) {
        m_jsonValid = false;
        m_jsonErrorMsg = "Empty document";
        return;
    }
    try {
        (void)json::parse(m_jsonEditorText);
        m_jsonValid = true;
        m_jsonErrorMsg.clear();
    } catch (const json::parse_error& e) {
        m_jsonValid = false;
        m_jsonErrorMsg = e.what();
    } catch (const std::exception& e) {
        m_jsonValid = false;
        m_jsonErrorMsg = e.what();
    }
}

void DevToolsPanel::loadSelectedJsonFile(const CharacterConfig& cfg) {
    if (m_jsonSelectedIdx < 0 || m_jsonSelectedIdx >= static_cast<int>(m_jsonFiles.size())) {
        m_jsonLoadedRelPath.clear();
        m_jsonEditorText.clear();
        m_jsonValid = true;
        m_jsonDirty = false;
        m_jsonErrorMsg.clear();
        return;
    }
    const std::string& rel = m_jsonFiles[static_cast<size_t>(m_jsonSelectedIdx)];
    const fs::path fullPath = cfg.rootDir / fs::path(std::u8string(reinterpret_cast<const char8_t*>(rel.data()), rel.size()));
    std::ifstream ifs(fullPath, std::ios::binary);
    if (!ifs) {
        m_jsonLoadedRelPath = rel;
        m_jsonEditorText.clear();
        m_jsonValid = false;
        m_jsonDirty = false;
        m_jsonErrorMsg = "Failed to read file: " + rel;
        return;
    }
    m_jsonEditorText.assign(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
    m_jsonEditorText.erase(std::remove(m_jsonEditorText.begin(), m_jsonEditorText.end(), '\r'), m_jsonEditorText.end());
    m_jsonLoadedRelPath = rel;
    m_jsonDirty = false;
    validateJsonEditorBuffer();
}

void DevToolsPanel::reloadJsonEditorFromDisk(const CharacterConfig& cfg) {
    refreshJsonFileList(cfg);
    if (m_jsonSelectedIdx >= 0) {
        loadSelectedJsonFile(cfg);
    }
}

bool DevToolsPanel::saveAndApplyRawJson(CharacterConfig& cfg, SpineCharacter& character,
                                        PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                                        const DevToolsRuntimeState& runtime, std::string& outErr) {
    if (m_jsonLoadedRelPath.empty()) {
        outErr = "No file selected";
        return false;
    }
    validateJsonEditorBuffer();
    if (!m_jsonValid) {
        outErr = "Invalid JSON";
        return false;
    }

    const fs::path targetPath = cfg.rootDir / fs::path(std::u8string(reinterpret_cast<const char8_t*>(m_jsonLoadedRelPath.data()), m_jsonLoadedRelPath.size()));
    std::string toWrite = m_jsonEditorText;
    if (!toWrite.empty() && toWrite.back() != '\n') toWrite.push_back('\n');
    if (!writeTextAtomic(targetPath, toWrite, outErr)) {
        return false;
    }
    m_jsonDirty = false;

    CharacterConfig fresh = loadCharacterConfig(cfg.rootDir);
    if (!fresh.valid) {
        outErr = "Saved, reload warning: " + fresh.errorMessage;
        return false;
    }

    const std::string lowerRel = toLowerAscii(m_jsonLoadedRelPath);
    if (lowerRel == "info.json") {
        cfg.cameraBone = fresh.cameraBone;
        cfg.panBone = fresh.panBone;
        cfg.talkBone = fresh.talkBone;
        cfg.talk2Bone = fresh.talk2Bone;
        cfg.lookBone = fresh.lookBone;
        cfg.pat1Bone = fresh.pat1Bone;
        cfg.pat2Bone = fresh.pat2Bone;
        cfg.cheekBone = fresh.cheekBone;
        cfg.boneBindings = fresh.boneBindings;
        cfg.boneOrder = fresh.boneOrder;
        cfg.bokehZoomStart = fresh.bokehZoomStart;
        cfg.bokehZoomEnd = fresh.bokehZoomEnd;
        cfg.glitterZoomEnd = fresh.glitterZoomEnd;
        cfg.lookClamp = fresh.lookClamp;
        cfg.pat1Physics = fresh.pat1Physics;
        cfg.hasPat1Physics = fresh.hasPat1Physics;
        cfg.pat2Physics = fresh.pat2Physics;
        cfg.hasPat2Physics = fresh.hasPat2Physics;
        cfg.pat1Bounds = fresh.pat1Bounds;
        cfg.pat2Bounds = fresh.pat2Bounds;
        cfg.talkBounds = fresh.talkBounds;
        cfg.talk2Bounds = fresh.talk2Bounds;
        cfg.lookBounds = fresh.lookBounds;
        cfg.cheekBounds = fresh.cheekBounds;
        cfg.slotOverrides = fresh.slotOverrides;
        cfg.softMask = fresh.softMask;
        cfg.introCuts = fresh.introCuts;
        cfg.postProcessIntroMs = fresh.postProcessIntroMs;
        cfg.postProcessCutTransitionMs = fresh.postProcessCutTransitionMs;
        character.applySlotOverrides(cfg.slotOverrides);
        character.rebuildBoneAnchors();
        scanSkeleton(character);
        if (runtime.touchPhysics) runtime.touchPhysics->bindCharacter(character);
    } else if (lowerRel == "playrule.json") {
        cfg.playRule = fresh.playRule;
        cfg.startAnims = fresh.startAnims;
        cfg.idleAnims = fresh.idleAnims;
        cfg.additionalAnims = fresh.additionalAnims;
        cfg.patRule = fresh.patRule;
        cfg.lookRule = fresh.lookRule;
        cfg.cheekRule = fresh.cheekRule;
        syncEditablePlayRule(character);
    } else if (lowerRel == "subtitles.json") {
        cfg.subtitles = fresh.subtitles;
        if (runtime.touchPhysics) runtime.touchPhysics->bindCharacter(character);
    } else if (lowerRel == "bokeh.json" || lowerRel == "glitter.json") {
        vfxLayers.loadForCharacter(cfg, character.viewportWidth(), character.viewportHeight());
        m_maskTexDirty = true;
    } else if (lowerRel.rfind("effects/", 0) == 0) {
        const bool keepEco = cfg.postProcess.ecoMode;
        const bool keepHdr = cfg.postProcess.toggleHdr;
        const bool keepMsaa = cfg.postProcess.toggleMsaa;
        const bool keepLin = cfg.postProcess.toggleLinear;
        cfg.postProcess = fresh.postProcess;
        cfg.postProcess.ecoMode = keepEco;
        cfg.postProcess.toggleHdr = keepHdr;
        cfg.postProcess.toggleMsaa = keepMsaa;
        cfg.postProcess.toggleLinear = keepLin;
        m_initialPostProcess = cfg.postProcess;
        postProcess.stopIntro(cfg.postProcess);
    } else if (lowerRel == "project.json") {
        cfg.defaultL2dScale = fresh.defaultL2dScale;
        cfg.defaultL2dOffsetX = fresh.defaultL2dOffsetX;
        cfg.defaultL2dOffsetY = fresh.defaultL2dOffsetY;
        cfg.defaultEnableParallax = fresh.defaultEnableParallax;
        cfg.defaultParallaxStrength = fresh.defaultParallaxStrength;
        cfg.defaultSubtitleStyle = fresh.defaultSubtitleStyle;
    }
    return true;
}

void DevToolsPanel::drawJsonEditorBody(CharacterConfig& cfg, SpineCharacter& character,
                                       PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                                       const DevToolsRuntimeState& runtime, bool inPopup) {
    if (m_jsonFiles.empty()) {
        refreshJsonFileList(cfg);
        if (m_jsonSelectedIdx >= 0) loadSelectedJsonFile(cfg);
    }

    const char* preview = (m_jsonSelectedIdx >= 0 && m_jsonSelectedIdx < static_cast<int>(m_jsonFiles.size()))
                              ? m_jsonFiles[static_cast<size_t>(m_jsonSelectedIdx)].c_str()
                              : "(no .json files)";
    const float availW = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(std::max(120.0f, availW - 64.0f));
    if (ImGui::BeginCombo("##JsonFileCombo", preview)) {
        for (size_t i = 0; i < m_jsonFiles.size(); ++i) {
            const bool isSel = (static_cast<int>(i) == m_jsonSelectedIdx);
            if (ImGui::Selectable(m_jsonFiles[i].c_str(), isSel)) {
                m_jsonSelectedIdx = static_cast<int>(i);
                loadSelectedJsonFile(cfg);
            }
            if (isSel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    pushGlassBtnStyle(false);
    if (ImGui::Button("Scan", ImVec2(-1.0f, 0.0f))) {
        refreshJsonFileList(cfg);
        loadSelectedJsonFile(cfg);
        setStatus("Rescanned JSONs");
    }
    popGlassBtnStyle();

    pushGlassBtnStyle(false);
    ImGui::BeginDisabled(!m_jsonValid || m_jsonLoadedRelPath.empty());
    if (ImGui::Button("Pretty")) {
        try {
            json parsed = json::parse(m_jsonEditorText);
            m_jsonEditorText = parsed.dump(2);
            m_jsonDirty = true;
            validateJsonEditorBuffer();
            setStatus("Formatted JSON");
        } catch (...) {}
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(m_jsonEditorText.empty());
    if (ImGui::Button("Copy")) {
        ImGui::SetClipboardText(m_jsonEditorText.c_str());
        setStatus("Copied JSON");
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("A-")) {
        m_jsonFontScale = std::clamp(m_jsonFontScale - 0.15f, 0.85f, 2.20f);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%d%%", static_cast<int>(std::round(m_jsonFontScale * 100.0f)));
    ImGui::SameLine();
    if (ImGui::Button("A+")) {
        m_jsonFontScale = std::clamp(m_jsonFontScale + 0.15f, 0.85f, 2.20f);
    }
    ImGui::SameLine();
    if (inPopup) {
        if (ImGui::Button("Dock Back")) {
            m_jsonPopoutOpen = false;
        }
    } else {
        if (ImGui::Button("Pop Out")) {
            m_jsonPopoutOpen = true;
        }
    }
    popGlassBtnStyle();

    const size_t lineCount = 1 + static_cast<size_t>(std::count(m_jsonEditorText.begin(), m_jsonEditorText.end(), '\n'));
    if (m_jsonValid) {
        ImGui::TextColored(ImVec4(0.431f, 0.906f, 0.718f, 1.0f), "Valid JSON  |  %zu lines  |  %zu B%s",
                           lineCount, m_jsonEditorText.size(), m_jsonDirty ? "  (modified)" : "");
    } else {
        ImGui::TextColored(ImVec4(0.988f, 0.647f, 0.647f, 1.0f), "Invalid JSON:");
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(0.988f, 0.647f, 0.647f, 0.92f), "%s", m_jsonErrorMsg.c_str());
        ImGui::PopTextWrapPos();
    }

    const float footerReserve = inPopup ? 38.0f : 4.0f;
    const ImVec2 childSize(ImGui::GetContentRegionAvail().x,
                           std::max(140.0f, ImGui::GetContentRegionAvail().y - footerReserve));
    if (ImGui::BeginChild(inPopup ? "##RawJsonScrollPopup" : "##RawJsonScrollDocked",
                          childSize, false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGui::SetWindowFontScale(m_jsonFontScale);
        if (runtime.monoFont) ImGui::PushFont(runtime.monoFont);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.031f, 0.047f, 0.078f, 0.96f));
        const ImGuiInputTextFlags edFlags = ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_AllowTabInput;
        if (ImGui::InputTextMultiline(inPopup ? "##RawJsonEditorPopup" : "##RawJsonEditorDocked",
                                      m_jsonEditorText.data(), m_jsonEditorText.capacity() + 1,
                                      ImVec2(-1.0f, -1.0f), edFlags, stdStringInputCallback, &m_jsonEditorText)) {
            m_jsonDirty = true;
            validateJsonEditorBuffer();
        }
        const ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsItemHovered() && io.KeyCtrl && io.MouseWheel != 0.0f) {
            m_jsonFontScale = std::clamp(m_jsonFontScale + io.MouseWheel * 0.12f, 0.85f, 2.20f);
        }
        ImGui::PopStyleColor();
        if (runtime.monoFont) ImGui::PopFont();
        ImGui::SetWindowFontScale(1.0f);
    }
    ImGui::EndChild();

    const ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false) && m_jsonValid && !m_jsonLoadedRelPath.empty()) {
        std::string err;
        if (saveAndApplyRawJson(cfg, character, postProcess, vfxLayers, runtime, err)) {
            setStatus("Saved & applied!");
        } else {
            setStatus("Err: " + err, true);
        }
    }
}

void DevToolsPanel::drawJsonEditorTab(CharacterConfig& cfg, SpineCharacter& character,
                                      PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                                      const DevToolsRuntimeState& runtime) {
    if (m_jsonPopoutOpen) {
        ImGui::Spacing();
        ImGui::TextWrapped("JSON Editor sedang terbuka di jendela Pop-out agar lebih luas dan nyaman diedit.");
        ImGui::Spacing();
        pushGlassBtnStyle(true);
        if (ImGui::Button("Dock Back to Drawer", ImVec2(-1.0f, 32.0f))) {
            m_jsonPopoutOpen = false;
        }
        popGlassBtnStyle();
        return;
    }
    drawJsonEditorBody(cfg, character, postProcess, vfxLayers, runtime, false);
}

void DevToolsPanel::drawJsonPopoutWindow(CharacterConfig& cfg, SpineCharacter& character,
                                         PostProcessD3D11& postProcess, VfxLayersD3D11& vfxLayers,
                                         const DevToolsRuntimeState& runtime) {
    const ImGuiIO& io = ImGui::GetIO();
    const float w = std::min(920.0f, std::max(540.0f, io.DisplaySize.x * 0.72f));
    const float h = std::min(680.0f, std::max(420.0f, io.DisplaySize.y * 0.78f));
    ImGui::SetNextWindowSize(ImVec2(w, h), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - w) * 0.5f, (io.DisplaySize.y - h) * 0.5f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 340.0f), ImVec2(io.DisplaySize.x * 0.96f, io.DisplaySize.y * 0.94f));

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.082f, 0.133f, 0.98f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
    const std::string title = m_jsonLoadedRelPath.empty()
                                  ? "Raw JSON Editor — Pop-out###RawJsonPopout"
                                  : ("Raw JSON Editor — " + m_jsonLoadedRelPath + (m_jsonDirty ? " *" : "") + "###RawJsonPopout");
    if (ImGui::Begin(title.c_str(), &m_jsonPopoutOpen, ImGuiWindowFlags_NoCollapse)) {
        drawJsonEditorBody(cfg, character, postProcess, vfxLayers, runtime, true);

        ImGui::Spacing();
        const float btnW = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
        pushGlassBtnStyle(false);
        ImGui::BeginDisabled(m_jsonLoadedRelPath.empty());
        if (ImGui::Button("Reload", ImVec2(btnW, 28.0f))) {
            loadSelectedJsonFile(cfg);
            setStatus("Reloaded JSON");
        }
        ImGui::EndDisabled();
        popGlassBtnStyle();
        ImGui::SameLine();
        pushGlassBtnStyle(true);
        ImGui::BeginDisabled(!m_jsonValid || m_jsonLoadedRelPath.empty());
        if (ImGui::Button("Save & Apply (Ctrl+S)", ImVec2(-1.0f, 28.0f))) {
            std::string err;
            if (saveAndApplyRawJson(cfg, character, postProcess, vfxLayers, runtime, err)) {
                setStatus("Saved & applied!");
            } else {
                setStatus("Err: " + err, true);
            }
        }
        ImGui::EndDisabled();
        popGlassBtnStyle();
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

} // namespace ba
