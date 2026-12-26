#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "LibraryScanner.h"

struct ExportOptions {
  std::filesystem::path sourceCharDir;
  std::filesystem::path weMyProjectsDir;
  std::filesystem::path engineProdDir;
  std::filesystem::path templateDir;
  std::wstring targetFolderName;
  std::string title;
  std::filesystem::path optionalPreviewFile;
  bool preserveWorkshopId = true;
  std::optional<std::string> subtitleDisplayMode;  // "bubble" | "memorial"
  std::optional<std::string> bubbleTail;           // "auto" | "left" | "right" | "none"
  std::optional<int> bubbleOffsetX;                // -600..600
  std::optional<int> bubbleOffsetY;                // -400..400
};

struct ExportResult {
  bool ok = false;
  std::filesystem::path targetDir;
  std::string error;
};

struct BatchUpdateResult {
  int updated = 0;
  int skipped = 0;
  std::vector<std::string> errors;
};

struct ImportResult {
  bool ok = false;
  std::filesystem::path targetDir;
  std::string error;
};

bool IsSafeFolderName(const std::wstring& name);

ExportResult exportToWallpaperEngine(const ExportOptions& opts);
BatchUpdateResult batchUpdateEngines(const std::vector<CharacterEntry>& entries,
                                       const std::filesystem::path& engineProdDir);
#include <functional>

struct ExtractBundleOptions {
  std::filesystem::path baadDir;
  std::filesystem::path assetStudioCliPath;
  std::filesystem::path nativePlayerExe;
  std::string charId;
  std::string bgmTrack;
  std::filesystem::path localBundleDir;
  std::string server = "japan";      // japan | global | china
  std::string platform = "windows";  // windows | android | ios
  std::string gamePreset = "Normal";
  std::filesystem::path targetDir;
  std::string title;
  std::filesystem::path engineProdDir;
  std::filesystem::path templateDir;
  std::filesystem::path presetDir;
  std::function<void(const std::string&)> onLog;
};

ImportResult importNewCharacter(const std::filesystem::path& rawSourceDir,
                                const std::filesystem::path& targetDir,
                                const std::string& title,
                                const std::filesystem::path& engineProdDir,
                                const std::filesystem::path& templateDir,
                                const std::filesystem::path& nativePlayerExe = {},
                                const std::function<void(const std::string&)>& onLog = {});

ImportResult extractBundleAndImport(const ExtractBundleOptions& opts);

struct DownloadToolsResult {
  bool ok = false;
  std::filesystem::path baadDir;
  std::filesystem::path assetStudioCliPath;
  std::string error;
};

DownloadToolsResult downloadImportTools(const std::filesystem::path& toolsRoot,
                                        const std::function<void(const std::string&)>& onLog = {});

inline constexpr const char* kStudioAppVersion = "0.1.1";
inline constexpr const char* kStudioGitHubRepo = "Nur203/Shittim-Chest-Studio";
inline constexpr const char* kStudioPresetsBranch = "main";

struct SyncPresetsResult {
  bool ok = false;
  int totalPresets = 0;
  int newPresets = 0;
  int updatedFiles = 0;
  std::string error;
};

SyncPresetsResult syncPresetsFromGitHub(const std::filesystem::path& presetsDir,
                                        const std::function<void(const std::string&)>& onLog = {});

struct CheckAppUpdateResult {
  bool ok = false;
  bool updateAvailable = false;
  std::string currentVersion;
  std::string latestVersion;
  std::string assetName;
  std::string assetUrl;
  std::string sha256Url;
  int64_t assetSize = 0;
  std::string htmlUrl;
  std::string notes;
  std::string error;
};

CheckAppUpdateResult checkAppUpdateFromGitHub();

struct StageAppUpdateResult {
  bool ok = false;
  std::filesystem::path updaterScriptPath;
  std::filesystem::path stagingDir;
  std::string error;
};

StageAppUpdateResult downloadAndStageAppUpdate(const std::string& assetUrl,
                                               const std::string& assetName,
                                               const std::filesystem::path& appDir,
                                               const std::function<void(const std::string&)>& onLog = {},
                                               const std::string& sha256Url = {});

bool launchStagedAppUpdate(const std::filesystem::path& updaterScriptPath,
                           const std::filesystem::path& stagingDir,
                           const std::filesystem::path& appDir,
                           uint32_t currentPid);
