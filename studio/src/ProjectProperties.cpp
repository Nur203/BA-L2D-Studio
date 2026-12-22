#include "ProjectProperties.h"
#include "LibraryScanner.h"
#include "platform/StudioPlatform.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::string Trim(std::string s) {
  auto notSpace = [](unsigned char c) { return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
  s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
  return s;
}

bool ReadJsonObject(const fs::path& path, json& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  try {
    out = json::parse(f);
    return out.is_object();
  } catch (...) {
    return false;
  }
}

bool LoadSettingsRoot(const std::wstring& pathOverride, json& root) {
  const std::wstring pathStr = pathOverride.empty() ? GetSettingsPath() : pathOverride;
  if (pathStr.empty()) {
    root = json::object();
    return false;
  }
  if (!ReadJsonObject(pathStr, root)) {
    root = json::object();
  }
  return true;
}

}  // namespace

std::wstring GetSettingsPath() {
  const fs::path dir = studio::platform::GetUserConfigDir();
  if (dir.empty()) return {};
  return (dir / L"settings.json").wstring();
}

std::string MakeCharacterKey(const fs::path& charDir) {
  std::error_code ec;
  const fs::path norm = charDir.lexically_normal();
  const std::wstring key = ToLowerWide(norm.wstring());
  return WideToUtf8(key);
}

json LoadCharacterPropertyOverrides(const std::string& charKey, const std::wstring& pathOverride) {
  json root;
  LoadSettingsRoot(pathOverride, root);
  if (root.contains(charKey) && root[charKey].is_object()) {
    return root[charKey];
  }
  return json::object();
}

bool SaveCharacterPropertyOverrides(const std::string& charKey,
                                    const json& overrides,
                                    const std::wstring& pathOverride) {
  const std::wstring pathStr = pathOverride.empty() ? GetSettingsPath() : pathOverride;
  if (pathStr.empty() || charKey.empty() || !overrides.is_object()) return false;

  json root;
  LoadSettingsRoot(pathOverride, root);
  if (!root.is_object()) root = json::object();
  root[charKey] = overrides;
  return studio::platform::AtomicWriteFile(pathStr, root.dump(2) + "\n");
}

bool ResetCharacterPropertyOverrides(const std::string& charKey, const std::wstring& pathOverride) {
  const std::wstring pathStr = pathOverride.empty() ? GetSettingsPath() : pathOverride;
  if (pathStr.empty() || charKey.empty()) return false;

  json root;
  LoadSettingsRoot(pathOverride, root);
  if (!root.is_object()) root = json::object();
  root.erase(charKey);
  return studio::platform::AtomicWriteFile(pathStr, root.dump(2) + "\n");
}

std::vector<ProjectProperty> LoadProjectProperties(const fs::path& charDir,
                                                   const fs::path& templateDir,
                                                   const std::wstring& settingsPathOverride) {
  auto readPropsMap = [](const fs::path& dir) -> json {
    if (dir.empty()) return json::object();
    json proj;
    if (ReadJsonObject(dir / L"project.json", proj) &&
        proj.contains("general") && proj["general"].is_object() &&
        proj["general"].contains("properties") && proj["general"]["properties"].is_object()) {
      return proj["general"]["properties"];
    }
    return json::object();
  };

  json map = readPropsMap(charDir);
  const json tplMap = readPropsMap(templateDir);
  for (auto it = tplMap.begin(); it != tplMap.end(); ++it) {
    if (!map.contains(it.key())) map[it.key()] = it.value();
  }
  if (map.empty()) return {};

  const json overrides = charDir.empty()
                             ? json::object()
                             : LoadCharacterPropertyOverrides(MakeCharacterKey(charDir), settingsPathOverride);

  std::vector<ProjectProperty> props;
  for (auto it = map.begin(); it != map.end(); ++it) {
    if (it.key() == "schemecolor" || !it.value().is_object()) continue;
    const json& obj = it.value();

    ProjectProperty p;
    p.key = it.key();
    p.type = obj.value("type", "text");
    p.text = obj.value("text", p.key);
    p.condition = obj.value("condition", "");
    p.order = obj.value("order", 0);
    p.index = obj.value("index", 0);
    if (obj.contains("min") && obj["min"].is_number()) p.minVal = obj["min"].get<double>();
    if (obj.contains("max") && obj["max"].is_number()) p.maxVal = obj["max"].get<double>();
    if (obj.contains("step") && obj["step"].is_number()) {
      const double s = obj["step"].get<double>();
      if (s > 0.0) p.step = s;
    }
    if (obj.contains("value")) p.defaultValue = obj["value"];
    else if (p.type == "bool") p.defaultValue = false;
    else if (p.type == "slider") p.defaultValue = p.minVal;
    else if (p.type == "color") p.defaultValue = "1 1 1";

    p.currentValue = overrides.contains(p.key) ? overrides[p.key] : p.defaultValue;
    props.push_back(std::move(p));
  }

  std::sort(props.begin(), props.end(), [](const ProjectProperty& a, const ProjectProperty& b) {
    if (a.order != b.order) return a.order < b.order;
    if (a.index != b.index) return a.index < b.index;
    return a.key < b.key;
  });

  return props;
}

bool EvaluateCondition(const std::string& condition, const std::vector<ProjectProperty>& props) {
  const std::string c = Trim(condition);
  if (c.empty()) return true;

  const size_t eq = c.find("==");
  if (eq == std::string::npos) return true;

  std::string lhs = Trim(c.substr(0, eq));
  std::string rhs = Trim(c.substr(eq + 2));

  constexpr std::string_view suffix = ".value";
  if (lhs.size() <= suffix.size() || lhs.substr(lhs.size() - suffix.size()) != suffix) return true;
  const std::string propKey = lhs.substr(0, lhs.size() - suffix.size());

  bool expected = false;
  if (rhs == "true") expected = true;
  else if (rhs == "false") expected = false;
  else return true;

  for (const auto& p : props) {
    if (p.key == propKey) {
      return p.currentValue.is_boolean() ? (p.currentValue.get<bool>() == expected) : false;
    }
  }
  return false;
}

json BuildWePropertiesPayload(const std::vector<ProjectProperty>& props) {
  json out = json::object();
  for (const auto& p : props) {
    if (p.type == "text") continue;
    out[p.key] = {{"value", p.currentValue}};
  }
  return out;
}

unsigned long WeColorToColorRef(const std::string& weColor) {
  std::istringstream iss(weColor);
  double r = 1.0, g = 1.0, b = 1.0;
  if (!(iss >> r >> g >> b)) return 0x00FFFFFFul;
  auto toByte = [](double v) -> uint8_t {
    return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(v * 255.0)), 0, 255));
  };
  return static_cast<unsigned long>(toByte(r)) |
         (static_cast<unsigned long>(toByte(g)) << 8) |
         (static_cast<unsigned long>(toByte(b)) << 16);
}

std::string ColorRefToWeColor(unsigned long colorRef) {
  const double r = static_cast<double>(colorRef & 0xFFul) / 255.0;
  const double g = static_cast<double>((colorRef >> 8) & 0xFFul) / 255.0;
  const double b = static_cast<double>((colorRef >> 16) & 0xFFul) / 255.0;
  char buf[64]{};
  std::snprintf(buf, sizeof(buf), "%.3f %.3f %.3f", r, g, b);
  return buf;
}
