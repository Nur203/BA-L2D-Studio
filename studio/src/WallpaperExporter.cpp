#include "WallpaperExporter.h"
#include "platform/StudioPlatform.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;
using json = nlohmann::ordered_json;

namespace {

bool SamePath(const fs::path& a, const fs::path& b) {
  std::error_code ec1, ec2;
  const fs::path ca = fs::weakly_canonical(a, ec1);
  const fs::path cb = fs::weakly_canonical(b, ec2);
  const std::wstring sa = ToLowerWide((ec1 ? a.lexically_normal() : ca).wstring());
  const std::wstring sb = ToLowerWide((ec2 ? b.lexically_normal() : cb).wstring());
  return sa == sb;
}

bool AtomicWriteString(const fs::path& target, const std::string& content, std::string& error) {
  return studio::platform::AtomicWriteFile(target, content, &error);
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

bool CopyDirRecursive(const fs::path& src, const fs::path& dst, std::string& error) {
  std::error_code ec;
  if (!fs::is_directory(src, ec)) return true;
  fs::create_directories(dst, ec);
  if (ec) {
    error = "Failed to create directory: " + WideToUtf8(dst.wstring());
    return false;
  }
  fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
  if (ec) {
    error = "Failed to copy " + WideToUtf8(src.wstring()) + ": " + ec.message();
    return false;
  }
  return true;
}

bool InstallProdEngine(const fs::path& engineProdDir, const fs::path& targetDir, std::string& error) {
  std::error_code ec;
  const fs::path srcIndex = engineProdDir / L"index.html";
  if (!fs::is_regular_file(srcIndex, ec)) {
    error = "Missing production engine index.html in: " + WideToUtf8(engineProdDir.wstring());
    return false;
  }

  fs::create_directories(targetDir, ec);
  if (ec) {
    error = "Failed to create target directory: " + WideToUtf8(targetDir.wstring());
    return false;
  }

  fs::copy_file(srcIndex, targetDir / L"index.html", fs::copy_options::overwrite_existing, ec);
  if (ec) {
    error = "Failed to copy index.html: " + ec.message();
    return false;
  }

  const fs::path srcAssets = engineProdDir / L"assets";
  if (!fs::is_directory(srcAssets, ec)) {
    error = "Missing engine assets directory: " + WideToUtf8(srcAssets.wstring());
    return false;
  }
  const fs::path dstAssets = targetDir / L"assets";
  const fs::path stagingAssets = targetDir / (L".assets_staging_" + studio::platform::MakeUniqueTempSuffix());
  if (!CopyDirRecursive(srcAssets, stagingAssets, error)) {
    fs::remove_all(stagingAssets, ec);
    return false;
  }
  if (fs::exists(dstAssets, ec)) {
    fs::remove_all(dstAssets, ec);
    if (ec) {
      fs::remove_all(stagingAssets, ec);
      error = "Failed to clear stale assets/: " + ec.message();
      return false;
    }
  }
  fs::rename(stagingAssets, dstAssets, ec);
  if (ec) {
    if (!CopyDirRecursive(stagingAssets, dstAssets, error)) {
      fs::remove_all(stagingAssets, ec);
      return false;
    }
    fs::remove_all(stagingAssets, ec);
  }
  if (!CopyDirRecursive(engineProdDir / L"css", targetDir / L"css", error)) return false;
  if (!CopyDirRecursive(engineProdDir / L"js", targetDir / L"js", error)) return false;
  return true;
}

bool CopyCharacterAssets(const fs::path& sourceCharDir, const fs::path& targetDir, std::string& error) {
  static const std::unordered_set<std::wstring> kCharFiles = {
      L"info.json", L"playrule.json", L"subtitles.json", L"bokeh.json", L"glitter.json",
  };
  static const std::unordered_set<std::wstring> kCharExts = {
      L".skel", L".atlas", L".png",
  };
  static const std::unordered_set<std::wstring> kCharDirs = {
      L"bgm", L"voice", L"effects", L"masks",
  };

  std::error_code ec;
  fs::create_directories(targetDir, ec);
  if (ec) {
    error = "Failed to create target directory";
    return false;
  }

  for (const auto& entry : fs::directory_iterator(sourceCharDir, fs::directory_options::skip_permission_denied, ec)) {
    if (ec) {
      error = "Failed to enumerate source directory: " + ec.message();
      return false;
    }
    const fs::path p = entry.path();
    const std::wstring nameLower = ToLowerWide(p.filename().wstring());

    if (entry.is_directory(ec)) {
      if (kCharDirs.contains(nameLower)) {
        if (!CopyDirRecursive(p, targetDir / p.filename(), error)) return false;
      }
      continue;
    }
    if (!entry.is_regular_file(ec)) continue;

    const std::wstring extLower = ToLowerWide(p.extension().wstring());
    const std::wstring stemLower = ToLowerWide(p.stem().wstring());
    if (kCharFiles.contains(nameLower) || kCharExts.contains(extLower) || stemLower == L"preview") {
      fs::copy_file(p, targetDir / p.filename(), fs::copy_options::overwrite_existing, ec);
      if (ec) {
        error = "Failed to copy " + WideToUtf8(p.filename().wstring()) + ": " + ec.message();
        return false;
      }
    }
  }
  return true;
}

std::string DetectSidFromSkel(const fs::path& dir) {
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
    if (ec) break;
    if (!entry.is_regular_file(ec)) continue;
    if (ToLowerWide(entry.path().extension().wstring()) != L".skel") continue;
    std::string stem = WideToUtf8(entry.path().stem().wstring());
    const size_t us = stem.find('_');
    if (us != std::string::npos && us > 0) return stem.substr(0, us);
    return stem;
  }
  return "";
}

}  // namespace

bool IsSafeFolderName(const std::wstring& name) {
  if (name.empty() || name == L"." || name == L"..") return false;
  if (name.back() == L'.' || name.back() == L' ') return false;
  for (wchar_t c : name) {
    if (c < 0x20 || c == L'/' || c == L'\\' || c == L':' || c == L'*' || c == L'?' ||
        c == L'"' || c == L'<' || c == L'>' || c == L'|') {
      return false;
    }
  }
  std::wstring stem = name;
  const size_t dot = stem.find(L'.');
  if (dot != std::wstring::npos) stem.resize(dot);
  const std::wstring low = ToLowerWide(stem);
  static const std::unordered_set<std::wstring> kReserved = {
      L"con", L"prn", L"aux", L"nul",
      L"com1", L"com2", L"com3", L"com4", L"com5", L"com6", L"com7", L"com8", L"com9",
      L"lpt1", L"lpt2", L"lpt3", L"lpt4", L"lpt5", L"lpt6", L"lpt7", L"lpt8", L"lpt9",
  };
  if (kReserved.contains(low)) return false;
  return true;
}

ExportResult exportToWallpaperEngine(const ExportOptions& opts) {
  std::error_code ec;
  if (IsShittimWallpaperPath(opts.sourceCharDir.wstring())) {
    return {false, {}, "Built-in Shittim Chest wallpapers cannot be exported"};
  }
  if (opts.sourceCharDir.empty() || !fs::is_directory(opts.sourceCharDir, ec)) {
    return {false, {}, "Source character directory does not exist"};
  }
  if (opts.weMyProjectsDir.empty()) {
    return {false, {}, "Wallpaper Engine myprojects directory is not configured"};
  }
  if (!IsSafeFolderName(opts.targetFolderName)) {
    return {false, {}, "Invalid target folder name"};
  }

  const fs::path targetDir = (opts.weMyProjectsDir / opts.targetFolderName).lexically_normal();
  std::string err;

  if (!InstallProdEngine(opts.engineProdDir, targetDir, err)) {
    return {false, targetDir, err};
  }

  const bool sameDir = SamePath(opts.sourceCharDir, targetDir);
  if (!sameDir && !CopyCharacterAssets(opts.sourceCharDir, targetDir, err)) {
    return {false, targetDir, err};
  }

  std::string previewFileName;
  if (!opts.optionalPreviewFile.empty() && fs::is_regular_file(opts.optionalPreviewFile, ec)) {
    const std::wstring ext = ToLowerWide(opts.optionalPreviewFile.extension().wstring());
    const std::wstring dstName = L"preview" + (ext.empty() ? L".jpg" : ext);
    const fs::path dstPreview = targetDir / dstName;
    if (!SamePath(opts.optionalPreviewFile, dstPreview)) {
      fs::copy_file(opts.optionalPreviewFile, dstPreview, fs::copy_options::overwrite_existing, ec);
      if (ec) {
        return {false, targetDir, "Failed to copy preview file: " + ec.message()};
      }
    }
    previewFileName = WideToUtf8(dstName);
  }

  json proj = json::object();
  if (!ReadJsonObject(targetDir / L"project.json", proj)) {
    if (sameDir || !ReadJsonObject(opts.sourceCharDir / L"project.json", proj)) {
      if (!opts.templateDir.empty()) {
        ReadJsonObject(opts.templateDir / L"project.json", proj);
      }
    }
  }
  if (!proj.is_object()) proj = json::object();

  if (!opts.templateDir.empty()) {
    json tplProj;
    const bool loadedTpl = ReadJsonObject(opts.templateDir / L"project.json", tplProj) ||
                           ReadJsonObject(opts.templateDir.parent_path() / L"project.template.json", tplProj);
    if (loadedTpl &&
        tplProj.contains("general") && tplProj["general"].is_object() &&
        tplProj["general"].contains("properties") && tplProj["general"]["properties"].is_object()) {
      if (!proj.contains("general") || !proj["general"].is_object()) proj["general"] = json::object();
      if (!proj["general"].contains("properties") || !proj["general"]["properties"].is_object()) {
        proj["general"]["properties"] = json::object();
      }
      auto& dstProps = proj["general"]["properties"];
      const auto& tplProps = tplProj["general"]["properties"];
      for (auto it = tplProps.begin(); it != tplProps.end(); ++it) {
        if (!dstProps.contains(it.key())) dstProps[it.key()] = it.value();
      }
      if (dstProps.contains("subtitle_display_mode")) {
        for (const char* k : {"subtitle_size", "subtitle_color"}) {
          if (dstProps.contains(k) && dstProps[k].is_object() &&
              tplProps.contains(k) && tplProps[k].is_object() && tplProps[k].contains("condition")) {
            dstProps[k]["condition"] = tplProps[k]["condition"];
          }
        }
      }
    }
  }

  if (proj.contains("general") && proj["general"].is_object() &&
      proj["general"].contains("properties") && proj["general"]["properties"].is_object()) {
    auto& dstProps = proj["general"]["properties"];
    if (opts.subtitleDisplayMode && dstProps.contains("subtitle_display_mode") &&
        dstProps["subtitle_display_mode"].is_object()) {
      dstProps["subtitle_display_mode"]["value"] =
          (*opts.subtitleDisplayMode == "memorial") ? "memorial" : "bubble";
    }
    if (opts.bubbleTail && dstProps.contains("bubble_tail") && dstProps["bubble_tail"].is_object()) {
      const std::string& t = *opts.bubbleTail;
      dstProps["bubble_tail"]["value"] =
          (t == "left" || t == "right" || t == "none") ? t : "auto";
    }
    if (opts.bubbleOffsetX && dstProps.contains("bubble_offset_x") && dstProps["bubble_offset_x"].is_object()) {
      dstProps["bubble_offset_x"]["value"] = std::clamp(*opts.bubbleOffsetX, -600, 600);
    }
    if (opts.bubbleOffsetY && dstProps.contains("bubble_offset_y") && dstProps["bubble_offset_y"].is_object()) {
      dstProps["bubble_offset_y"]["value"] = std::clamp(*opts.bubbleOffsetY, -400, 400);
    }
  }

  proj["type"] = "web";
  proj["file"] = "index.html";
  if (!opts.title.empty()) proj["title"] = opts.title;
  if (!previewFileName.empty()) proj["preview"] = previewFileName;
  if (!opts.preserveWorkshopId) proj.erase("workshopid");

  if (!AtomicWriteString(targetDir / L"project.json", proj.dump(2) + "\n", err)) {
    return {false, targetDir, err};
  }
  return {true, targetDir, ""};
}

BatchUpdateResult batchUpdateEngines(const std::vector<CharacterEntry>& entries,
                                       const fs::path& engineProdDir) {
  BatchUpdateResult res;
  std::error_code ec;
  if (!fs::is_regular_file(engineProdDir / L"index.html", ec)) {
    res.errors.push_back("Missing production engine index.html in: " + WideToUtf8(engineProdDir.wstring()));
    return res;
  }

  for (const auto& entry : entries) {
    if (entry.isBuiltInShittim) continue;
    const fs::path dir(entry.fullPath);
    if (!fs::is_regular_file(dir / L"index.html", ec) ||
        !fs::is_regular_file(dir / L"project.json", ec)) {
      ++res.skipped;
      continue;
    }

    std::string err;
    if (InstallProdEngine(engineProdDir, dir, err)) {
      ++res.updated;
    } else {
      res.errors.push_back(WideToUtf8(entry.folderName) + ": " + err);
    }
  }
  return res;
}

namespace {
bool InitCharacterAutoMap(const fs::path& targetDir,
                          const fs::path& templateDir,
                          const fs::path& nativePlayerExe,
                          const std::function<void(const std::string&)>& onLog,
                          std::string& errorOut);
}  // namespace

ImportResult importNewCharacter(const fs::path& rawSourceDir,
                                const fs::path& targetDir,
                                const std::string& title,
                                const fs::path& engineProdDir,
                                const fs::path& templateDir,
                                const fs::path& nativePlayerExe,
                                const std::function<void(const std::string&)>& onLog) {
  static const std::unordered_set<std::wstring> kReservedEngine = {
      L"index.html", L"assets", L"css", L"js",
  };

  std::error_code ec;
  if (rawSourceDir.empty() || !fs::is_directory(rawSourceDir, ec)) {
    return {false, {}, "Source folder does not exist"};
  }
  if (targetDir.empty()) {
    return {false, {}, "Target directory is empty"};
  }

  fs::create_directories(targetDir, ec);
  if (ec) {
    return {false, targetDir, "Failed to create target directory: " + ec.message()};
  }

  std::string err;
  if (!SamePath(rawSourceDir, targetDir)) {
    for (const auto& entry : fs::directory_iterator(rawSourceDir, fs::directory_options::skip_permission_denied, ec)) {
      if (ec) {
        return {false, targetDir, "Failed to enumerate raw source folder: " + ec.message()};
      }
      const fs::path p = entry.path();
      if (kReservedEngine.contains(ToLowerWide(p.filename().wstring()))) continue;
      if (entry.is_directory(ec)) {
        if (!CopyDirRecursive(p, targetDir / p.filename(), err)) {
          return {false, targetDir, err};
        }
      } else if (entry.is_regular_file(ec)) {
        fs::copy_file(p, targetDir / p.filename(), fs::copy_options::overwrite_existing, ec);
        if (ec) {
          return {false, targetDir, "Failed to copy " + WideToUtf8(p.filename().wstring()) + ": " + ec.message()};
        }
      }
    }
  }

  if (!InstallProdEngine(engineProdDir, targetDir, err)) {
    return {false, targetDir, err};
  }

  if (!fs::is_regular_file(targetDir / L"project.json", ec)) {
    json proj = json::object();
    if (!templateDir.empty()) ReadJsonObject(templateDir / L"project.json", proj);
    if (!proj.is_object()) proj = json::object();
    proj.erase("workshopid");
    proj["type"] = "web";
    proj["file"] = "index.html";
    proj["title"] = title.empty() ? WideToUtf8(targetDir.filename().wstring()) : title;
    if (!AtomicWriteString(targetDir / L"project.json", proj.dump(2) + "\n", err)) {
      return {false, targetDir, err};
    }
  }

  if (!InitCharacterAutoMap(targetDir, templateDir, nativePlayerExe, onLog, err)) {
    return {false, targetDir, err};
  }

  return {true, targetDir, ""};
}

namespace {

std::string ToLowerAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string ToUpperAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

std::string TrimAscii(const std::string& s) {
  size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

void WalkRegularFiles(const fs::path& dir, std::vector<fs::path>& out) {
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return;
  for (const auto& entry : fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
    if (entry.is_regular_file(ec)) out.push_back(entry.path());
  }
}

bool HasBundleFile(const fs::path& dir) {
  std::vector<fs::path> files;
  WalkRegularFiles(dir, files);
  for (const auto& f : files) {
    if (ToLowerAscii(WideToUtf8(f.extension().wstring())) == ".bundle") return true;
  }
  return false;
}

}  // namespace

ImportResult extractBundleAndImport(const ExtractBundleOptions& opts) {
  auto emit = [&](const std::string& line) {
    if (opts.onLog) opts.onLog(line);
  };

  const std::string charId = TrimAscii(opts.charId);
  const std::string bgmTrack = TrimAscii(opts.bgmTrack);
  const bool hasLocalBundle = !opts.localBundleDir.empty();
  if (charId.empty() && bgmTrack.empty() && !hasLocalBundle) {
    return {false, {}, "Provide a Character ID (e.g. CH0321), BGM track, or a local .bundle folder."};
  }
  if (opts.targetDir.empty()) {
    return {false, {}, "Target directory is empty."};
  }

  std::error_code ec;
#ifdef _WIN32
  constexpr wchar_t kBaadBin[] = L"baad.exe";
  constexpr wchar_t kBaaxBin[] = L"baax.exe";
  constexpr wchar_t kAssetStudioBin[] = L"AssetStudio.CLI.exe";
  constexpr char kBaadBinUtf8[] = "baad.exe";
  constexpr char kBaaxBinUtf8[] = "baax.exe";
  constexpr char kAssetStudioBinUtf8[] = "AssetStudio.CLI.exe";
#else
  constexpr wchar_t kBaadBin[] = L"baad";
  constexpr wchar_t kBaaxBin[] = L"baax";
  constexpr wchar_t kAssetStudioBin[] = L"AssetStudio.CLI";
  constexpr char kBaadBinUtf8[] = "baad";
  constexpr char kBaaxBinUtf8[] = "baax";
  constexpr char kAssetStudioBinUtf8[] = "AssetStudio.CLI";
#endif
  const bool needsBaad = !charId.empty() || !bgmTrack.empty();
  fs::path baadExe;
  fs::path baaxExe;
  if (needsBaad) {
    if (opts.baadDir.empty()) {
      return {false, {}, std::string("Select your BAAD folder (containing ") + kBaadBinUtf8 + " & " + kBaaxBinUtf8 + ")."};
    }
    fs::path baadBase = opts.baadDir;
    if (fs::is_regular_file(baadBase, ec)) baadBase = baadBase.parent_path();
    baadExe = baadBase / kBaadBin;
    baaxExe = baadBase / kBaaxBin;
    if (!fs::is_regular_file(baadExe, ec)) {
      return {false, {}, std::string(kBaadBinUtf8) + " not found in " + WideToUtf8(baadBase.wstring())};
    }
    if (!charId.empty() && !fs::is_regular_file(baaxExe, ec)) {
      return {false, {}, std::string(kBaaxBinUtf8) + " not found in " + WideToUtf8(baadBase.wstring())};
    }
  }

  std::vector<fs::path> directFiles;
  std::vector<fs::path> cliInputs;
  if (hasLocalBundle) {
    if (!fs::exists(opts.localBundleDir, ec)) {
      return {false, {}, "Local bundle path not found: " + WideToUtf8(opts.localBundleDir.wstring())};
    }
    if (fs::is_directory(opts.localBundleDir, ec)) {
      std::vector<fs::path> dirFiles;
      WalkRegularFiles(opts.localBundleDir, dirFiles);
      bool foundBundle = false;
      bool foundExtracted = false;
      for (const auto& f : dirFiles) {
        const std::string low = ToLowerAscii(WideToUtf8(f.filename().wstring()));
        if (low.ends_with(".bundle")) foundBundle = true;
        if (low.ends_with(".skel") || low.ends_with(".skel.bytes") || low.ends_with(".atlas") ||
            low.ends_with(".atlas.txt") || low.ends_with(".json") || low.ends_with(".ogg")) {
          foundExtracted = true;
        }
      }
      if (!foundBundle && foundExtracted) {
        directFiles.insert(directFiles.end(), dirFiles.begin(), dirFiles.end());
      } else {
        for (const auto& f : dirFiles) {
          if (ToLowerAscii(WideToUtf8(f.extension().wstring())) == ".ogg") directFiles.push_back(f);
        }
        cliInputs.push_back(opts.localBundleDir);
      }
    } else if (ToLowerAscii(WideToUtf8(opts.localBundleDir.extension().wstring())) == ".ogg") {
      directFiles.push_back(opts.localBundleDir);
    } else {
      cliInputs.push_back(opts.localBundleDir);
    }
  }

  const bool needsCli = !cliInputs.empty() || !charId.empty();
  fs::path cliExe;
  if (needsCli) {
    if (opts.assetStudioCliPath.empty()) {
      return {false, {}, std::string("Select ") + kAssetStudioBinUtf8 + " (from Razviar/assetstudio Releases)."};
    }
    cliExe = opts.assetStudioCliPath;
    if (fs::is_directory(cliExe, ec)) cliExe /= kAssetStudioBin;
    if (!fs::is_regular_file(cliExe, ec)) {
      return {false, {}, std::string(kAssetStudioBinUtf8) + " not found at " + WideToUtf8(cliExe.wstring())};
    }
  }

  const fs::path tempRoot = fs::temp_directory_path(ec) /
                            (L"ba-studio-extract-" + studio::platform::MakeUniqueTempSuffix());
  fs::create_directories(tempRoot, ec);
  if (ec) {
    return {false, {}, "Failed to create temporary workspace: " + ec.message()};
  }
  struct TempCleanup {
    fs::path dir;
    ~TempCleanup() {
      std::error_code e;
      fs::remove_all(dir, e);
    }
  } cleanup{tempRoot};

  const std::string server = opts.server.empty() ? "japan" : opts.server;
  const std::string platform = opts.platform.empty() ? "windows" : opts.platform;
  const std::string gamePreset = opts.gamePreset.empty() ? "Normal" : opts.gamePreset;

  if (needsBaad) {
    const fs::path baadOutDir = tempRoot / L"baad_out";
    const fs::path baadVocDir = tempRoot / L"baad_voc";
    fs::create_directories(baadOutDir, ec);
    fs::create_directories(baadVocDir, ec);

    auto runBaad = [&](const std::vector<std::wstring>& extraArgs, const std::string& label, std::string& err) -> bool {
      emit("[BAAD] Downloading " + label + "...");
      std::vector<std::wstring> args = {
          L"download", Utf8ToWide(server), L"--platform", Utf8ToWide(platform),
      };
      args.insert(args.end(), extraArgs.begin(), extraArgs.end());
      args.push_back(L"--output");
      args.push_back(baadOutDir.wstring());
      uint32_t code = 0;
      return studio::platform::RunProcessCaptured(baadExe, args, baadExe.parent_path(), emit, code, err);
    };

    std::string runErr;
    if (!charId.empty()) {
      const std::string charLower = ToLowerAscii(charId);
      const std::string charUpper = ToUpperAscii(charId);
      if (!runBaad({L"--assets", L"--filter", Utf8ToWide("spinelobbies-" + charLower + "_home"),
                    L"--filter-method", L"contains-ignore-case"},
                   "Memorial Lobby AssetBundles for " + charUpper, runErr)) {
        return {false, {}, "BAAD download failed: " + runErr};
      }
      const fs::path assetBundlesDir = baadOutDir / L"AssetBundles";
      if (!HasBundleFile(assetBundlesDir)) {
        emit("[BAAD] No _home bundle matched; retrying broader filter spinelobbies-" + charLower + "...");
        if (!runBaad({L"--assets", L"--filter", Utf8ToWide("spinelobbies-" + charLower),
                      L"--filter-method", L"contains-ignore-case"},
                     "Memorial Lobby AssetBundles (fallback) for " + charUpper, runErr)) {
          return {false, {}, "BAAD fallback download failed: " + runErr};
        }
      }

      if (!runBaad({L"--media", L"--filter", Utf8ToWide("JP_" + charUpper + ".zip"),
                    L"--filter-method", L"contains-ignore-case"},
                   "JP Voice Media for " + charUpper, runErr)) {
        emit("[BAAD] Warning: JP voice download failed (" + runErr + "). Continuing...");
      }
    }

    if (!bgmTrack.empty()) {
      std::smatch m;
      std::string bgmFilter;
      if (ToLowerAscii(bgmTrack).ends_with(".ogg")) {
        bgmFilter = bgmTrack;
      } else if (std::regex_search(bgmTrack, m, std::regex("(\\d+)"))) {
        std::string digits = m[1].str();
        if (digits.size() == 1) digits = "0" + digits;
        bgmFilter = "Theme_" + digits + ".ogg";
      } else {
        bgmFilter = bgmTrack + ".ogg";
      }
      if (!runBaad({L"--media", L"--filter", Utf8ToWide(bgmFilter),
                    L"--filter-method", L"contains-ignore-case"},
                   "BGM (" + bgmFilter + ")", runErr)) {
        emit("[BAAD] Warning: BGM download failed (" + runErr + "). Continuing...");
      }
    }

    const fs::path assetBundlesDir = baadOutDir / L"AssetBundles";
    if (HasBundleFile(assetBundlesDir)) {
      cliInputs.push_back(assetBundlesDir);
    }

    const fs::path mediaDir = baadOutDir / L"MediaResources";
    if (fs::is_directory(mediaDir, ec)) {
      std::vector<fs::path> mediaFiles;
      WalkRegularFiles(mediaDir, mediaFiles);
      for (const auto& mf : mediaFiles) {
        const std::string ext = ToLowerAscii(WideToUtf8(mf.extension().wstring()));
        if (ext == ".zip" && fs::is_regular_file(baaxExe, ec)) {
          emit("[BAAX] Extracting voice archive: " + WideToUtf8(mf.filename().wstring()));
          uint32_t code = 0;
          if (!studio::platform::RunProcessCaptured(baaxExe,
                                  {L"extract", L"media", L"--input", mf.wstring(), L"--output", baadVocDir.wstring()},
                                  baaxExe.parent_path(), emit, code, runErr)) {
            return {false, {}, "baax.exe failed on " + WideToUtf8(mf.filename().wstring()) + ": " + runErr};
          }
        } else if (ext == ".ogg") {
          directFiles.push_back(mf);
        }
      }
    }
    if (fs::is_directory(baadVocDir, ec)) {
      std::vector<fs::path> vocFiles;
      WalkRegularFiles(baadVocDir, vocFiles);
      for (const auto& vf : vocFiles) {
        if (ToLowerAscii(WideToUtf8(vf.extension().wstring())) == ".ogg") {
          directFiles.push_back(vf);
        }
      }
    }
  }

  std::vector<fs::path> cliOutDirs;
  for (size_t i = 0; i < cliInputs.size(); ++i) {
    const fs::path outSub = tempRoot / (L"in_" + std::to_wstring(i));
    fs::create_directories(outSub, ec);
    cliOutDirs.push_back(outSub);
    emit("[AssetStudio] Extracting " + WideToUtf8(cliInputs[i].filename().wstring()) + "...");
    uint32_t code = 0;
    std::string runErr;
    const std::vector<std::wstring> cliArgs = {
        cliInputs[i].wstring(), outSub.wstring(),
        L"--game", Utf8ToWide(gamePreset),
        L"--types", L"TextAsset",
        L"--types", L"Texture2D",
        L"--types", L"MonoBehaviour",
        L"--group_assets", L"ByType",
        L"--overwrite",
        L"--allow_duplicates",
    };
    if (!studio::platform::RunProcessCaptured(cliExe, cliArgs, cliExe.parent_path(), emit, code, runErr)) {
      return {false, {}, "AssetStudio.CLI.exe failed: " + runErr};
    }
  }

  std::vector<fs::path> allFiles = directFiles;
  for (const auto& d : cliOutDirs) WalkRegularFiles(d, allFiles);

  static const std::unordered_map<std::string, std::string> kCanonicalEffects = {
      {"chromaticaberration", "ChromaticAberration"},
      {"coloradjustments", "ColorAdjustments"},
      {"depthoffield", "DepthOfField"},
      {"liftgammagain", "LiftGammaGain"},
      {"paniniprojection", "PaniniProjection"},
  };

  const fs::path stagedDir = tempRoot / L"staged";
  fs::create_directories(stagedDir, ec);

  struct CopyItem {
    fs::path src;
    fs::path dest;
  };
  std::map<std::string, CopyItem> spineMap;
  std::map<std::string, CopyItem> effectsMap;
  std::map<std::string, CopyItem> mixinMap;
  std::map<std::string, CopyItem> texturesMap;
  std::map<std::string, CopyItem> voiceMap;
  std::map<std::string, CopyItem> bgmMap;
  std::unordered_map<std::string, fs::path> pngIndex;
  std::vector<fs::path> atlasSources;
  int skipped = 0;

  const std::regex reBgm("^(?:Track|Theme)_(\\d+)\\.ogg$", std::regex::icase);
  const std::regex reVoice("^.+_memoriallobby_.+\\.ogg$", std::regex::icase);
  const std::regex reHomePng("_home(_\\d+)?\\.png$", std::regex::icase);
  const std::regex reControlTrack("^control track", std::regex::icase);
  const std::regex reFxIntro("^FX_All_Intro|\\bintro\\b", std::regex::icase);

  for (const auto& file : allFiles) {
    const std::string base = WideToUtf8(file.filename().wstring());
    const std::string lower = ToLowerAscii(base);

    if (lower.ends_with(".skel.bytes") || lower.ends_with(".skel")) {
      const std::string name = lower.ends_with(".skel.bytes") ? base.substr(0, base.size() - 6) : base;
      const std::string key = ToLowerAscii(name);
      if (!spineMap.contains(key)) spineMap[key] = {file, stagedDir / Utf8ToWide(name)};
    } else if (lower.ends_with(".atlas.txt") || lower.ends_with(".atlas")) {
      const std::string name = lower.ends_with(".atlas.txt") ? base.substr(0, base.size() - 4) : base;
      const std::string key = ToLowerAscii(name);
      if (!spineMap.contains(key)) {
        spineMap[key] = {file, stagedDir / Utf8ToWide(name)};
        atlasSources.push_back(file);
      }
    } else if (lower.ends_with(".png")) {
      if (!pngIndex.contains(lower)) pngIndex[lower] = file;
    } else if (lower.ends_with(".json")) {
      const std::string stem = lower.substr(0, lower.size() - 5);
      json obj;
      const bool validObj = ReadJsonObject(file, obj);
      std::string mName;
      if (validObj && obj.contains("m_Name") && obj["m_Name"].is_string()) {
        mName = ToLowerAscii(TrimAscii(obj["m_Name"].get<std::string>()));
      }
      std::string canonical;
      if (auto it = kCanonicalEffects.find(stem); it != kCanonicalEffects.end()) {
        canonical = it->second;
      } else if (auto it2 = kCanonicalEffects.find(mName); it2 != kCanonicalEffects.end()) {
        canonical = it2->second;
      }
      if (!canonical.empty()) {
        const std::string outName = canonical + ".json";
        if (!effectsMap.contains(outName)) {
          effectsMap[outName] = {file, stagedDir / L"effects" / Utf8ToWide(outName)};
        }
      } else if (validObj) {
        const bool hasClipName = obj.contains("ClipName") && obj["ClipName"].is_string() &&
                                 !TrimAscii(obj["ClipName"].get<std::string>()).empty();
        bool hasIntroClips = false;
        if (!hasClipName && obj.contains("m_Clips") && obj["m_Clips"].is_array() && !obj["m_Clips"].empty()) {
          if (std::regex_search(stem, reControlTrack) || std::regex_search(mName, reControlTrack)) {
            hasIntroClips = true;
          } else {
            for (const auto& c : obj["m_Clips"]) {
              if (c.is_object() && c.contains("m_DisplayName") && c["m_DisplayName"].is_string()) {
                if (std::regex_search(c["m_DisplayName"].get<std::string>(), reFxIntro)) {
                  hasIntroClips = true;
                  break;
                }
              }
            }
          }
        }
        if (hasClipName || hasIntroClips) {
          std::string outBase = base;
          std::string outKey = lower;
          if (mixinMap.contains(outKey) && !hasClipName) {
            const std::string rawStem = base.substr(0, base.size() - 5);
            int n = 2;
            while (mixinMap.contains(ToLowerAscii(rawStem + "_" + std::to_string(n) + ".json"))) ++n;
            outBase = rawStem + "_" + std::to_string(n) + ".json";
            outKey = ToLowerAscii(outBase);
          }
          if (!mixinMap.contains(outKey)) {
            mixinMap[outKey] = {file, stagedDir / L"mixin" / Utf8ToWide(outBase)};
          }
        } else {
          ++skipped;
        }
      } else {
        ++skipped;
      }
    } else if (lower.ends_with(".ogg")) {
      std::smatch m;
      if (std::regex_match(base, reVoice)) {
        if (!voiceMap.contains(lower)) voiceMap[lower] = {file, stagedDir / L"voice" / Utf8ToWide(base)};
      } else if (std::regex_match(base, m, reBgm)) {
        const std::string outName = "Track_" + m[1].str() + ".ogg";
        const std::string outKey = ToLowerAscii(outName);
        if (!bgmMap.contains(outKey)) bgmMap[outKey] = {file, stagedDir / L"bgm" / Utf8ToWide(outName)};
      } else {
        ++skipped;
      }
    } else {
      ++skipped;
    }
  }

  if (!atlasSources.empty()) {
    for (const auto& atlasFile : atlasSources) {
      std::ifstream in(atlasFile);
      std::string rawLine;
      while (std::getline(in, rawLine)) {
        const std::string line = TrimAscii(rawLine);
        if (!ToLowerAscii(line).ends_with(".png")) continue;
        const std::string pngBase = WideToUtf8(fs::path(Utf8ToWide(line)).filename().wstring());
        const std::string key = ToLowerAscii(pngBase);
        auto it = pngIndex.find(key);
        if (it != pngIndex.end() && !texturesMap.contains(key)) {
          texturesMap[key] = {it->second, stagedDir / Utf8ToWide(pngBase)};
        }
      }
    }
  } else {
    for (const auto& [key, src] : pngIndex) {
      if (std::regex_search(key, reHomePng)) {
        texturesMap[key] = {src, stagedDir / src.filename()};
      }
    }
  }
  skipped += static_cast<int>(pngIndex.size()) - static_cast<int>(texturesMap.size());

  const size_t totalCopied = spineMap.size() + texturesMap.size() + effectsMap.size() +
                             mixinMap.size() + voiceMap.size() + bgmMap.size();
  if (totalCopied == 0) {
    return {false, {}, "No Memorial Lobby assets (.skel/.atlas/.png/effects/audio) were found. Check Character ID or bundle path."};
  }

  auto copyMap = [&](const std::map<std::string, CopyItem>& m, std::string& err) -> bool {
    for (const auto& [k, item] : m) {
      (void)k;
      fs::create_directories(item.dest.parent_path(), ec);
      fs::copy_file(item.src, item.dest, fs::copy_options::overwrite_existing, ec);
      if (ec) {
        err = "Failed to stage " + WideToUtf8(item.dest.filename().wstring()) + ": " + ec.message();
        return false;
      }
    }
    return true;
  };

  std::string stageErr;
  if (!copyMap(spineMap, stageErr) || !copyMap(texturesMap, stageErr) || !copyMap(effectsMap, stageErr) ||
      !copyMap(mixinMap, stageErr) || !copyMap(voiceMap, stageErr) || !copyMap(bgmMap, stageErr)) {
    return {false, {}, stageErr};
  }

  emit("[Extract] spine=" + std::to_string(spineMap.size()) +
       " textures=" + std::to_string(texturesMap.size()) +
       " effects=" + std::to_string(effectsMap.size()) +
       " mixin=" + std::to_string(mixinMap.size()) +
       " voice=" + std::to_string(voiceMap.size()) +
       " bgm=" + std::to_string(bgmMap.size()) +
       " (skipped=" + std::to_string(skipped) + ")");
  emit("[Install] Copying assets & installing production engine to " + WideToUtf8(opts.targetDir.filename().wstring()) + "...");

  ImportResult res = importNewCharacter(stagedDir, opts.targetDir, opts.title, opts.engineProdDir, opts.templateDir,
                                        opts.nativePlayerExe, opts.onLog);
  if (!res.ok) return res;

  if (!opts.presetDir.empty() && fs::is_directory(opts.presetDir, ec)) {
    emit("[Preset] Applying curated preset overlay from " + WideToUtf8(opts.presetDir.filename().wstring()) + "...");
    const std::vector<std::wstring> topFiles = {
        L"info.json", L"playRule.json", L"subtitles.json", L"bokeh.json", L"glitter.json", L"preview.gif",
    };
    bool copiedPreviewGif = false;
    for (const auto& f : topFiles) {
      const fs::path src = opts.presetDir / f;
      if (fs::is_regular_file(src, ec)) {
        fs::copy_file(src, res.targetDir / f, fs::copy_options::overwrite_existing, ec);
        if (!ec && f == L"preview.gif") copiedPreviewGif = true;
      }
    }
    const std::vector<std::pair<std::wstring, std::string>> subDirs = {
        {L"effects", ".json"},
        {L"masks", ".png"},
        {L"bgm", ".ogg"},
    };
    for (const auto& [sub, wantExt] : subDirs) {
      const fs::path srcDir = opts.presetDir / sub;
      if (!fs::is_directory(srcDir, ec)) continue;
      const fs::path dstDir = res.targetDir / sub;
      fs::create_directories(dstDir, ec);
      for (const auto& entry : fs::directory_iterator(srcDir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::string ext = ToLowerAscii(WideToUtf8(entry.path().extension().wstring()));
        if (ext != wantExt) continue;
        fs::copy_file(entry.path(), dstDir / entry.path().filename(), fs::copy_options::overwrite_existing, ec);
      }
    }

    // Auto-reconcile BGM filename (e.g. BAAD's Theme_216.ogg -> preset info.json's Track_216.ogg)
    json infoObj;
    if (ReadJsonObject(res.targetDir / L"info.json", infoObj) &&
        infoObj.contains("default") && infoObj["default"].is_object() &&
        infoObj["default"].contains("bgm") && infoObj["default"]["bgm"].is_string()) {
      const std::string expectedBgm = TrimAscii(infoObj["default"]["bgm"].get<std::string>());
      if (!expectedBgm.empty()) {
        const fs::path bgmDir = res.targetDir / L"bgm";
        const fs::path expectedPath = bgmDir / Utf8ToWide(expectedBgm);
        if (!fs::is_regular_file(expectedPath, ec) && fs::is_directory(bgmDir, ec)) {
          for (const auto& entry : fs::directory_iterator(bgmDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (ToLowerAscii(WideToUtf8(entry.path().extension().wstring())) == ".ogg") {
              fs::rename(entry.path(), expectedPath, ec);
              if (!ec) {
                emit("[Preset] Mapped BGM " + WideToUtf8(entry.path().filename().wstring()) + " -> " + expectedBgm);
              }
              break;
            }
          }
        }
      }
    }

    if (copiedPreviewGif) {
      json projObj;
      const fs::path projPath = res.targetDir / L"project.json";
      if (ReadJsonObject(projPath, projObj)) {
        projObj["preview"] = "preview.gif";
        std::ofstream outProj(projPath, std::ios::binary | std::ios::trunc);
        if (outProj) outProj << projObj.dump(2);
      }
    }
  }

  return res;
}

DownloadToolsResult downloadImportTools(const fs::path& toolsRoot,
                                        const std::function<void(const std::string&)>& onLog) {
  auto emit = [&](const std::string& line) {
    if (onLog) onLog(line);
  };
#ifdef _WIN32
  std::error_code ec;
  if (toolsRoot.empty()) {
    return {false, {}, {}, "Could not resolve local tools directory."};
  }
  const fs::path baadDir = toolsRoot / L"BAAD";
  const fs::path cliDir = toolsRoot / L"AssetStudioCLI";
  fs::create_directories(baadDir, ec);
  fs::create_directories(cliDir, ec);
  if (ec) {
    return {false, {}, {}, "Failed to create tools directory: " + ec.message()};
  }

  const fs::path tempRoot = fs::temp_directory_path(ec) /
                            (L"ba-studio-tools-" + studio::platform::MakeUniqueTempSuffix());
  fs::create_directories(tempRoot, ec);
  if (ec) {
    return {false, {}, {}, "Failed to create temporary directory: " + ec.message()};
  }
  struct TempCleanup {
    fs::path dir;
    ~TempCleanup() {
      std::error_code e;
      fs::remove_all(dir, e);
    }
  } cleanup{tempRoot};

  const fs::path psScript = tempRoot / L"download_tools.ps1";
  {
    std::ofstream out(psScript, std::ios::binary);
    if (!out) {
      return {false, {}, {}, "Failed to write temporary downloader script."};
    }
    out << R"PS1(
param(
  [Parameter(Mandatory=$true)][string]$BaadDir,
  [Parameter(Mandatory=$true)][string]$CliDir,
  [Parameter(Mandatory=$true)][string]$TempDir
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$Headers = @{ 'User-Agent' = 'Shittim-Chest-Studio/0.1'; 'Accept' = 'application/vnd.github+json' }
$ApiBase = ('https', '://api.github.com/repos/') -join ''

function Get-LatestRelease([string]$repo) {
  $uri = $ApiBase + $repo + '/releases/latest'
  return Invoke-RestMethod -Uri $uri -Headers $Headers
}

function Pick-WinAsset($assets) {
  $candidates = @($assets | Where-Object {
    $n = $_.name.ToLowerInvariant()
    ($n -match 'win' -or $n -match '\.exe$') -and
    ($n -notmatch 'arm64|aarch64|linux|macos|darwin|osx|ffi|lib|pdb|sha256|sig')
  })
  if ($candidates.Count -eq 0) {
    $candidates = @($assets | Where-Object {
      $n = $_.name.ToLowerInvariant()
      ($n -match 'x86_64|x64|amd64') -and ($n -notmatch 'linux|macos|darwin|osx|ffi|lib')
    })
  }
  $exact = @($candidates | Where-Object { $_.name.ToLowerInvariant() -match 'x86_64|x64|amd64|msvc|windows' })
  if ($exact.Count -gt 0) { $candidates = $exact }
  $zip = @($candidates | Where-Object { $_.name.ToLowerInvariant().EndsWith('.zip') })
  if ($zip.Count -gt 0) { return $zip[0] }
  $exe = @($candidates | Where-Object { $_.name.ToLowerInvariant().EndsWith('.exe') })
  if ($exe.Count -gt 0) { return $exe[0] }
  return $candidates | Select-Object -First 1
}

function Install-SingleTool([string]$repo, [string]$exeName, [string]$destDir) {
  Write-Output "[Tools] Checking latest release of $repo..."
  $rel = Get-LatestRelease $repo
  $asset = Pick-WinAsset $rel.assets
  if (-not $asset) { throw "No Windows x64 release asset found for $repo ($($rel.tag_name))." }
  Write-Output "[Tools] Downloading $($asset.name) ($($rel.tag_name))..."
  $dlPath = Join-Path $TempDir $asset.name
  Invoke-WebRequest -Uri $asset.browser_download_url -Headers $Headers -OutFile $dlPath
  if ($asset.name.ToLowerInvariant().EndsWith('.zip')) {
    $extDir = Join-Path $TempDir ($exeName + '_extract')
    if (Test-Path $extDir) { Remove-Item -Recurse -Force $extDir }
    Expand-Archive -Path $dlPath -DestinationPath $extDir -Force
    $found = Get-ChildItem -Path $extDir -Recurse -File -Filter $exeName | Select-Object -First 1
    if (-not $found) { throw "$exeName was not found inside $($asset.name)." }
    Copy-Item -Path $found.FullName -Destination (Join-Path $destDir $exeName) -Force
  } else {
    Copy-Item -Path $dlPath -Destination (Join-Path $destDir $exeName) -Force
  }
  Write-Output "[Tools] Installed $exeName -> $destDir"
}

Install-SingleTool 'Deathemonic/BA-AD' 'baad.exe' $BaadDir
Install-SingleTool 'Deathemonic/BA-AX' 'baax.exe' $BaadDir

Write-Output "[Tools] Checking latest release of Razviar/assetstudio..."
$asRel = Get-LatestRelease 'Razviar/assetstudio'
$hasNet10 = $false
$hasNet8 = $false
try {
  $rt = & dotnet --list-runtimes 2>$null
  if ($rt -match 'Microsoft\.WindowsDesktop\.App\s+10\.') { $hasNet10 = $true }
  if ($rt -match 'Microsoft\.WindowsDesktop\.App\s+8\.') { $hasNet8 = $true }
} catch {}

$asAsset = $null
if ($hasNet10) {
  $asAsset = $asRel.assets | Where-Object { $_.name -match 'net10.*win.*\.zip$' } | Select-Object -First 1
} elseif ($hasNet8) {
  $asAsset = $asRel.assets | Where-Object { $_.name -match 'net8.*win.*\.zip$' } | Select-Object -First 1
}
if (-not $asAsset) {
  $asAsset = $asRel.assets | Where-Object { $_.name -match 'net10.*win.*\.zip$' } | Select-Object -First 1
}
if (-not $asAsset) {
  $asAsset = $asRel.assets | Where-Object { $_.name -match 'win.*\.zip$' } | Select-Object -First 1
}
if (-not $asAsset) { throw "No Windows release zip found for Razviar/assetstudio ($($asRel.tag_name))." }

Write-Output "[Tools] Downloading $($asAsset.name) ($($asRel.tag_name))..."
$asZip = Join-Path $TempDir $asAsset.name
Invoke-WebRequest -Uri $asAsset.browser_download_url -Headers $Headers -OutFile $asZip
Get-ChildItem -Path $CliDir -Force -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force -ErrorAction SilentlyContinue
Expand-Archive -Path $asZip -DestinationPath $CliDir -Force
$cliFound = Get-ChildItem -Path $CliDir -Recurse -File -Filter 'AssetStudio.CLI.exe' | Select-Object -First 1
if (-not $cliFound) { throw "AssetStudio.CLI.exe was not found inside $($asAsset.name)." }
Write-Output "[Tools] Installed AssetStudio.CLI.exe -> $($cliFound.FullName)"
if (-not $hasNet10 -and -not $hasNet8) {
  Write-Output "[Tools] Note: AssetStudio.CLI requires the .NET Desktop Runtime if not already installed."
}
Write-Output "[Tools] All tools ready!"
)PS1";
  }

  emit("[Tools] Target folder: " + WideToUtf8(toolsRoot.wstring()));
  uint32_t exitCode = 0;
  std::string runErr;
  const std::vector<std::wstring> args = {
      L"-NoProfile",
      L"-NonInteractive",
      L"-ExecutionPolicy",
      L"Bypass",
      L"-File",
      psScript.wstring(),
      L"-BaadDir",
      baadDir.wstring(),
      L"-CliDir",
      cliDir.wstring(),
      L"-TempDir",
      tempRoot.wstring(),
  };
  const wchar_t* sysRootEnv = _wgetenv(L"SystemRoot");
  const fs::path psExe = fs::path(sysRootEnv && *sysRootEnv ? sysRootEnv : L"C:\\Windows") /
                         L"System32" / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
  if (!studio::platform::RunProcessCaptured(psExe, args, toolsRoot, emit, exitCode, runErr)) {
    return {false, {}, {}, runErr.empty() ? "Tool download failed." : runErr};
  }

  if (!fs::is_regular_file(baadDir / L"baad.exe", ec) || !fs::is_regular_file(baadDir / L"baax.exe", ec)) {
    return {false, {}, {}, "Download completed, but baad.exe or baax.exe is missing."};
  }

  fs::path cliExe = cliDir / L"AssetStudio.CLI.exe";
  if (!fs::is_regular_file(cliExe, ec)) {
    for (const auto& entry : fs::recursive_directory_iterator(cliDir, ec)) {
      if (entry.is_regular_file(ec) &&
          ToLowerAscii(WideToUtf8(entry.path().filename().wstring())) == "assetstudio.cli.exe") {
        cliExe = entry.path();
        break;
      }
    }
  }
  if (!fs::is_regular_file(cliExe, ec)) {
    return {false, {}, {}, "Download completed, but AssetStudio.CLI.exe was not found."};
  }

  return {true, baadDir, cliExe, ""};
#else
  (void)toolsRoot;
  emit("[Tools] Automatic tool download is currently available on Windows.");
  return {false, {}, {}, "Automatic tool download is currently available on Windows (Linux support planned for v0.2)."};
#endif
}

SyncPresetsResult syncPresetsFromGitHub(const fs::path& presetsDir,
                                        const std::function<void(const std::string&)>& onLog) {
  auto emit = [&](const std::string& line) {
    if (onLog) onLog(line);
  };
#ifdef _WIN32
  std::error_code ec;
  if (presetsDir.empty()) {
    return {false, 0, 0, 0, "Could not resolve local presets directory."};
  }
  fs::create_directories(presetsDir, ec);
  if (ec) {
    return {false, 0, 0, 0, "Failed to create presets directory: " + ec.message()};
  }

  const fs::path tempRoot = fs::temp_directory_path(ec) /
                            (L"ba-studio-presets-sync-" + studio::platform::MakeUniqueTempSuffix());
  fs::create_directories(tempRoot, ec);
  if (ec) {
    return {false, 0, 0, 0, "Failed to create temporary directory: " + ec.message()};
  }
  struct TempCleanup {
    fs::path dir;
    ~TempCleanup() {
      std::error_code e;
      fs::remove_all(dir, e);
    }
  } cleanup{tempRoot};

  const fs::path psScript = tempRoot / L"sync_presets.ps1";
  {
    std::ofstream out(psScript, std::ios::binary);
    if (!out) return {false, 0, 0, 0, "Failed to write temporary preset sync script."};
    out << R"PS1(
param(
  [Parameter(Mandatory=$true)][string]$PresetsDir,
  [Parameter(Mandatory=$true)][string]$Repo,
  [Parameter(Mandatory=$true)][string]$Branch,
  [Parameter(Mandatory=$true)][string]$TempDir
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$Headers = @{ 'User-Agent' = 'Shittim-Chest-Studio/0.1' }
$RawBase = (('https', '://raw.githubusercontent.com/') -join '') + $Repo + '/' + $Branch + '/presets'

function Encode-RelPath([string]$rel) {
  $parts = $rel -split '/'
  return (($parts | ForEach-Object { [Uri]::EscapeDataString($_) }) -join '/')
}

Write-Output "[Presets] Fetching latest index from $Repo ($Branch)..."
$indexUrl = $RawBase + '/index.json'
$indexTmp = Join-Path $TempDir 'index.json'
try {
  Invoke-WebRequest -UseBasicParsing -Uri $indexUrl -Headers $Headers -OutFile $indexTmp
} catch {
  $code = 0
  try { $code = [int]$_.Exception.Response.StatusCode } catch {}
  if ($code -eq 404) {
    Write-Output "SYNC_ERROR:Remote presets/index.json not found on GitHub yet (HTTP 404)."
    exit 1
  }
  Write-Output ("SYNC_ERROR:" + $_.Exception.Message)
  exit 1
}
$indexText = [System.IO.File]::ReadAllText($indexTmp, [System.Text.Encoding]::UTF8)
$indexObj = $indexText | ConvertFrom-Json
if (-not $indexObj.presets) {
  throw 'Remote presets/index.json is missing presets array.'
}

$totalPresets = @($indexObj.presets).Count
$newPresets = 0
$updatedFiles = 0
$idx = 0

foreach ($p in $indexObj.presets) {
  $idx++
  $id = [string]$p.id
  if (-not $id) { continue }
  $destCharDir = Join-Path $PresetsDir $id
  $isNew = -not (Test-Path (Join-Path $destCharDir 'info.json'))
  if (-not (Test-Path $destCharDir)) {
    New-Item -ItemType Directory -Path $destCharDir -Force | Out-Null
  }

  $fileList = @()
  if ($p.files -and @($p.files).Count -gt 0) {
    $fileList = @($p.files)
  } else {
    $fileList = @([PSCustomObject]@{ path = 'info.json'; sha256 = '' })
  }

  $charUpdated = 0
  foreach ($f in $fileList) {
    $rel = ([string]$f.path) -replace '\\', '/'
    if (-not $rel -or $rel.Contains('..') -or $rel.StartsWith('/')) { continue }
    $localPath = Join-Path $destCharDir ($rel -replace '/', '\')
    $wantHash = ([string]$f.sha256).ToLowerInvariant()
    $needDownload = $true
    if (Test-Path -LiteralPath $localPath) {
      if ($wantHash) {
        $curHash = (Get-FileHash -LiteralPath $localPath -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($curHash -eq $wantHash) { $needDownload = $false }
      } else {
        $needDownload = $false
      }
    }
    if ($needDownload) {
      $parentDir = Split-Path -Parent $localPath
      if ($parentDir -and -not (Test-Path $parentDir)) {
        New-Item -ItemType Directory -Path $parentDir -Force | Out-Null
      }
      $fileUrl = $RawBase + '/' + [Uri]::EscapeDataString($id) + '/' + (Encode-RelPath $rel)
      $tmpFile = Join-Path $TempDir ('dl_' + [Guid]::NewGuid().ToString('N'))
      Invoke-WebRequest -UseBasicParsing -Uri $fileUrl -Headers $Headers -OutFile $tmpFile
      Move-Item -LiteralPath $tmpFile -Destination $localPath -Force
      $updatedFiles++
      $charUpdated++
    }
  }
  if ($isNew -and $charUpdated -gt 0) {
    $newPresets++
    Write-Output ("[Presets] + Added new preset: {0} ({1} files)" -f $p.title, $charUpdated)
  } elseif ($charUpdated -gt 0) {
    Write-Output ("[Presets] * Updated preset: {0} ({1} files)" -f $p.title, $charUpdated)
  }
}

$destIndex = Join-Path $PresetsDir 'index.json'
Copy-Item -LiteralPath $indexTmp -Destination $destIndex -Force
$summary = [PSCustomObject]@{
  totalPresets = $totalPresets
  newPresets   = $newPresets
  updatedFiles = $updatedFiles
} | ConvertTo-Json -Compress
Write-Output ("SYNC_SUMMARY:" + $summary)
)PS1";
  }

  SyncPresetsResult res;
  std::string capturedErr;
  auto lineHandler = [&](const std::string& line) {
    constexpr const char* kPrefix = "SYNC_SUMMARY:";
    constexpr const char* kErrPrefix = "SYNC_ERROR:";
    if (line.rfind(kPrefix, 0) == 0) {
      const auto j = nlohmann::json::parse(line.substr(std::strlen(kPrefix)), nullptr, false);
      if (j.is_object()) {
        res.totalPresets = j.value("totalPresets", 0);
        res.newPresets = j.value("newPresets", 0);
        res.updatedFiles = j.value("updatedFiles", 0);
      }
      return;
    }
    if (line.rfind(kErrPrefix, 0) == 0) {
      capturedErr = line.substr(std::strlen(kErrPrefix));
      return;
    }
    emit(line);
  };

  uint32_t exitCode = 0;
  std::string runErr;
  const std::vector<std::wstring> args = {
      L"-NoProfile",
      L"-NonInteractive",
      L"-ExecutionPolicy",
      L"Bypass",
      L"-File",
      psScript.wstring(),
      L"-PresetsDir",
      presetsDir.wstring(),
      L"-Repo",
      Utf8ToWide(kStudioGitHubRepo),
      L"-Branch",
      Utf8ToWide(kStudioPresetsBranch),
      L"-TempDir",
      tempRoot.wstring(),
  };
  const wchar_t* sysRootEnv = _wgetenv(L"SystemRoot");
  const fs::path psExe = fs::path(sysRootEnv && *sysRootEnv ? sysRootEnv : L"C:\\Windows") /
                         L"System32" / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
  if (!studio::platform::RunProcessCaptured(psExe, args, presetsDir, lineHandler, exitCode, runErr)) {
    res.ok = false;
    res.error = !capturedErr.empty() ? capturedErr : (runErr.empty() ? "Failed to sync presets from GitHub." : runErr);
    return res;
  }

  res.ok = true;
  return res;
#else
  (void)presetsDir;
  emit("[Presets] Online preset sync is currently available on Windows.");
  return {false, 0, 0, 0, "Online preset sync is currently available on Windows."};
#endif
}

CheckAppUpdateResult checkAppUpdateFromGitHub() {
  CheckAppUpdateResult res;
  res.currentVersion = kStudioAppVersion;
#ifdef _WIN32
  std::error_code ec;
  const fs::path tempRoot = fs::temp_directory_path(ec) /
                            (L"ba-studio-updcheck-" + studio::platform::MakeUniqueTempSuffix());
  fs::create_directories(tempRoot, ec);
  if (ec) {
    res.error = "Failed to create temporary directory: " + ec.message();
    return res;
  }
  struct TempCleanup {
    fs::path dir;
    ~TempCleanup() {
      std::error_code e;
      fs::remove_all(dir, e);
    }
  } cleanup{tempRoot};

  const fs::path psScript = tempRoot / L"check_update.ps1";
  {
    std::ofstream out(psScript, std::ios::binary);
    if (!out) {
      res.error = "Failed to write temporary update check script.";
      return res;
    }
    out << R"PS1(
param(
  [Parameter(Mandatory=$true)][string]$Repo,
  [Parameter(Mandatory=$true)][string]$CurrentVersion
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$Headers = @{ 'User-Agent' = "Shittim-Chest-Studio/$CurrentVersion"; 'Accept' = 'application/vnd.github+json' }
$ApiUrl = (('https', '://api.github.com/repos/') -join '') + $Repo + '/releases/latest'

function Parse-Ver([string]$v) {
  $clean = ($v -replace '^[vV]', '') -replace '-.*$', ''
  try { return [Version]$clean } catch { return [Version]'0.0.0' }
}

try {
  $rel = Invoke-RestMethod -Uri $ApiUrl -Headers $Headers
} catch {
  $statusCode = 0
  try { $statusCode = [int]$_.Exception.Response.StatusCode } catch {}
  if ($statusCode -eq 404) {
    $outObj = [PSCustomObject]@{
      ok = $true
      updateAvailable = $false
      currentVersion = $CurrentVersion
      latestVersion = $CurrentVersion
      error = ''
      notes = 'No published GitHub release found yet.'
    }
    Write-Output ('CHECK_JSON:' + ($outObj | ConvertTo-Json -Compress))
    exit 0
  }
  throw
}

$tag = ([string]$rel.tag_name).Trim()
$latestVer = $tag -replace '^[vV]', ''
$curV = Parse-Ver $CurrentVersion
$newV = Parse-Ver $latestVer
$avail = ($newV -gt $curV)

$asset = $null
$shaAsset = $null
if ($rel.assets) {
  $asset = @($rel.assets | Where-Object { $_.name -match '(?i)portable.*\.zip$' }) | Select-Object -First 1
  if (-not $asset) {
    $asset = @($rel.assets | Where-Object { $_.name -match '(?i)(win|x64).*\.zip$' }) | Select-Object -First 1
  }
  if (-not $asset) {
    $asset = @($rel.assets | Where-Object { $_.name -match '(?i)\.zip$' }) | Select-Object -First 1
  }
  if ($asset) {
    $exactSha = $asset.name + '.sha256'
    $shaAsset = @($rel.assets | Where-Object { $_.name -ieq $exactSha }) | Select-Object -First 1
    if (-not $shaAsset) {
      $shaAsset = @($rel.assets | Where-Object { $_.name -match '(?i)\.sha256$' }) | Select-Object -First 1
    }
  }
}

$notes = [string]$rel.body
if ($notes.Length -gt 600) { $notes = $notes.Substring(0, 600) + '...' }

$outObj = [PSCustomObject]@{
  ok              = $true
  updateAvailable = $avail
  currentVersion  = $CurrentVersion
  latestVersion   = $latestVer
  assetName       = if ($asset) { [string]$asset.name } else { '' }
  assetUrl        = if ($asset) { [string]$asset.browser_download_url } else { '' }
  sha256Url       = if ($shaAsset) { [string]$shaAsset.browser_download_url } else { '' }
  assetSize       = if ($asset) { [int64]$asset.size } else { 0 }
  htmlUrl         = [string]$rel.html_url
  notes           = $notes
  error           = ''
}
Write-Output ('CHECK_JSON:' + ($outObj | ConvertTo-Json -Compress))
)PS1";
  }

  bool gotJson = false;
  auto lineHandler = [&](const std::string& line) {
    constexpr const char* kPrefix = "CHECK_JSON:";
    if (line.rfind(kPrefix, 0) == 0) {
      const auto j = nlohmann::json::parse(line.substr(std::strlen(kPrefix)), nullptr, false);
      if (j.is_object()) {
        res.ok = j.value("ok", false);
        res.updateAvailable = j.value("updateAvailable", false);
        res.currentVersion = j.value("currentVersion", std::string(kStudioAppVersion));
        res.latestVersion = j.value("latestVersion", std::string(kStudioAppVersion));
        res.assetName = j.value("assetName", std::string{});
        res.assetUrl = j.value("assetUrl", std::string{});
        res.sha256Url = j.value("sha256Url", std::string{});
        res.assetSize = j.value("assetSize", int64_t{0});
        res.htmlUrl = j.value("htmlUrl", std::string{});
        res.notes = j.value("notes", std::string{});
        res.error = j.value("error", std::string{});
        gotJson = true;
      }
    }
  };

  uint32_t exitCode = 0;
  std::string runErr;
  const std::vector<std::wstring> args = {
      L"-NoProfile",
      L"-NonInteractive",
      L"-ExecutionPolicy",
      L"Bypass",
      L"-File",
      psScript.wstring(),
      L"-Repo",
      Utf8ToWide(kStudioGitHubRepo),
      L"-CurrentVersion",
      Utf8ToWide(kStudioAppVersion),
  };
  const wchar_t* sysRootEnv = _wgetenv(L"SystemRoot");
  const fs::path psExe = fs::path(sysRootEnv && *sysRootEnv ? sysRootEnv : L"C:\\Windows") /
                         L"System32" / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
  if (!studio::platform::RunProcessCaptured(psExe, args, tempRoot, lineHandler, exitCode, runErr) || !gotJson) {
    res.ok = false;
    res.error = runErr.empty() ? "Failed to check GitHub for updates." : runErr;
    return res;
  }
  return res;
#else
  res.error = "App self-update is currently available on Windows.";
  return res;
#endif
}

StageAppUpdateResult downloadAndStageAppUpdate(const std::string& assetUrl,
                                               const std::string& assetName,
                                               const fs::path& appDir,
                                               const std::function<void(const std::string&)>& onLog,
                                               const std::string& sha256Url) {
  auto emit = [&](const std::string& line) {
    if (onLog) onLog(line);
  };
#ifdef _WIN32
  std::error_code ec;
  if (assetUrl.empty() || appDir.empty()) {
    return {false, {}, {}, "Missing release download URL or app directory."};
  }
  const std::string allowedPrefix = std::string("https://github.com/") + kStudioGitHubRepo + "/releases/download/";
  auto isAllowedReleaseUrl = [&](const std::string& url) {
    if (url.rfind(allowedPrefix, 0) != 0) return false;
    if (url.find("..") != std::string::npos || url.find('\\') != std::string::npos) return false;
    for (unsigned char c : url) {
      if (c <= 0x20 || c == '"' || c == '\'' || c == '`' || c == ';') return false;
    }
    return true;
  };
  if (!isAllowedReleaseUrl(assetUrl)) {
    return {false, {}, {}, "Blocked untrusted update download URL."};
  }
  if (!sha256Url.empty() && !isAllowedReleaseUrl(sha256Url)) {
    return {false, {}, {}, "Blocked untrusted checksum URL."};
  }
  const fs::path tempRoot = fs::temp_directory_path(ec) /
                            (L"ba-studio-app-update-" + studio::platform::MakeUniqueTempSuffix());
  const fs::path stagingDir = tempRoot / L"staging";
  fs::create_directories(stagingDir, ec);
  if (ec) {
    return {false, {}, {}, "Failed to create temporary staging directory: " + ec.message()};
  }

  const fs::path dlScript = tempRoot / L"stage_update.ps1";
  {
    std::ofstream out(dlScript, std::ios::binary);
    if (!out) return {false, {}, {}, "Failed to write temporary download script."};
    out << R"PS1(
param(
  [Parameter(Mandatory=$true)][string]$Url,
  [Parameter(Mandatory=$true)][string]$ZipPath,
  [Parameter(Mandatory=$true)][string]$StagingDir,
  [string]$Sha256Url = ''
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$Headers = @{ 'User-Agent' = 'Shittim-Chest-Studio/0.1' }
Write-Output "UPDATE_PHASE:download"
Write-Output "[Update] Downloading release package..."
$req = [System.Net.HttpWebRequest]::Create($Url)
$req.UserAgent = 'Shittim-Chest-Studio/0.1'
$req.AllowAutoRedirect = $true
$resp = $req.GetResponse()
try {
  $totalBytes = $resp.ContentLength
  $inStream = $resp.GetResponseStream()
  $outStream = [System.IO.File]::Create($ZipPath)
  try {
    $buf = New-Object byte[] 81920
    $readBytes = [int64]0
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $lastEmit = [int64]-250
    $inv = [System.Globalization.CultureInfo]::InvariantCulture
    while (($n = $inStream.Read($buf, 0, $buf.Length)) -gt 0) {
      $outStream.Write($buf, 0, $n)
      $readBytes += $n
      $ms = $sw.ElapsedMilliseconds
      if (($ms - $lastEmit) -ge 250) {
        $lastEmit = $ms
        $dlMb = ($readBytes / 1048576.0).ToString('0.0', $inv)
        if ($totalBytes -gt 0) {
          $pct = [int][Math]::Min(100, [Math]::Floor(($readBytes * 100.0) / $totalBytes))
          $totMb = ($totalBytes / 1048576.0).ToString('0.0', $inv)
          Write-Output "UPDATE_PROGRESS:${pct}:${dlMb}:${totMb}"
        } else {
          Write-Output "UPDATE_PROGRESS:-1:${dlMb}:0"
        }
      }
    }
    $dlMb = ($readBytes / 1048576.0).ToString('0.0', $inv)
    if ($totalBytes -gt 0) {
      $totMb = ($totalBytes / 1048576.0).ToString('0.0', $inv)
      Write-Output "UPDATE_PROGRESS:100:${dlMb}:${totMb}"
    } else {
      Write-Output "UPDATE_PROGRESS:100:${dlMb}:${dlMb}"
    }
  } finally {
    $outStream.Dispose()
    $inStream.Dispose()
  }
} finally {
  $resp.Dispose()
}
if ($Sha256Url) {
  Write-Output "UPDATE_PHASE:verify"
  Write-Output "[Update] Verifying SHA-256 checksum..."
  $shaResp = Invoke-WebRequest -UseBasicParsing -Uri $Sha256Url -Headers $Headers
  $shaContent = [string]$shaResp.Content
  if ($shaContent -match '([0-9a-fA-F]{64})') {
    $expected = $matches[1].ToLowerInvariant()
    $actual = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $expected) {
      Write-Output "STAGE_ERROR:SHA-256 checksum mismatch! Expected $expected, got $actual."
      exit 1
    }
    Write-Output "[Update] SHA-256 verified ($actual)."
  } else {
    Write-Output "STAGE_ERROR:Invalid .sha256 checksum file format on GitHub Release."
    exit 1
  }
}
Write-Output "UPDATE_PHASE:extract"
Write-Output "[Update] Extracting package..."
Expand-Archive -Path $ZipPath -DestinationPath $StagingDir -Force
$exe = Get-ChildItem -Path $StagingDir -Recurse -File -Filter 'Shittim-Chest-Studio.exe' | Select-Object -First 1
if (-not $exe) {
  Write-Output "STAGE_ERROR:Shittim-Chest-Studio.exe was not found inside the downloaded archive."
  exit 1
}
Write-Output ('STAGING_ROOT:' + $exe.Directory.FullName)
)PS1";
  }

  fs::path resolvedRoot;
  std::string stageErr;
  auto lineHandler = [&](const std::string& line) {
    constexpr const char* kPrefix = "STAGING_ROOT:";
    constexpr const char* kErrPrefix = "STAGE_ERROR:";
    if (line.rfind(kPrefix, 0) == 0) {
      resolvedRoot = Utf8ToWide(line.substr(std::strlen(kPrefix)));
      return;
    }
    if (line.rfind(kErrPrefix, 0) == 0) {
      stageErr = line.substr(std::strlen(kErrPrefix));
      return;
    }
    emit(line);
  };

  const fs::path zipPath = tempRoot / (assetName.empty() ? std::wstring(L"update.zip") : Utf8ToWide(assetName));
  uint32_t exitCode = 0;
  std::string runErr;
  const std::vector<std::wstring> args = {
      L"-NoProfile",
      L"-NonInteractive",
      L"-ExecutionPolicy",
      L"Bypass",
      L"-File",
      dlScript.wstring(),
      L"-Url",
      Utf8ToWide(assetUrl),
      L"-ZipPath",
      zipPath.wstring(),
      L"-StagingDir",
      stagingDir.wstring(),
      L"-Sha256Url",
      Utf8ToWide(sha256Url),
  };
  const wchar_t* sysRootEnv = _wgetenv(L"SystemRoot");
  const fs::path psExe = fs::path(sysRootEnv && *sysRootEnv ? sysRootEnv : L"C:\\Windows") /
                         L"System32" / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
  if (!studio::platform::RunProcessCaptured(psExe, args, tempRoot, lineHandler, exitCode, runErr) ||
      resolvedRoot.empty() || !fs::is_regular_file(resolvedRoot / L"Shittim-Chest-Studio.exe", ec)) {
    fs::remove_all(tempRoot, ec);
    return {false, {}, {}, !stageErr.empty() ? stageErr : (runErr.empty() ? "Failed to download and extract update archive." : runErr)};
  }

  const fs::path applyScript = tempRoot / L"apply_update.ps1";
  {
    std::ofstream out(applyScript, std::ios::binary);
    if (!out) {
      fs::remove_all(tempRoot, ec);
      return {false, {}, {}, "Failed to write self-update script."};
    }
    out << R"PS1(
param(
  [Parameter(Mandatory=$true)][int]$StudioPid,
  [Parameter(Mandatory=$true)][string]$StagingRoot,
  [Parameter(Mandatory=$true)][string]$AppDir,
  [Parameter(Mandatory=$true)][string]$TempRoot
)
$ErrorActionPreference = 'SilentlyContinue'
for ($i = 0; $i -lt 60; $i++) {
  if (-not (Get-Process -Id $StudioPid -ErrorAction SilentlyContinue)) { break }
  Start-Sleep -Milliseconds 250
}
Get-Process -Name 'ba_l2d_windows' -ErrorAction SilentlyContinue | ForEach-Object {
  try {
    if ($_.Path -and $_.Path.StartsWith($AppDir, [System.StringComparison]::OrdinalIgnoreCase)) {
      Stop-Process -Id $_.Id -Force -ErrorAction SilentlyContinue
    }
  } catch {}
}
Start-Sleep -Milliseconds 300

$srcFiles = Get-ChildItem -Path $StagingRoot -Recurse -File
foreach ($f in $srcFiles) {
  $rel = $f.FullName.Substring($StagingRoot.Length).TrimStart('\', '/')
  $dst = Join-Path $AppDir $rel
  $dstDir = Split-Path -Parent $dst
  if ($dstDir -and -not (Test-Path $dstDir)) {
    New-Item -ItemType Directory -Path $dstDir -Force | Out-Null
  }
  for ($retry = 0; $retry -lt 8; $retry++) {
    try {
      Copy-Item -LiteralPath $f.FullName -Destination $dst -Force -ErrorAction Stop
      break
    } catch {
      Start-Sleep -Milliseconds 250
    }
  }
}

$newExe = Join-Path $AppDir 'Shittim-Chest-Studio.exe'
if (Test-Path $newExe) {
  Start-Process -FilePath $newExe -WorkingDirectory $AppDir
}
Start-Sleep -Milliseconds 500
Remove-Item -LiteralPath $TempRoot -Recurse -Force -ErrorAction SilentlyContinue
)PS1";
  }

  return {true, applyScript, resolvedRoot, ""};
#else
  (void)assetUrl;
  (void)assetName;
  (void)appDir;
  emit("[Update] App self-update is currently available on Windows.");
  return {false, {}, {}, "App self-update is currently available on Windows."};
#endif
}

bool launchStagedAppUpdate(const fs::path& updaterScriptPath,
                           const fs::path& stagingDir,
                           const fs::path& appDir,
                           uint32_t currentPid) {
#ifdef _WIN32
  if (updaterScriptPath.empty() || stagingDir.empty() || appDir.empty()) return false;
  const wchar_t* sysRootEnv = _wgetenv(L"SystemRoot");
  const fs::path psExe = fs::path(sysRootEnv && *sysRootEnv ? sysRootEnv : L"C:\\Windows") /
                         L"System32" / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
  const fs::path tempRoot = updaterScriptPath.parent_path();
  auto quote = [](const std::wstring& s) -> std::wstring {
    return L"\"" + s + L"\"";
  };
  std::wstring cmdLine =
      quote(psExe.wstring()) +
      L" -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File " + quote(updaterScriptPath.wstring()) +
      L" -StudioPid " + std::to_wstring(currentPid) +
      L" -StagingRoot " + quote(stagingDir.wstring()) +
      L" -AppDir " + quote(appDir.wstring()) +
      L" -TempRoot " + quote(tempRoot.wstring());

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;
  PROCESS_INFORMATION pi{};
  std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
  cmdBuf.push_back(L'\0');
  BOOL ok = CreateProcessW(
      psExe.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
      CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, tempRoot.c_str(), &si, &pi);
  if (!ok) return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
#else
  (void)updaterScriptPath;
  (void)stagingDir;
  (void)appDir;
  (void)currentPid;
  return false;
#endif
}

namespace {

struct MixinClip {
  std::string name;
  std::optional<double> introMix;
  std::optional<double> outroMix;
  std::optional<std::pair<int, int>> delayMs;
  std::optional<int> track;
  std::optional<double> introDelay;
  std::optional<std::pair<double, double>> repeatDelay;
  std::optional<std::pair<int, int>> extraLoop;
  std::optional<int> playMode;
  bool isTrackMainIdle = false;
  bool blockInteraction = false;
};

struct IntroCut {
  std::string name;
  double start = 0.0;
  double end = 0.0;
};

double RoundTo(double v, int decimals) {
  const double p = std::pow(10.0, decimals);
  return std::round(v * p) / p;
}

bool JsonAsDouble(const json& obj, const char* key, double& out) {
  if (!obj.is_object() || !obj.contains(key)) return false;
  const auto& v = obj[key];
  if (v.is_number()) {
    out = v.get<double>();
    return std::isfinite(out);
  }
  return false;
}

bool JsonAsInt(const json& obj, const char* key, int& out) {
  double d = 0.0;
  if (!JsonAsDouble(obj, key, d)) return false;
  if (std::floor(d) != d) return false;
  out = static_cast<int>(d);
  return true;
}

std::unordered_map<std::string, MixinClip> LoadMixinMap(const fs::path& mixinDir) {
  std::unordered_map<std::string, MixinClip> map;
  std::vector<fs::path> files;
  WalkRegularFiles(mixinDir, files);
  for (const auto& f : files) {
    if (ToLowerAscii(WideToUtf8(f.extension().wstring())) != ".json") continue;
    json obj;
    if (!ReadJsonObject(f, obj)) continue;
    if (!obj.contains("ClipName") || !obj["ClipName"].is_string()) continue;
    const std::string name = TrimAscii(obj["ClipName"].get<std::string>());
    if (name.empty()) continue;
    MixinClip clip;
    clip.name = name;
    int udi = 1, udo = 1;
    double dVal = 0.0;
    if (JsonAsInt(obj, "UseDefaultIntroMix", udi) && udi == 0 && JsonAsDouble(obj, "IntroMix", dVal)) {
      clip.introMix = dVal;
    }
    if (JsonAsInt(obj, "UseDefaultOutroMix", udo) && udo == 0 && JsonAsDouble(obj, "OutroMix", dVal)) {
      clip.outroMix = dVal;
    }
    int randMode = 0;
    double rMin = 0.0, rMax = 0.0;
    const bool hasRandMode = JsonAsInt(obj, "RandomTimingIntroDelayMode", randMode);
    const bool hasRMin = JsonAsDouble(obj, "RandomDelayMin", rMin);
    const bool hasRMax = JsonAsDouble(obj, "RandomDelayMax", rMax);
    if (hasRandMode && randMode == 1 && hasRMin && hasRMax) {
      clip.delayMs = {static_cast<int>(std::llround(rMin * 1000.0)), static_cast<int>(std::llround(rMax * 1000.0))};
    }
    int tr = 0;
    if (JsonAsInt(obj, "Track", tr)) clip.track = tr;
    if (JsonAsDouble(obj, "IntroDelayDuration", dVal)) clip.introDelay = dVal;
    int pm = 0;
    if (JsonAsInt(obj, "PlayMode", pm)) clip.playMode = pm;
    if (((hasRandMode && randMode > 0) || (clip.playMode && *clip.playMode == 3)) && hasRMin && hasRMax && rMax > 0.0) {
      clip.repeatDelay = {rMin, rMax};
    }
    double lMin = 0.0, lMax = 0.0;
    if (JsonAsDouble(obj, "AddRandomLoopMin", lMin) && JsonAsDouble(obj, "AddRandomLoopMax", lMax)) {
      const int maxLoop = std::min(1, std::max(0, static_cast<int>(std::llround(lMax))));
      const int minLoop = std::min(maxLoop, std::max(0, static_cast<int>(std::llround(lMin))));
      if (maxLoop > 0) clip.extraLoop = {minLoop, maxLoop};
    }
    int flag = 0;
    if (JsonAsInt(obj, "IsTrackMainIdle", flag) && flag == 1) clip.isTrackMainIdle = true;
    if (JsonAsInt(obj, "BlockInteractionOnPlay", flag) && flag == 1) clip.blockInteraction = true;
    map[ToLowerAscii(name)] = std::move(clip);
  }
  return map;
}

std::vector<IntroCut> LoadIntroCuts(const fs::path& mixinDir) {
  std::vector<IntroCut> primary, numbered, intro, fxFallback;
  std::vector<fs::path> files;
  WalkRegularFiles(mixinDir, files);
  const std::regex reCtrl("^control track", std::regex::icase);
  const std::regex reAudio("(?:^|[_\\s-])(sfx|audio|bgm|se|voice)(?:$|[_\\s-])", std::regex::icase);
  const std::regex reAllIntro("^FX_All_Intro", std::regex::icase);
  const std::regex reNumIntro("^FX_Intro[_-]?\\d+(?:[_-]\\d+)*$", std::regex::icase);
  const std::regex reIntro("intro", std::regex::icase);
  const std::regex reFx("fx_", std::regex::icase);

  for (const auto& f : files) {
    if (ToLowerAscii(WideToUtf8(f.extension().wstring())) != ".json") continue;
    json obj;
    if (!ReadJsonObject(f, obj)) continue;
    if (!obj.contains("m_Clips") || !obj["m_Clips"].is_array()) continue;
    const std::string fname = WideToUtf8(f.filename().wstring());
    const std::string mName = (obj.contains("m_Name") && obj["m_Name"].is_string())
                                  ? TrimAscii(obj["m_Name"].get<std::string>()) : "";
    const bool isCtrl = std::regex_search(fname, reCtrl) || std::regex_search(mName, reCtrl);
    for (const auto& c : obj["m_Clips"]) {
      if (!c.is_object() || !c.contains("m_DisplayName") || !c["m_DisplayName"].is_string()) continue;
      double st = 0.0, dur = 0.0;
      if (!JsonAsDouble(c, "m_Start", st) || !JsonAsDouble(c, "m_Duration", dur)) continue;
      const std::string cname = c["m_DisplayName"].get<std::string>();
      IntroCut item{cname, RoundTo(st, 3), RoundTo(st + dur, 3)};
      const bool isAudio = std::regex_search(cname, reAudio);
      if (std::regex_search(cname, reAllIntro)) primary.push_back(item);
      else if (isCtrl && !isAudio && std::regex_match(cname, reNumIntro)) numbered.push_back(item);
      else if (isCtrl && !isAudio && std::regex_search(cname, reIntro)) intro.push_back(item);
      else if (isCtrl && !isAudio && std::regex_search(cname, reFx)) fxFallback.push_back(item);
    }
  }
  auto& chosen = !primary.empty() ? primary : (!numbered.empty() ? numbered : (!intro.empty() ? intro : fxFallback));
  std::unordered_set<std::string> seen;
  std::vector<IntroCut> out;
  for (const auto& it : chosen) {
    const std::string k = ToLowerAscii(it.name) + "|" + std::to_string(it.start) + "|" + std::to_string(it.end);
    if (seen.insert(k).second) out.push_back(it);
  }
  std::sort(out.begin(), out.end(), [](const IntroCut& a, const IntroCut& b) {
    return (a.start != b.start) ? (a.start < b.start) : (a.end < b.end);
  });
  return out;
}

std::string FindFirstMatching(const std::vector<std::string>& list, const std::vector<std::regex>& patterns) {
  for (const auto& re : patterns) {
    for (const auto& s : list) {
      if (std::regex_search(s, re)) return s;
    }
  }
  return {};
}

std::vector<std::string> FilterMatching(const std::vector<std::string>& list, const std::regex& re) {
  std::vector<std::string> out;
  for (const auto& s : list) {
    if (std::regex_search(s, re)) out.push_back(s);
  }
  return out;
}

bool InitCharacterAutoMap(const fs::path& targetDir,
                          const fs::path& templateDir,
                          const fs::path& nativePlayerExe,
                          const std::function<void(const std::string&)>& onLog,
                          std::string& errorOut) {
  auto emit = [&](const std::string& line) {
    if (onLog) onLog(line);
  };
  std::error_code ec;

  // Find primary .skel
  std::vector<fs::path> skels;
  for (const auto& e : fs::directory_iterator(targetDir, fs::directory_options::skip_permission_denied, ec)) {
    if (e.is_regular_file(ec) && ToLowerAscii(WideToUtf8(e.path().extension().wstring())) == ".skel") {
      skels.push_back(e.path());
    }
  }
  std::sort(skels.begin(), skels.end());
  const fs::path skelPath = skels.empty() ? fs::path() : skels.front();
  const std::string sid = DetectSidFromSkel(targetDir);
  const std::string sidLower = ToLowerAscii(sid);

  // Inspect bones & animations natively via ba_l2d_windows.exe --inspect-skel
  std::vector<std::string> boneNames;
  std::vector<std::string> animNames;
  if (!skelPath.empty() && !nativePlayerExe.empty() && fs::is_regular_file(nativePlayerExe, ec)) {
    std::string rawJson;
    uint32_t exitCode = 1;
    std::string runErr;
    const bool ok = studio::platform::RunProcessCaptured(
        nativePlayerExe, {L"--inspect-skel", skelPath.wstring()}, nativePlayerExe.parent_path(),
        [&](const std::string& line) { rawJson += line; }, exitCode, runErr);
    if (ok && !rawJson.empty()) {
      json parsed = json::parse(rawJson, nullptr, false);
      if (parsed.is_object() && parsed.value("ok", false)) {
        if (parsed.contains("bones") && parsed["bones"].is_array()) {
          for (const auto& b : parsed["bones"]) {
            if (b.is_string()) boneNames.push_back(b.get<std::string>());
          }
        }
        const std::regex reDev("(^|_|/)dev($|_|/)", std::regex::icase);
        if (parsed.contains("animations") && parsed["animations"].is_array()) {
          for (const auto& a : parsed["animations"]) {
            if (a.is_string()) {
              const std::string an = a.get<std::string>();
              if (!std::regex_search(an, reDev)) animNames.push_back(an);
            }
          }
        }
      } else {
        emit("[init-char] Warning: failed to parse --inspect-skel JSON.");
      }
    } else {
      emit("[init-char] Warning: --inspect-skel failed (" + runErr + ").");
    }
  }

  const auto mixinMap = LoadMixinMap(targetDir / L"mixin");
  const auto introCuts = LoadIntroCuts(targetDir / L"mixin");

  // Scan BGM
  std::string bgmFile;
  if (fs::is_directory(targetDir / L"bgm", ec)) {
    std::vector<std::string> bgms;
    const std::regex reTrack("^Track_\\d+\\.ogg$", std::regex::icase);
    for (const auto& e : fs::directory_iterator(targetDir / L"bgm", ec)) {
      if (!e.is_regular_file(ec)) continue;
      const std::string n = WideToUtf8(e.path().filename().wstring());
      if (std::regex_match(n, reTrack)) bgms.push_back(n);
    }
    std::sort(bgms.begin(), bgms.end());
    if (!bgms.empty()) bgmFile = bgms.front();
  }

  // Scan effects
  std::vector<std::string> scannedEffects;
  if (fs::is_directory(targetDir / L"effects", ec)) {
    for (const auto& e : fs::directory_iterator(targetDir / L"effects", ec)) {
      if (e.is_regular_file(ec) && ToLowerAscii(WideToUtf8(e.path().extension().wstring())) == ".json") {
        scannedEffects.push_back("./effects/" + WideToUtf8(e.path().filename().wstring()));
      }
    }
    std::sort(scannedEffects.begin(), scannedEffects.end());
  }

  // Scan voices
  struct VoiceEntry {
    std::string file;
    int group = 0;
    int index = 1;
    int priority = 0;
  };
  std::unordered_map<std::string, VoiceEntry> voiceMap;
  if (fs::is_directory(targetDir / L"voice", ec)) {
    const std::regex reVoice("^" + sidLower + "_memoriallobby_(\\d+)(?:_(\\d+))?\\.(?:ogg|wav|mp3)$", std::regex::icase);
    std::vector<fs::path> vFiles;
    WalkRegularFiles(targetDir / L"voice", vFiles);
    for (const auto& vf : vFiles) {
      const std::string base = WideToUtf8(vf.filename().wstring());
      std::smatch m;
      if (!std::regex_match(base, m, reVoice)) continue;
      const fs::path rel = fs::relative(vf.parent_path(), targetDir / L"voice", ec);
      const std::string relLow = ToLowerAscii(WideToUtf8(rel.wstring()));
      const int prio = (relLow.empty() || relLow == ".") ? 2 : (relLow.find("jp") != std::string::npos ? 1 : 0);
      const std::string k = ToLowerAscii(base);
      auto it = voiceMap.find(k);
      if (it == voiceMap.end() || prio > it->second.priority) {
        voiceMap[k] = {base, std::stoi(m[1].str()), m[2].matched ? std::stoi(m[2].str()) : 1, prio};
      }
    }
  }
  std::vector<VoiceEntry> voiceEntries;
  for (const auto& [k, v] : voiceMap) { (void)k; voiceEntries.push_back(v); }
  std::sort(voiceEntries.begin(), voiceEntries.end(), [](const VoiceEntry& a, const VoiceEntry& b) {
    if (a.group != b.group) return a.group < b.group;
    if (a.index != b.index) return a.index < b.index;
    return a.file < b.file;
  });

  // --- 1. info.json (only write if missing) ---
  if (!fs::is_regular_file(targetDir / L"info.json", ec)) {
    const std::regex reCheekEnd("(?:pinch.*end|^TouchEnd_\\d+(?:_[AM])?$)", std::regex::icase);
    const std::regex reCheekMain("(?:pinch|^Touch_\\d+(?:_[AM])?$)", std::regex::icase);
    bool hasCheek = false;
    bool hasPat2Anim = false;
    bool hasHandFollowAnim = false;
    const std::regex rePat2("^Pat2(_\\d+)?(_[MA])?$", std::regex::icase);
    const std::regex reHandFollow("^HandFollow(?:End)?_\\d+(_[MA])?$", std::regex::icase);
    for (const auto& a : animNames) {
      if (std::regex_search(a, reCheekMain) || std::regex_search(a, reCheekEnd)) hasCheek = true;
      if (std::regex_match(a, rePat2) || std::regex_match(a, reHandFollow)) hasPat2Anim = true;
      if (std::regex_match(a, reHandFollow)) hasHandFollowAnim = true;
    }

    const std::string cameraBone = FindFirstMatching(boneNames, {std::regex("^Main_Camera$", std::regex::icase), std::regex("camera", std::regex::icase)});
    const std::string panBone = FindFirstMatching(boneNames, {std::regex("^BG$", std::regex::icase), std::regex("^01_All_Layer$", std::regex::icase), std::regex("^All_Layer$", std::regex::icase)});
    const std::string touchPointRot = FindFirstMatching(boneNames, {std::regex("^touch_point_rot$", std::regex::icase)});
    const std::string lookBone = FindFirstMatching(boneNames, {
        std::regex("^touch_eye$", std::regex::icase), std::regex("^touch_eye_key$", std::regex::icase),
        std::regex("eye.*target|look", std::regex::icase), std::regex("^head$", std::regex::icase)});
    const std::string pat1Hitbox = FindFirstMatching(boneNames, {
        std::regex("^touch_point(_?0?1)?$", std::regex::icase), std::regex("pat(_?0?1)?", std::regex::icase),
        std::regex("^head$", std::regex::icase)});
    const std::string pat2Hitbox = hasPat2Anim ? FindFirstMatching(boneNames, {
        std::regex("^touch_point_?0?2$", std::regex::icase), std::regex("pat.*2|touch.*2|hand", std::regex::icase),
        std::regex("^hair_rot$", std::regex::icase)}) : std::string();
    const std::string talkBone = FindFirstMatching(boneNames, {
        std::regex("^body_3_pos$", std::regex::icase), std::regex("^body", std::regex::icase)});
    const std::string cheekBone = hasCheek ? FindFirstMatching(boneNames, {
        std::regex("^touch_cheek$", std::regex::icase), std::regex("cheek|pinch", std::regex::icase)}) : std::string();

    auto withRot = [&](const std::string& hb) -> json {
      if (!touchPointRot.empty() && touchPointRot != hb) return json{{"hitbox", hb}, {"control", touchPointRot}};
      return json(hb);
    };
    json bonesObj = json::object();
    if (!talkBone.empty()) bonesObj["talk"] = talkBone;
    if (!lookBone.empty()) bonesObj["look"] = lookBone;
    if (!pat1Hitbox.empty()) bonesObj["pat1"] = withRot(pat1Hitbox);
    if (!pat2Hitbox.empty()) bonesObj["pat2"] = withRot(pat2Hitbox);
    if (!cheekBone.empty()) bonesObj["cheek"] = withRot(cheekBone);

    json defInfo = json::object();
    defInfo["sid"] = sid;
    defInfo["resourceId"] = sid;
    if (!bgmFile.empty()) defInfo["bgm"] = bgmFile;
    defInfo["postProcessFiles"] = scannedEffects;
    defInfo["cameraBone"] = cameraBone;
    defInfo["panBone"] = panBone;
    defInfo["maskCameraTrack"] = {
        {"beforeZoom", {{"pan", true}, {"zoom", true}, {"absoluteZoom", false}, {"zoomMultiplier", 1}}},
        {"duringZoom", {{"pan", false}, {"zoom", true}, {"absoluteZoom", false}, {"zoomMultiplier", 1}}},
        {"afterZoom", {{"pan", false}, {"zoom", false}, {"absoluteZoom", false}, {"zoomMultiplier", 1}}},
    };
    defInfo["scale"] = 1;
    if (!introCuts.empty()) {
      json cutsArr = json::array();
      for (const auto& c : introCuts) cutsArr.push_back({{"name", c.name}, {"start", c.start}, {"end", c.end}});
      defInfo["introCuts"] = std::move(cutsArr);
    }
    defInfo["bones"] = std::move(bonesObj);
    defInfo["lookClamp"] = {{"maxX", 160}, {"maxY", 95}, {"scaleX", 320}, {"scaleY", 200}};
    defInfo["pat1Physics"] = {{"maxX", 160}, {"maxY", 120}, {"scaleX", 320}, {"scaleY", 200}};
    if (hasPat2Anim || defInfo["bones"].contains("pat2")) {
      defInfo["pat2Physics"] = hasHandFollowAnim
          ? json{{"mode", "follow"}, {"maxX", 650}, {"maxY", 420}, {"scaleX", 1400}, {"scaleY", 900}}
          : json{{"maxX", 120}, {"maxY", 120}, {"scaleX", 200}, {"scaleY", 200}};
    }
    const json defBounds = json::array({0.12, 0.1, 0, 0, 0});
    if (defInfo["bones"].contains("pat1")) defInfo["pat1Bounds"] = defBounds;
    if (defInfo["bones"].contains("pat2")) defInfo["pat2Bounds"] = defBounds;
    if (defInfo["bones"].contains("talk")) defInfo["talkBounds"] = defBounds;
    if (defInfo["bones"].contains("cheek")) defInfo["cheekBounds"] = defBounds;

    json infoRoot = {{"default", std::move(defInfo)}};
    if (!AtomicWriteString(targetDir / L"info.json", infoRoot.dump(2) + "\n", errorOut)) return false;
  }

  // --- 2. playRule.json (only write if missing) ---
  if (!fs::is_regular_file(targetDir / L"playRule.json", ec)) {
    std::unordered_set<std::string> mappedAnims;
    auto resolveSlot = [&](const std::string& name) -> int {
      auto it = mixinMap.find(ToLowerAscii(name));
      if (it != mixinMap.end() && it->second.track.has_value()) {
        const int tr = *it->second.track;
        if (tr > 0 || std::regex_match(name, std::regex("^(Start_)?Idle_01$", std::regex::icase))) return tr;
      }
      return std::regex_search(name, std::regex("_M$", std::regex::icase)) ? 1 : 2;
    };
    auto toEntries = [&](const std::vector<std::string>& names, bool loop) -> json {
      json arr = json::array();
      for (const auto& n : names) {
        mappedAnims.insert(n);
        arr.push_back({{"name", n}, {"slot", resolveSlot(n)}, {"loop", loop}});
      }
      return arr;
    };
    auto buildMain = [&](const std::vector<std::string>& intro, const std::vector<std::string>& loopNames) -> json {
      json arr = toEntries(intro, false);
      for (auto& e : toEntries(loopNames, true)) arr.push_back(std::move(e));
      return arr;
    };
    auto buildNone = [&](const json& mainArr, const json& afterArr) -> json {
      std::set<int> slots;
      for (const auto& e : mainArr) if (e.contains("slot") && e["slot"].is_number_integer()) slots.insert(e["slot"].get<int>());
      for (const auto& e : afterArr) if (e.contains("slot") && e["slot"].is_number_integer()) slots.insert(e["slot"].get<int>());
      if (slots.empty()) slots.insert(1);
      json out = json::array();
      for (int s : slots) out.push_back({{"name", "None"}, {"slot", s}});
      return out;
    };

    json rule = json::object();
    const std::string startIdle = FindFirstMatching(animNames, {std::regex("^Start_Idle_01$", std::regex::icase)});
    const std::string idle01 = FindFirstMatching(animNames, {std::regex("^Idle_01$", std::regex::icase)});
    rule["start"] = json::array();
    if (!startIdle.empty()) {
      mappedAnims.insert(startIdle);
      rule["start"].push_back({{"name", startIdle}, {"slot", 0}, {"loop", false}});
    }
    rule["additionalanim"] = json::array();
    rule["idle"] = json::array();
    if (!idle01.empty()) {
      mappedAnims.insert(idle01);
      rule["idle"].push_back({{"name", idle01}, {"slot", 0}, {"loop", true}});
    }
    const std::string idleR = FindFirstMatching(animNames, {std::regex("^idle_01_r$", std::regex::icase)});
    if (!idleR.empty()) {
      mappedAnims.insert(idleR);
      int slot = 3;
      if (auto it = mixinMap.find(ToLowerAscii(idleR)); it != mixinMap.end() && it->second.track && *it->second.track > 0) {
        slot = *it->second.track;
      }
      rule["idle_r"] = {
          {"delayMs", json::array({15000, 15000})},
          {"main", json::array({{{"name", idleR}, {"slot", slot}, {"loop", false}}})},
      };
    }

    auto addAction = [&](const char* key, const std::vector<std::string>& a01,
                         const std::vector<std::string>& a02, const std::vector<std::string>& end01) {
      if (a01.empty() && a02.empty() && end01.empty()) return;
      json mainArr = buildMain(a01, a02);
      json afterAnims = toEntries(end01, false);
      for (auto& n : buildNone(mainArr, afterAnims)) afterAnims.push_back(std::move(n));
      rule[key] = {{"main", std::move(mainArr)}, {"after", std::move(afterAnims)}};
    };
    addAction("pat",
              FilterMatching(animNames, std::regex("^Pat_01(_[AM])?$", std::regex::icase)),
              FilterMatching(animNames, std::regex("^Pat_02(_[AM])?$", std::regex::icase)),
              FilterMatching(animNames, std::regex("^PatEnd_01(_[AM])?$", std::regex::icase)));
    auto p201 = FilterMatching(animNames, std::regex("^Pat2_01(_[AM])?$", std::regex::icase));
    auto p202 = FilterMatching(animNames, std::regex("^Pat2_02(_[AM])?$", std::regex::icase));
    auto p2end = FilterMatching(animNames, std::regex("^Pat(?:End2|2End)_01(_[AM])?$", std::regex::icase));
    if (p201.empty() && p202.empty() && p2end.empty()) {
      p201 = FilterMatching(animNames, std::regex("^HandFollow_01(_[AM])?$", std::regex::icase));
      p202 = FilterMatching(animNames, std::regex("^HandFollow_02(_[AM])?$", std::regex::icase));
      p2end = FilterMatching(animNames, std::regex("^HandFollowEnd_01(_[AM])?$", std::regex::icase));
    }
    addAction("pat2", p201, p202, p2end);
    addAction("look",
              FilterMatching(animNames, std::regex("^Look_01(_[AM])?$", std::regex::icase)),
              FilterMatching(animNames, std::regex("^Look_02(_[AM])?$", std::regex::icase)),
              FilterMatching(animNames, std::regex("^LookEnd_01(_[AM])?$", std::regex::icase)));

    const std::regex reCheekEnd("(?:pinch.*end|^TouchEnd_\\d+(?:_[AM])?$)", std::regex::icase);
    const std::regex reCheekMain("(?:pinch|^Touch_\\d+(?:_[AM])?$)", std::regex::icase);
    auto cheekEnd = FilterMatching(animNames, reCheekEnd);
    std::vector<std::string> cheekIntro, cheekLoop;
    for (const auto& a : animNames) {
      if (std::regex_search(a, reCheekMain) && !std::regex_search(a, reCheekEnd)) {
        if (std::regex_search(a, std::regex("_0?2(_[AM])?$", std::regex::icase))) cheekLoop.push_back(a);
        else cheekIntro.push_back(a);
      }
    }
    if (!cheekIntro.empty() || !cheekLoop.empty() || !cheekEnd.empty()) {
      json mainArr = cheekLoop.empty() ? toEntries(cheekIntro, true) : buildMain(cheekIntro, cheekLoop);
      json afterAnims = toEntries(cheekEnd, false);
      for (auto& n : buildNone(mainArr, afterAnims)) afterAnims.push_back(std::move(n));
      rule["cheek"] = {{"main", std::move(mainArr)}, {"after", std::move(afterAnims)}};
    }

    // Apply mixin introMix/outroMix/delayMs/talkMix/Eye_Close
    auto syncList = [&](json& list, const json& fallback) {
      if (!list.is_array()) return;
      std::unordered_map<int, std::string> lastBySlot;
      if (fallback.is_array()) {
        for (const auto& e : fallback) {
          if (e.is_object() && e.contains("name") && e["name"].is_string() && e["name"] != "None") {
            lastBySlot[e.value("slot", 0)] = e["name"].get<std::string>();
          }
        }
      }
      for (auto& e : list) {
        if (!e.is_object() || !e.contains("name") || !e["name"].is_string()) continue;
        const int sl = e.value("slot", 0);
        const std::string nm = e["name"].get<std::string>();
        if (nm != "None") {
          lastBySlot[sl] = nm;
          if (auto it = mixinMap.find(ToLowerAscii(nm)); it != mixinMap.end() && it->second.introMix) {
            e["mix"] = *it->second.introMix;
          }
        } else if (auto prev = lastBySlot.find(sl); prev != lastBySlot.end()) {
          if (auto it = mixinMap.find(ToLowerAscii(prev->second)); it != mixinMap.end() && it->second.outroMix) {
            e["mix"] = *it->second.outroMix;
          }
        }
      }
    };
    if (!mixinMap.empty()) {
      const json emptyArr = json::array();
      syncList(rule["start"], emptyArr);
      syncList(rule["additionalanim"], emptyArr);
      syncList(rule["idle"], emptyArr);
      if (rule.contains("idle_r") && rule["idle_r"].is_object()) {
        syncList(rule["idle_r"]["main"], emptyArr);
        if (rule["idle_r"]["main"].is_array() && !rule["idle_r"]["main"].empty()) {
          const std::string nm = rule["idle_r"]["main"][0].value("name", "");
          if (auto it = mixinMap.find(ToLowerAscii(nm)); it != mixinMap.end()) {
            if (it->second.delayMs) rule["idle_r"]["delayMs"] = json::array({it->second.delayMs->first, it->second.delayMs->second});
            if (it->second.outroMix) rule["idle_r"]["outroMix"] = *it->second.outroMix;
          }
        }
      }
      for (auto& [k, v] : rule.items()) {
        (void)k;
        if (v.is_object() && (v.contains("main") || v.contains("after"))) {
          syncList(v["main"], emptyArr);
          syncList(v["after"], v.contains("main") ? v["main"] : emptyArr);
        }
      }
      json talkMix = json::object();
      const std::regex reTalk("^Talk_\\d+(_[AM])?$", std::regex::icase);
      for (const auto& [k, c] : mixinMap) {
        (void)k;
        if (std::regex_match(c.name, reTalk) && ((c.track && *c.track > 0) || c.introMix || c.outroMix)) {
          json tm = json::object();
          if (c.track && *c.track > 0) tm["slot"] = *c.track;
          if (c.introMix) tm["in"] = *c.introMix;
          if (c.outroMix) tm["out"] = *c.outroMix;
          talkMix[c.name] = std::move(tm);
        }
      }
      if (!talkMix.empty()) rule["talkMix"] = std::move(talkMix);
      const std::regex reEye("^Eye_Close", std::regex::icase);
      for (const auto& [k, c] : mixinMap) {
        (void)k;
        if (!std::regex_search(c.name, reEye)) continue;
        json entry = {{"name", c.name}, {"slot", (c.track && *c.track > 0) ? *c.track : 4}, {"loop", false},
                      {"delay", c.introDelay.value_or(3.0)}, {"deferOnInteraction", true}};
        if (c.introMix) entry["mix"] = *c.introMix;
        if (c.outroMix) entry["outroMix"] = *c.outroMix;
        if (c.repeatDelay) entry["repeatDelay"] = json::array({c.repeatDelay->first, c.repeatDelay->second});
        if (c.extraLoop) entry["extraLoop"] = json::array({c.extraLoop->first, c.extraLoop->second});
        rule["idle"].push_back(std::move(entry));
      }
    }

    // Intro fade defaults from introCuts
    if (!introCuts.empty() && introCuts.back().end > 0.0 && !rule["start"].empty() && !rule["idle"].empty()) {
      const double lastEnd = introCuts.back().end;
      rule["start"][0]["effect"] = {{"fadeOut", {{"delay", RoundTo(std::max(0.0, lastEnd - 0.85), 2)}, {"duration", 0.7}, {"color", "#FFFFFF"}}}};
      rule["idle"][0]["effect"] = {{"fadeIn", {{"delay", RoundTo(lastEnd, 2)}, {"duration", 0.7}, {"color", "#FFFFFF"}}}};
    }

    json fallback = {{"start", rule["start"]}, {"additionalanim", json::array()},
                     {"idle", idle01.empty() ? json::array() : json::array({{{"name", idle01}, {"slot", 0}, {"loop", true}}})}};
    if (rule.contains("idle_r")) fallback["idle_r"] = rule["idle_r"];
    if (rule.contains("pat")) fallback["pat"] = rule["pat"];
    if (rule.contains("look")) fallback["look"] = rule["look"];

    json playRuleRoot = {{"default", std::move(fallback)}, {sid, std::move(rule)}};
    if (!AtomicWriteString(targetDir / L"playRule.json", playRuleRoot.dump(2) + "\n", errorOut)) return false;
  }

  // --- 3. subtitles.json (only write if missing) ---
  if (!fs::is_regular_file(targetDir / L"subtitles.json", ec)) {
    json subArr = json::array();
    for (const auto& v : voiceEntries) {
      char animBuf[32];
      std::snprintf(animBuf, sizeof(animBuf), "Talk_%02d", v.group);
      json item = {{"anim", std::string(animBuf)}, {"file", v.file}, {"subtitle", ""}};
      if (v.index > 1) item["append"] = true;
      subArr.push_back(std::move(item));
    }
    json subRoot = {{"default", std::move(subArr)}};
    if (!AtomicWriteString(targetDir / L"subtitles.json", subRoot.dump(2) + "\n", errorOut)) return false;
  }

  // --- 4. Default bokeh.json, glitter.json, and masks/ (from templateDir, excluding glitter_afterZoom.png) ---
  int copiedMasks = 0;
  if (!templateDir.empty()) {
    const fs::path tplMasksDir = templateDir / L"masks";
    if (fs::is_directory(tplMasksDir, ec)) {
      const fs::path dstMasksDir = targetDir / L"masks";
      fs::create_directories(dstMasksDir, ec);
      if (!ec) {
        for (const auto& entry : fs::directory_iterator(tplMasksDir, fs::directory_options::skip_permission_denied, ec)) {
          if (!entry.is_regular_file(ec)) continue;
          const std::wstring fname = entry.path().filename().wstring();
          if (ToLowerWide(fname) == L"glitter_afterzoom.png") continue;
          const fs::path dstFile = dstMasksDir / fname;
          if (!fs::is_regular_file(dstFile, ec)) {
            fs::copy_file(entry.path(), dstFile, fs::copy_options::none, ec);
            if (!ec) ++copiedMasks;
            ec.clear();
          }
        }
      }
      ec.clear();
    }

    auto syncTimeline = [&](json& root) {
      if (!introCuts.empty() && introCuts.back().end > 0.0 && root.is_object() && root.contains("default") && root["default"].is_object()) {
        root["default"]["timeline"] = {{"zoomStart", introCuts.back().start}, {"zoomEnd", introCuts.back().end}};
      }
    };

    const fs::path dstBokeh = targetDir / L"bokeh.json";
    const fs::path tplBokeh = templateDir / L"bokeh.json";
    if (!fs::is_regular_file(dstBokeh, ec) && fs::is_regular_file(tplBokeh, ec)) {
      json bokehRoot;
      if (ReadJsonObject(tplBokeh, bokehRoot)) {
        syncTimeline(bokehRoot);
        if (!AtomicWriteString(dstBokeh, bokehRoot.dump(2) + "\n", errorOut)) return false;
      }
    }

    const fs::path dstGlitter = targetDir / L"glitter.json";
    const fs::path tplGlitter = templateDir / L"glitter.json";
    if (!fs::is_regular_file(dstGlitter, ec) && fs::is_regular_file(tplGlitter, ec)) {
      json glitterRoot;
      if (ReadJsonObject(tplGlitter, glitterRoot)) {
        if (glitterRoot.contains("default") && glitterRoot["default"].is_object() &&
            glitterRoot["default"].contains("masks") && glitterRoot["default"]["masks"].is_object()) {
          glitterRoot["default"]["masks"].erase("afterZoom");
        }
        syncTimeline(glitterRoot);
        if (!AtomicWriteString(dstGlitter, glitterRoot.dump(2) + "\n", errorOut)) return false;
      }
    }
  }

  emit("[init-char] sid=" + sid + " bones=" + std::to_string(boneNames.size()) +
       " anims=" + std::to_string(animNames.size()) +
       " voices=" + std::to_string(voiceEntries.size()) +
       " effects=" + std::to_string(scannedEffects.size()) +
       " cuts=" + std::to_string(introCuts.size()) +
       " masks=" + std::to_string(copiedMasks));
  return true;
}

}  // namespace
