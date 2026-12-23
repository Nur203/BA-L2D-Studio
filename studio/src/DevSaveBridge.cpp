#include "DevSaveBridge.h"
#include "LibraryScanner.h"
#include "platform/StudioPlatform.h"

#include <array>
#include <cctype>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr size_t kMaxBodyBytes = 5 * 1024 * 1024;
constexpr std::string_view kPngDataPrefix = "data:image/png;base64,";
constexpr std::array<uint8_t, 8> kPngSignature = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};

const std::unordered_set<std::string> kJsonAllowlist = {
    "info.json",
    "subtitles.json",
    "playRule.json",
    "project.json",
    "bokeh.json",
    "glitter.json",
    "effects/postprocess.json",
    "effects/ChromaticAberration.json",
    "effects/ColorAdjustments.json",
    "effects/DepthOfField.json",
    "effects/LiftGammaGain.json",
    "effects/PaniniProjection.json",
};

std::string Trim(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
  return std::string(s);
}

bool IsAllowedMaskPng(std::string_view rel) {
  constexpr std::string_view prefix = "masks/";
  constexpr std::string_view suffix = ".png";
  if (!rel.starts_with(prefix) || !rel.ends_with(suffix)) return false;
  if (rel.size() <= prefix.size() + suffix.size()) return false;
  const auto stem = rel.substr(prefix.size(), rel.size() - prefix.size() - suffix.size());
  for (unsigned char c : stem) {
    if (!std::isalnum(c) && c != '_' && c != '-') return false;
  }
  return true;
}

int Base64Val(unsigned char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

bool Base64Decode(std::string_view in, std::vector<uint8_t>& out) {
  out.clear();
  out.reserve((in.size() * 3) / 4);
  int val = 0;
  int bits = -8;
  for (unsigned char c : in) {
    if (std::isspace(c)) continue;
    if (c == '=') break;
    const int d = Base64Val(c);
    if (d < 0) return false;
    val = (val << 6) + d;
    bits += 6;
    if (bits >= 0) {
      out.push_back(static_cast<uint8_t>((val >> bits) & 0xFF));
      bits -= 8;
      if (out.size() > kMaxBodyBytes) return false;
    }
  }
  return true;
}

bool IsStrictlyInside(const fs::path& base, const fs::path& target) {
  std::error_code ec;
  const fs::path canonBase = fs::weakly_canonical(base, ec);
  const fs::path normBase = ec ? base.lexically_normal() : canonBase;
  ec.clear();
  const fs::path canonTarget = fs::weakly_canonical(target, ec);
  const fs::path normTarget = ec ? target.lexically_normal() : canonTarget;
  auto normalize = [](std::wstring s) {
    for (auto& ch : s) {
      if (ch == L'\\') ch = L'/';
    }
    return ToLowerWide(s);
  };
  std::wstring b = normalize(normBase.wstring());
  std::wstring t = normalize(normTarget.wstring());
  if (!b.empty() && b.back() != L'/') b.push_back(L'/');
  return t.size() > b.size() && t.starts_with(b);
}

bool AtomicWriteFile(const fs::path& target, const uint8_t* data, size_t size, std::string& error) {
  return studio::platform::AtomicWriteFile(target, data, size, &error);
}

}  // namespace

SaveResult HandleDevSave(const fs::path& activeCharDir, const json& payload) {
  std::error_code ec;
  if (activeCharDir.empty() || !fs::is_directory(activeCharDir, ec)) {
    return {false, "", "No active character directory"};
  }
  if (!payload.is_object() || !payload.contains("path") || !payload["path"].is_string()) {
    return {false, "", "Missing path"};
  }

  const std::string relPath = Trim(payload["path"].get<std::string>());
  const bool isJson = kJsonAllowlist.contains(relPath);
  const bool isPng = IsAllowedMaskPng(relPath);
  if (relPath.empty() || relPath.front() == '/' || relPath.find('\\') != std::string::npos ||
      relPath.find("..") != std::string::npos || (!isJson && !isPng)) {
    return {false, relPath, "Disallowed path: " + relPath};
  }

  const fs::path target = (activeCharDir / fs::path(Utf8ToWide(relPath))).lexically_normal();
  if (!IsStrictlyInside(activeCharDir, target)) {
    return {false, relPath, "Path escapes active character folder"};
  }

  std::string err;
  if (isJson) {
    if (!payload.contains("content")) {
      return {false, relPath, "Missing JSON content"};
    }
    nlohmann::ordered_json parsed;
    try {
      const auto& c = payload["content"];
      if (c.is_string()) {
        parsed = nlohmann::ordered_json::parse(c.get<std::string>());
      } else {
        parsed = nlohmann::ordered_json::parse(c.dump());
      }
    } catch (...) {
      return {false, relPath, "Invalid JSON content"};
    }
    if (!parsed.is_object()) {
      return {false, relPath, "Invalid JSON object"};
    }
    const std::string out = parsed.dump(2) + "\n";
    if (out.size() > kMaxBodyBytes) {
      return {false, relPath, "Payload too large"};
    }
    if (!AtomicWriteFile(target, reinterpret_cast<const uint8_t*>(out.data()), out.size(), err)) {
      return {false, relPath, err};
    }
    return {true, relPath, ""};
  }

  if (!payload.contains("dataUrl") || !payload["dataUrl"].is_string()) {
    return {false, relPath, "Missing PNG dataUrl"};
  }
  const std::string rawUrl = payload["dataUrl"].get<std::string>();
  if (!rawUrl.starts_with(kPngDataPrefix)) {
    return {false, relPath, "Invalid PNG dataUrl"};
  }

  std::vector<uint8_t> bytes;
  if (!Base64Decode(std::string_view(rawUrl).substr(kPngDataPrefix.size()), bytes)) {
    return {false, relPath, "Invalid base64 PNG data"};
  }
  if (bytes.size() < kPngSignature.size() ||
      !std::equal(kPngSignature.begin(), kPngSignature.end(), bytes.begin())) {
    return {false, relPath, "Corrupt PNG data"};
  }
  if (!AtomicWriteFile(target, bytes.data(), bytes.size(), err)) {
    return {false, relPath, err};
  }
  return {true, relPath, ""};
}
