#pragma once

#include <filesystem>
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
