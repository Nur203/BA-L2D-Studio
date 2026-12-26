#pragma once

#include <map>
#include <string>
#include <vector>

struct CharacterEntry {
  std::wstring folderName;
  std::wstring fullPath;
  std::wstring title;
  std::wstring preview;
  std::wstring workshopId;
  std::wstring sid;
  bool isBuiltInShittim = false;
  std::string shittimTheme;
};

inline std::string ShittimThemeFromPath(const std::wstring& p) {
  std::string lower;
  lower.reserve(p.size());
  for (wchar_t ch : p) {
    if (ch > 0x7F) return {};
    lower.push_back((ch >= L'A' && ch <= L'Z') ? static_cast<char>(ch - L'A' + L'a') : static_cast<char>(ch));
  }
  if (lower == "shittim://arona") return "arona";
  if (lower == "shittim://plana") return "plana";
  return {};
}

inline bool IsShittimWallpaperPath(const std::wstring& p) {
  return !ShittimThemeFromPath(p).empty();
}

struct StudioConfig {
  std::wstring engineDistDir;
  std::wstring engineProdDir;
  std::wstring engineHybridDir;
  std::wstring templateDir;
  std::wstring shittimAssetsDir;
  std::wstring weMyProjectsDir;
  std::wstring weWorkshopDir;
  std::vector<std::wstring> extraFolders;
  std::wstring lastCharacterDir;
  std::wstring lastWallpaperDir;
  int wallpaperFps = 30;
  int devtoolsFps = 0;   // 0 = Unlimited, 30, 60
  int classroomFps = 60; // 0 = Unlimited, 30, 60
  bool wallpaperMuted = false;
  bool startFullscreen = true;
  std::string startupAction = "both";  // "wallpaper", "shittim", "both"
  std::string gpuPreference = "igpu";  // "igpu" or "dgpu"
  std::string playbackOtherFocused = "pause";              // "keep_running", "mute", "pause"
  std::string playbackOtherMaximized = "pause";            // "keep_running", "mute", "pause", "stop"
  std::string playbackOtherFullscreen = "pause";           // "keep_running", "mute", "pause", "stop"
  std::string playbackOtherPlayingAudio = "keep_running";  // "keep_running", "mute", "pause"
  std::string playbackDisplayAsleep = "stop";              // "keep_running", "pause", "stop"
  std::string playbackOnBattery = "keep_running";          // "keep_running", "pause", "stop"
  bool autoCheckUpdates = true;
  std::string uiTheme = "arona";       // "arona" or "plana"
  std::wstring baadDir;
  std::wstring assetStudioCliPath;
  std::map<std::string, std::string> uiPrefs;
};

bool IsAllowedUiPrefKey(const std::string& key);

inline bool UseDiscreteGpuForStudio(const std::string& pref) {
  return pref == "dgpu";
}
inline bool UseDiscreteGpuForWallpaper(const std::string& pref) {
  return pref == "dgpu";
}

struct DefaultEnginePaths {
  std::wstring engineDistDir;
  std::wstring engineProdDir;
  std::wstring engineHybridDir;
  std::wstring templateDir;
  std::wstring shittimAssetsDir;
};

std::wstring Utf8ToWide(const std::string& utf8);
std::string WideToUtf8(const std::wstring& wide);
std::wstring ToLowerWide(const std::wstring& s);

std::wstring GetExecutableDir();
DefaultEnginePaths ResolveDefaultEnginePaths(const std::wstring& exeDirOverride = {});
std::wstring ResolveNativePlayerExe(const std::wstring& exeDirOverride = {},
                                    const std::wstring& devPlayerOverride = {});

std::wstring GetConfigPath();
std::wstring GetDefaultLobbiesDir();
StudioConfig LoadConfig(const std::wstring& pathOverride = {},
                        const std::wstring& exeDirOverride = {});
bool SaveConfig(const StudioConfig& cfg, const std::wstring& pathOverride = {});
bool IsLaunchOnStartupEnabled();
bool SetLaunchOnStartup(bool enabled);
bool IsHighPriorityStartupEnabled();
bool SetHighPriorityStartup(bool enabled, std::string* errorOut = nullptr);

std::vector<CharacterEntry> ScanLibrary(const std::vector<std::wstring>& roots);
