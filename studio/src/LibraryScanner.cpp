#include "LibraryScanner.h"
#include "platform/StudioPlatform.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <unordered_set>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

std::wstring Utf8ToWide(const std::string& utf8) {
  return studio::platform::Utf8ToWide(utf8);
}

std::string WideToUtf8(const std::wstring& wide) {
  return studio::platform::WideToUtf8(wide);
}

std::wstring ToLowerWide(const std::wstring& s) {
  return studio::platform::ToLowerWide(s);
}

static bool ReadJsonFile(const fs::path& path, json& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  try {
    out = json::parse(f);
    return out.is_object();
  } catch (...) {
    return false;
  }
}

static std::wstring JsonToWide(const json& v) {
  if (v.is_string()) return Utf8ToWide(v.get<std::string>());
  if (v.is_number_integer()) return Utf8ToWide(std::to_string(v.get<int64_t>()));
  if (v.is_number_unsigned()) return Utf8ToWide(std::to_string(v.get<uint64_t>()));
  return {};
}

std::wstring GetExecutableDir() {
  return studio::platform::GetExecutableDir();
}

DefaultEnginePaths ResolveDefaultEnginePaths(const std::wstring& exeDirOverride) {
  DefaultEnginePaths out;
  const std::wstring baseStr = exeDirOverride.empty() ? GetExecutableDir() : exeDirOverride;
  if (baseStr.empty()) return out;

  const fs::path baseDir(baseStr);
  const std::vector<fs::path> roots = {
      (baseDir / L"engine").lexically_normal(),
      (baseDir / L".." / L".." / L"engine").lexically_normal(),
  };

  auto findDir = [&](const wchar_t* subDir) -> std::wstring {
    std::error_code ec;
    for (const auto& root : roots) {
      const fs::path candidate = (root / subDir).lexically_normal();
      if (fs::is_directory(candidate, ec) && !ec) {
        return candidate.wstring();
      }
      ec.clear();
    }
    return {};
  };

  out.engineDistDir = findDir(L"dist-studio");
  out.engineProdDir = findDir(L"dist");
  out.engineHybridDir = findDir(L"dist-hybrid");
  out.templateDir = findDir(L"templates");
  if (out.templateDir.empty()) {
    std::error_code ec;
    for (const auto& root : roots) {
      const fs::path pub = (root / L"public").lexically_normal();
      if (fs::is_regular_file(pub / L"project.json", ec) && !ec) {
        out.templateDir = pub.wstring();
        break;
      }
      ec.clear();
    }
  }
  {
    std::error_code ec;
    const std::vector<fs::path> shittimRoots = {
        (baseDir / L"assets" / L"shittim").lexically_normal(),
        (baseDir / L".." / L".." / L"assets" / L"shittim").lexically_normal(),
    };
    for (const auto& cand : shittimRoots) {
      if (fs::is_directory(cand, ec) && !ec) {
        out.shittimAssetsDir = cand.wstring();
        break;
      }
      ec.clear();
    }
  }
  return out;
}

std::wstring ResolveNativePlayerExe(const std::wstring& exeDirOverride,
                                    const std::wstring& devPlayerOverride) {
  std::error_code ec;
  const std::wstring baseStr = exeDirOverride.empty() ? GetExecutableDir() : exeDirOverride;
  if (!baseStr.empty()) {
    const fs::path portable = (fs::path(baseStr) / L"player" / L"ba_l2d_windows.exe").lexically_normal();
    if (fs::is_regular_file(portable, ec) && !ec) {
      return portable.wstring();
    }
    ec.clear();
    const fs::path monorepoPlayer =
        (fs::path(baseStr) / L".." / L".." / L".." / L"player" / L"build" / L"release" / L"Release" / L"ba_l2d_windows.exe").lexically_normal();
    if (fs::is_regular_file(monorepoPlayer, ec) && !ec) {
      return monorepoPlayer.wstring();
    }
    ec.clear();
  }
  if (!devPlayerOverride.empty()) {
    const fs::path devCandidate = fs::path(devPlayerOverride).lexically_normal();
    if (fs::is_regular_file(devCandidate, ec) && !ec) {
      return devCandidate.wstring();
    }
  }
  return {};
}

bool IsAllowedUiPrefKey(const std::string& key) {
  static constexpr const char* kAllowed[] = {
      "shittim_theme",
      "shittim_bgm_enabled",
      "shittim_bgm_track",
      "shittim_bgm_vol",
      "ba_grid_dens",
      "shittim_panel_width",
      "shittim_live_classroom",
      "shittim_clean_ui",
      "shittim_show_subtitles",
      "shittim_subtitle_style",
      "shittim_wallpaper_sub_mode",
      "shittim_click_fx",
  };
  for (const char* k : kAllowed) {
    if (key == k) return true;
  }
  return false;
}

std::wstring GetConfigPath() {
  const fs::path dir = studio::platform::GetUserConfigDir();
  if (dir.empty()) return {};
  return (dir / L"config.json").wstring();
}

std::wstring GetDefaultLobbiesDir() {
  const fs::path dir = studio::platform::GetUserLocalDataDir();
  if (dir.empty()) return {};
  return (dir / L"lobbies").lexically_normal().wstring();
}

StudioConfig LoadConfig(const std::wstring& pathOverride, const std::wstring& exeDirOverride) {
  StudioConfig cfg;

  const DefaultEnginePaths local = ResolveDefaultEnginePaths(exeDirOverride);
  cfg.engineDistDir = local.engineDistDir;
  cfg.engineProdDir = local.engineProdDir;
  cfg.engineHybridDir = local.engineHybridDir;
  cfg.templateDir = local.templateDir;
  cfg.shittimAssetsDir = local.shittimAssetsDir;

  const std::wstring pathStr = pathOverride.empty() ? GetConfigPath() : pathOverride;
  json j;
  if (!pathStr.empty() && ReadJsonFile(pathStr, j)) {
    auto readStr = [&](const char* key, std::wstring& dst) {
      if (j.contains(key) && j[key].is_string()) {
        const auto v = Utf8ToWide(j[key].get<std::string>());
        if (!v.empty()) dst = v;
      }
    };
    auto readFallbackStr = [&](const char* key, std::wstring& dst) {
      if (!dst.empty()) return;
      readStr(key, dst);
    };

    readFallbackStr("engineDistDir", cfg.engineDistDir);
    readFallbackStr("engineProdDir", cfg.engineProdDir);
    readFallbackStr("engineHybridDir", cfg.engineHybridDir);
    readFallbackStr("templateDir", cfg.templateDir);
    readFallbackStr("shittimAssetsDir", cfg.shittimAssetsDir);
    if (j.contains("weMyProjectsDir") && j["weMyProjectsDir"].is_string()) {
      cfg.weMyProjectsDir = Utf8ToWide(j["weMyProjectsDir"].get<std::string>());
    }
    if (j.contains("weWorkshopDir") && j["weWorkshopDir"].is_string()) {
      cfg.weWorkshopDir = Utf8ToWide(j["weWorkshopDir"].get<std::string>());
    }
    if (j.contains("lastCharacterDir") && j["lastCharacterDir"].is_string()) {
      cfg.lastCharacterDir = Utf8ToWide(j["lastCharacterDir"].get<std::string>());
    }
    if (j.contains("lastWallpaperDir") && j["lastWallpaperDir"].is_string()) {
      cfg.lastWallpaperDir = Utf8ToWide(j["lastWallpaperDir"].get<std::string>());
    }
    if (j.contains("wallpaperFps") && j["wallpaperFps"].is_number_integer()) {
      cfg.wallpaperFps = j["wallpaperFps"].get<int>();
    }
    auto readCappedFps = [&](const char* key, int& dst) {
      if (j.contains(key) && j[key].is_number_integer()) {
        const int v = j[key].get<int>();
        if (v == 0 || v == 30 || v == 60) dst = v;
      }
    };
    readCappedFps("devtoolsFps", cfg.devtoolsFps);
    readCappedFps("classroomFps", cfg.classroomFps);
    if (j.contains("wallpaperMuted") && j["wallpaperMuted"].is_boolean()) {
      cfg.wallpaperMuted = j["wallpaperMuted"].get<bool>();
    }
    if (j.contains("startFullscreen") && j["startFullscreen"].is_boolean()) {
      cfg.startFullscreen = j["startFullscreen"].get<bool>();
    }
    if (j.contains("startupAction") && j["startupAction"].is_string()) {
      const std::string sa = j["startupAction"].get<std::string>();
      if (sa == "wallpaper" || sa == "shittim" || sa == "both") {
        cfg.startupAction = sa;
      }
    }
    if (j.contains("gpuPreference") && j["gpuPreference"].is_string()) {
      const std::string pref = j["gpuPreference"].get<std::string>();
      cfg.gpuPreference = (pref == "dgpu") ? "dgpu" : "igpu";
    }
    if (j.contains("uiTheme") && j["uiTheme"].is_string()) {
      const std::string th = j["uiTheme"].get<std::string>();
      cfg.uiTheme = (th == "plana") ? "plana" : "arona";
    }
    auto readPlayback = [&](const char* key, std::string& dst, bool allowMute, bool allowStop) {
      if (j.contains(key) && j[key].is_string()) {
        const std::string v = j[key].get<std::string>();
        if (v == "keep_running" || v == "pause" || (allowMute && v == "mute") || (allowStop && v == "stop")) {
          dst = v;
        }
      }
    };
    readPlayback("playbackOtherFocused", cfg.playbackOtherFocused, true, false);
    readPlayback("playbackOtherMaximized", cfg.playbackOtherMaximized, true, true);
    readPlayback("playbackOtherFullscreen", cfg.playbackOtherFullscreen, true, true);
    readPlayback("playbackOtherPlayingAudio", cfg.playbackOtherPlayingAudio, true, false);
    readPlayback("playbackDisplayAsleep", cfg.playbackDisplayAsleep, false, true);
    readPlayback("playbackOnBattery", cfg.playbackOnBattery, false, true);
    if (j.contains("autoCheckUpdates") && j["autoCheckUpdates"].is_boolean()) {
      cfg.autoCheckUpdates = j["autoCheckUpdates"].get<bool>();
    }
    readStr("baadDir", cfg.baadDir);
    readStr("assetStudioCliPath", cfg.assetStudioCliPath);
    if (j.contains("extraFolders") && j["extraFolders"].is_array()) {
      for (const auto& item : j["extraFolders"]) {
        if (item.is_string()) {
          const auto v = Utf8ToWide(item.get<std::string>());
          if (!v.empty()) cfg.extraFolders.push_back(v);
        }
      }
    }
    if (j.contains("uiPrefs") && j["uiPrefs"].is_object()) {
      for (const auto& [k, v] : j["uiPrefs"].items()) {
        if (IsAllowedUiPrefKey(k) && v.is_string()) {
          const std::string val = v.get<std::string>();
          if (val.size() <= 128) cfg.uiPrefs[k] = val;
        }
      }
    }
  }

  // Auto-detect BAAD & AssetStudio CLI on first run if not yet configured
  if (cfg.baadDir.empty() || cfg.assetStudioCliPath.empty()) {
    std::error_code ec;
    const fs::path home = studio::platform::GetUserHomeDir();
    const fs::path exeDir = exeDirOverride.empty() ? fs::path(GetExecutableDir()) : fs::path(exeDirOverride);
#ifdef _WIN32
    constexpr wchar_t kBaadExe[] = L"baad.exe";
    constexpr wchar_t kCliExe[] = L"AssetStudio.CLI.exe";
#else
    constexpr wchar_t kBaadExe[] = L"baad";
    constexpr wchar_t kCliExe[] = L"AssetStudio.CLI";
#endif

    const fs::path configDir = studio::platform::GetUserConfigDir();

    if (cfg.baadDir.empty()) {
      const std::vector<fs::path> baadCandidates = {
          configDir.empty() ? fs::path() : (configDir / L"tools" / L"BAAD"),
          exeDir / L"tools" / L"BAAD",
          home.empty() ? fs::path() : (home / L"Downloads" / L"BAAD"),
      };
      for (const auto& cand : baadCandidates) {
        if (!cand.empty() && fs::is_regular_file(cand / kBaadExe, ec)) {
          cfg.baadDir = cand.wstring();
          break;
        }
        ec.clear();
      }
    }
    if (cfg.assetStudioCliPath.empty()) {
      const std::vector<fs::path> cliCandidates = {
          configDir.empty() ? fs::path() : (configDir / L"tools" / L"AssetStudioCLI" / kCliExe),
          exeDir / L"tools" / L"AssetStudioCLI" / kCliExe,
          home.empty() ? fs::path() : (home / L"Downloads" / L"BAAD" / L"AssetStudio" / kCliExe),
          home.empty() ? fs::path() : (home / L"Downloads" / L"AssetStudioCLI" / kCliExe),
      };
      for (const auto& cand : cliCandidates) {
        if (!cand.empty() && fs::is_regular_file(cand, ec)) {
          cfg.assetStudioCliPath = cand.wstring();
          break;
        }
        ec.clear();
      }
    }
  }

  // Plug-and-play default lobbies folder for users without Wallpaper Engine
  if (cfg.weMyProjectsDir.empty()) {
    const std::wstring defLobbies = GetDefaultLobbiesDir();
    if (!defLobbies.empty()) {
      std::error_code ec;
      fs::create_directories(fs::path(defLobbies), ec);
      cfg.weMyProjectsDir = defLobbies;
    }
  }
  return cfg;
}

bool SaveConfig(const StudioConfig& cfg, const std::wstring& pathOverride) {
  const std::wstring pathStr = pathOverride.empty() ? GetConfigPath() : pathOverride;
  if (pathStr.empty()) return false;

  fs::path p(pathStr);
  json extra = json::array();
  for (const auto& folder : cfg.extraFolders) extra.push_back(WideToUtf8(folder));

  json j = {
      {"engineDistDir", WideToUtf8(cfg.engineDistDir)},
      {"engineProdDir", WideToUtf8(cfg.engineProdDir)},
      {"engineHybridDir", WideToUtf8(cfg.engineHybridDir)},
      {"templateDir", WideToUtf8(cfg.templateDir)},
      {"shittimAssetsDir", WideToUtf8(cfg.shittimAssetsDir)},
      {"weMyProjectsDir", WideToUtf8(cfg.weMyProjectsDir)},
      {"weWorkshopDir", WideToUtf8(cfg.weWorkshopDir)},
      {"extraFolders", extra},
      {"lastCharacterDir", WideToUtf8(cfg.lastCharacterDir)},
      {"lastWallpaperDir", WideToUtf8(cfg.lastWallpaperDir)},
      {"wallpaperFps", cfg.wallpaperFps},
      {"devtoolsFps", cfg.devtoolsFps},
      {"classroomFps", cfg.classroomFps},
      {"wallpaperMuted", cfg.wallpaperMuted},
      {"startFullscreen", cfg.startFullscreen},
      {"startupAction", cfg.startupAction},
      {"gpuPreference", cfg.gpuPreference},
      {"uiTheme", cfg.uiTheme},
      {"playbackOtherFocused", cfg.playbackOtherFocused},
      {"playbackOtherMaximized", cfg.playbackOtherMaximized},
      {"playbackOtherFullscreen", cfg.playbackOtherFullscreen},
      {"playbackOtherPlayingAudio", cfg.playbackOtherPlayingAudio},
      {"playbackDisplayAsleep", cfg.playbackDisplayAsleep},
      {"playbackOnBattery", cfg.playbackOnBattery},
      {"autoCheckUpdates", cfg.autoCheckUpdates},
      {"baadDir", WideToUtf8(cfg.baadDir)},
      {"assetStudioCliPath", WideToUtf8(cfg.assetStudioCliPath)},
      {"uiPrefs", cfg.uiPrefs},
  };

  return studio::platform::AtomicWriteFile(p, j.dump(2) + "\n");
}

bool IsLaunchOnStartupEnabled() {
  return studio::platform::IsLaunchOnStartupEnabled();
}

bool SetLaunchOnStartup(bool enabled) {
  return studio::platform::SetLaunchOnStartup(enabled);
}

bool IsHighPriorityStartupEnabled() {
  return studio::platform::IsHighPriorityStartupEnabled();
}

bool SetHighPriorityStartup(bool enabled, std::string* errorOut) {
  return studio::platform::SetHighPriorityStartup(enabled, errorOut);
}

static bool HasValidCharacterInfo(const json& info) {
  if (!info.is_object()) return false;
  auto hasNonEmptyId = [](const json& obj) {
    if (!obj.is_object()) return false;
    for (const char* key : {"sid", "resourceId"}) {
      if (obj.contains(key) && !JsonToWide(obj[key]).empty()) return true;
    }
    return false;
  };
  if (info.contains("default") && hasNonEmptyId(info["default"])) return true;
  if (hasNonEmptyId(info)) return true;
  return false;
}

static bool IsCharacterDir(const fs::path& dir, json* outInfo = nullptr) {
  std::error_code ec;
  const fs::path infoPath = dir / L"info.json";
  if (!fs::is_regular_file(infoPath, ec) || ec) return false;

  json info;
  if (!ReadJsonFile(infoPath, info) || !HasValidCharacterInfo(info)) return false;

  bool hasSkel = false;
  bool hasAtlas = false;
  for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
    if (ec) break;
    if (!entry.is_regular_file(ec)) continue;
    const std::wstring ext = ToLowerWide(entry.path().extension().wstring());
    if (ext == L".skel") hasSkel = true;
    else if (ext == L".atlas") hasAtlas = true;
    if (hasSkel && hasAtlas) break;
  }
  if (!hasSkel || !hasAtlas) return false;

  if (outInfo) *outInfo = std::move(info);
  return true;
}

std::vector<CharacterEntry> ScanLibrary(const std::vector<std::wstring>& roots) {
  std::vector<CharacterEntry> results;
  std::unordered_set<std::wstring> seen;

  for (const auto& root : roots) {
    if (root.empty()) continue;
    std::error_code ec;
    fs::path rootPath(root);
    if (!fs::is_directory(rootPath, ec)) continue;

    for (const auto& entry : fs::directory_iterator(rootPath, fs::directory_options::skip_permission_denied, ec)) {
      if (ec) break;
      if (!entry.is_directory(ec)) continue;

      const fs::path dir = entry.path().lexically_normal();
      const std::wstring key = ToLowerWide(dir.wstring());
      if (seen.contains(key)) continue;
      json info;
      if (!IsCharacterDir(dir, &info)) continue;
      seen.insert(key);

      CharacterEntry ch;
      ch.folderName = dir.filename().wstring();
      ch.fullPath = dir.wstring();
      ch.title = ch.folderName;

      json proj;
      if (ReadJsonFile(dir / L"project.json", proj)) {
        if (proj.contains("title")) {
          const auto t = JsonToWide(proj["title"]);
          if (!t.empty()) ch.title = t;
        }
        if (proj.contains("preview")) ch.preview = JsonToWide(proj["preview"]);
        if (proj.contains("workshopid")) ch.workshopId = JsonToWide(proj["workshopid"]);
      }

      if (info.contains("sid")) {
        ch.sid = JsonToWide(info["sid"]);
      } else if (info.contains("default") && info["default"].is_object() && info["default"].contains("sid")) {
        ch.sid = JsonToWide(info["default"]["sid"]);
      }

      results.push_back(std::move(ch));
    }
  }

  std::sort(results.begin(), results.end(), [](const CharacterEntry& a, const CharacterEntry& b) {
    const std::wstring ta = ToLowerWide(a.title);
    const std::wstring tb = ToLowerWide(b.title);
    if (ta != tb) return ta < tb;
    return ToLowerWide(a.folderName) < ToLowerWide(b.folderName);
  });

  return results;
}
