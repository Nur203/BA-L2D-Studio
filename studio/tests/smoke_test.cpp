#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "DevSaveBridge.h"
#include "LibraryScanner.h"
#include "ProjectProperties.h"
#include "StudioClickFxOverlay.h"
#include "WallpaperExporter.h"

namespace fs = std::filesystem;
using json = nlohmann::json;

int main() {
  const fs::path tmp = fs::temp_directory_path() / L"ba_l2d_studio_smoke_test";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  fs::create_directories(tmp / L"beta_char", ec);
  fs::create_directories(tmp / L"alpha_skel", ec);
  fs::create_directories(tmp / L"unrelated_workshop", ec);
  fs::create_directories(tmp / L"empty_dir", ec);

  {
    std::ofstream(tmp / L"beta_char" / L"project.json")
        << R"({"title":"Beta Char","preview":"preview.jpg","workshopid":12345})";
    std::ofstream(tmp / L"beta_char" / L"info.json")
        << R"({"default":{"sid":"CH0100"}})";
    std::ofstream(tmp / L"beta_char" / L"beta.skel") << "skel";
    std::ofstream(tmp / L"beta_char" / L"beta.atlas") << "atlas";
    // Loose .skel without info.json/.atlas must be ignored
    std::ofstream(tmp / L"alpha_skel" / L"test.skel") << "skel";
    // Unrelated workshop item with non-BA info.json must be ignored
    std::ofstream(tmp / L"unrelated_workshop" / L"project.json") << R"({"title":"Other Wallpaper"})";
    std::ofstream(tmp / L"unrelated_workshop" / L"info.json") << R"({"name":"Other App"})";
    std::ofstream(tmp / L"unrelated_workshop" / L"other.skel") << "skel";
    std::ofstream(tmp / L"unrelated_workshop" / L"other.atlas") << "atlas";
  }

  // LibraryScanner checks
  const auto entries = ScanLibrary({tmp.wstring()});
  assert(entries.size() == 1);
  assert(entries[0].folderName == L"beta_char");
  assert(entries[0].title == L"Beta Char");
  assert(entries[0].workshopId == L"12345");
  assert(entries[0].sid == L"CH0100");

  // DevSaveBridge rejection checks
  const fs::path charDir = tmp / L"beta_char";
  assert(!HandleDevSave(charDir, {{"path", "../escape.json"}, {"content", json::object()}}).ok);
  assert(!HandleDevSave(charDir, {{"path", "secret.json"}, {"content", json::object()}}).ok);
  assert(!HandleDevSave(charDir, {{"path", "masks/bad name!.png"}, {"dataUrl", "data:image/png;base64,iVBORw0KGgo="}}).ok);
  assert(!HandleDevSave(charDir, {{"path", "masks/ok.png"}, {"dataUrl", "data:image/png;base64,AAAA"}}).ok);

  // DevSaveBridge allowlisted JSON + nested effects + valid PNG checks
  const auto r1 = HandleDevSave(charDir, {{"path", "info.json"}, {"content", {{"sid", "CH9999"}}}});
  assert(r1.ok && r1.path == "info.json");
  const auto r2 = HandleDevSave(charDir, {{"path", "effects/DepthOfField.json"}, {"content", R"({"enabled":true})"}});
  assert(r2.ok && fs::exists(charDir / L"effects" / L"DepthOfField.json"));

  // Valid 8-byte PNG signature base64: iVBORw0KGgo=
  const auto r3 = HandleDevSave(charDir, {{"path", "masks/bokeh_mask.png"}, {"dataUrl", "data:image/png;base64,iVBORw0KGgo="}});
  assert(r3.ok && fs::exists(charDir / L"masks" / L"bokeh_mask.png"));

  // Milestone 2: WallpaperExporter tests
  const fs::path m2 = tmp / L"m2";
  const fs::path engDir = m2 / L"dist";
  const fs::path tplDir = m2 / L"public";
  const fs::path weDir = m2 / L"myprojects";
  const fs::path srcDir = m2 / L"src_char";
  fs::create_directories(engDir / L"assets", ec);
  fs::create_directories(engDir / L"css", ec);
  fs::create_directories(engDir / L"js", ec);
  fs::create_directories(tplDir, ec);
  fs::create_directories(weDir, ec);
  fs::create_directories(srcDir / L"masks", ec);
  fs::create_directories(srcDir / L"bgm", ec);

  std::ofstream(engDir / L"index.html") << "<html>prod-v2</html>";
  std::ofstream(engDir / L"assets" / L"app-new.js") << "new";
  std::ofstream(engDir / L"css" / L"base.css") << "css";
  std::ofstream(engDir / L"js" / L"spine.js") << "spine";
  std::ofstream(engDir / L"should_not_copy.skel") << "stray";
  std::ofstream(tplDir / L"project.json") << R"({"contentrating":"Everyone","general":{}})";
  std::ofstream(srcDir / L"CH0200_home.skel") << "skel";
  std::ofstream(srcDir / L"info.json") << R"({"default":{"sid":"CH0200"}})";
  std::ofstream(srcDir / L"masks" / L"bokeh.png") << "mask";
  std::ofstream(srcDir / L"bgm" / L"track.ogg") << "bgm";
  const fs::path previewSrc = m2 / L"my_preview.png";
  std::ofstream(previewSrc) << "pngdata";

  // 1) Fresh exportToWallpaperEngine
  ExportOptions expOpts;
  expOpts.sourceCharDir = srcDir;
  expOpts.weMyProjectsDir = weDir;
  expOpts.engineProdDir = engDir;
  expOpts.templateDir = tplDir;
  expOpts.targetFolderName = L"exported_char";
  expOpts.title = "Exported Char";
  expOpts.optionalPreviewFile = previewSrc;
  const auto exp1 = exportToWallpaperEngine(expOpts);
  assert(exp1.ok);
  assert(fs::exists(exp1.targetDir / L"index.html"));
  assert(fs::exists(exp1.targetDir / L"assets" / L"app-new.js"));
  assert(fs::exists(exp1.targetDir / L"css" / L"base.css"));
  assert(fs::exists(exp1.targetDir / L"js" / L"spine.js"));
  assert(!fs::exists(exp1.targetDir / L"should_not_copy.skel"));
  assert(fs::exists(exp1.targetDir / L"CH0200_home.skel"));
  assert(fs::exists(exp1.targetDir / L"masks" / L"bokeh.png"));
  assert(fs::exists(exp1.targetDir / L"bgm" / L"track.ogg"));
  assert(fs::exists(exp1.targetDir / L"preview.png"));
  {
    json pj = json::parse(std::ifstream(exp1.targetDir / L"project.json"));
    assert(pj["type"] == "web");
    assert(pj["file"] == "index.html");
    assert(pj["title"] == "Exported Char");
    assert(pj["preview"] == "preview.png");
  }

  // 2) In-place update preserving workshopid & info.json while deleting stale chunk
  {
    std::ofstream(exp1.targetDir / L"assets" / L"old-chunk.js") << "stale";
    json pj = json::parse(std::ifstream(exp1.targetDir / L"project.json"));
    pj["workshopid"] = "987654321";
    std::ofstream(exp1.targetDir / L"project.json") << pj.dump(2);
  }
  ExportOptions updOpts = expOpts;
  updOpts.sourceCharDir = exp1.targetDir;
  updOpts.optionalPreviewFile.clear();
  updOpts.preserveWorkshopId = true;
  const auto exp2 = exportToWallpaperEngine(updOpts);
  assert(exp2.ok);
  assert(!fs::exists(exp2.targetDir / L"assets" / L"old-chunk.js"));
  assert(fs::exists(exp2.targetDir / L"assets" / L"app-new.js"));
  {
    json pj = json::parse(std::ifstream(exp2.targetDir / L"project.json"));
    assert(pj["workshopid"] == "987654321");
    json info = json::parse(std::ifstream(exp2.targetDir / L"info.json"));
    assert(info["default"]["sid"] == "CH0200");
  }

  // 3) batchUpdateEngines across 2 valid + 1 skipped
  const fs::path c2 = weDir / L"char2";
  const fs::path c3 = weDir / L"char3_skip";
  fs::create_directories(c2 / L"assets", ec);
  fs::create_directories(c2 / L"masks", ec);
  fs::create_directories(c3, ec);
  std::ofstream(c2 / L"index.html") << "old";
  std::ofstream(c2 / L"assets" / L"stale2.js") << "stale";
  std::ofstream(c2 / L"project.json") << R"({"title":"KeepMe","workshopid":"555"})";
  std::ofstream(c2 / L"masks" / L"keep.png") << "keep";
  std::ofstream(c3 / L"CH0300.skel") << "skel";
  const auto batch = batchUpdateEngines(
      {
          {L"exported_char", exp1.targetDir.wstring(), L"Exported Char", L"", L"", L""},
          {L"char2", c2.wstring(), L"KeepMe", L"", L"555", L""},
          {L"char3_skip", c3.wstring(), L"Skip", L"", L"", L""},
      },
      engDir);
  assert(batch.updated == 2 && batch.skipped == 1 && batch.errors.empty());
  assert(!fs::exists(c2 / L"assets" / L"stale2.js"));
  assert(fs::exists(c2 / L"assets" / L"app-new.js"));
  assert(fs::exists(c2 / L"masks" / L"keep.png"));
  {
    json pj2 = json::parse(std::ifstream(c2 / L"project.json"));
    assert(pj2["workshopid"] == "555" && pj2["title"] == "KeepMe");
  }

  // 4) importNewCharacter scaffolds missing JSONs
  const fs::path raw = m2 / L"raw_new";
  const fs::path imported = weDir / L"imported_new";
  fs::create_directories(raw, ec);
  std::ofstream(raw / L"CH0500_home.skel") << "skel";
  const auto imp = importNewCharacter(raw, imported, "New Char", engDir, tplDir);
  assert(imp.ok);
  assert(fs::exists(imported / L"index.html"));
  assert(fs::exists(imported / L"CH0500_home.skel"));
  assert(fs::exists(imported / L"playRule.json"));
  assert(fs::exists(imported / L"subtitles.json"));
  {
    json pj = json::parse(std::ifstream(imported / L"project.json"));
    assert(pj["type"] == "web" && pj["title"] == "New Char" && !pj.contains("workshopid"));
    json info = json::parse(std::ifstream(imported / L"info.json"));
    assert(info["default"]["sid"] == "CH0500");
  }

  // Milestone 3: StudioConfig wallpaper persistence & monorepo path resolution checks
  {
    const fs::path cfgPath = tmp / L"config.json";
    const fs::path isolatedExeDir = tmp / L"isolated_bin" / L"a" / L"b";
    fs::create_directories(isolatedExeDir, ec);
    StudioConfig outCfg;
    outCfg.engineDistDir = L"C:\\engine\\dist-studio";
    outCfg.engineProdDir = L"C:\\engine\\dist";
    outCfg.templateDir = L"C:\\engine\\public";
    outCfg.weMyProjectsDir = L"C:\\we\\myprojects";
    outCfg.lastWallpaperDir = L"C:\\we\\myprojects\\char2";
    outCfg.wallpaperFps = 60;
    outCfg.devtoolsFps = 30;
    outCfg.classroomFps = 0;
    outCfg.wallpaperMuted = true;
    outCfg.gpuPreference = "dgpu";
    assert(SaveConfig(outCfg, cfgPath.wstring()));

    // Fallback to config.json when no local engine/ exists relative to exeDir
    const StudioConfig inCfg = LoadConfig(cfgPath.wstring(), isolatedExeDir.wstring());
    assert(inCfg.lastWallpaperDir == L"C:\\we\\myprojects\\char2");
    assert(inCfg.wallpaperFps == 60);
    assert(inCfg.devtoolsFps == 30);
    assert(inCfg.classroomFps == 0);
    assert(inCfg.wallpaperMuted == true);
    assert(inCfg.gpuPreference == "dgpu");
    assert(UseDiscreteGpuForStudio(inCfg.gpuPreference));
    assert(UseDiscreteGpuForWallpaper(inCfg.gpuPreference));
    assert(!UseDiscreteGpuForStudio("igpu"));
    assert(!UseDiscreteGpuForWallpaper("igpu"));

    // Legacy "hybrid" preference normalizes cleanly to default "igpu"
    outCfg.gpuPreference = "hybrid";
    assert(SaveConfig(outCfg, cfgPath.wstring()));
    const StudioConfig legacyCfg = LoadConfig(cfgPath.wstring(), isolatedExeDir.wstring());
    assert(legacyCfg.gpuPreference == "igpu");
    assert(!UseDiscreteGpuForStudio(legacyCfg.gpuPreference));
    assert(!UseDiscreteGpuForWallpaper(legacyCfg.gpuPreference));
    assert(inCfg.engineDistDir == L"C:\\engine\\dist-studio");
    assert(inCfg.engineProdDir == L"C:\\engine\\dist");
    assert(inCfg.templateDir == L"C:\\engine\\public");
    assert(inCfg.weMyProjectsDir == L"C:\\we\\myprojects");

    // Portable layout: <exeDir>\engine\{dist,dist-studio,templates} overrides config.json
    const fs::path portableDir = tmp / L"portable_release";
    fs::create_directories(portableDir / L"engine" / L"dist", ec);
    fs::create_directories(portableDir / L"engine" / L"dist-studio", ec);
    fs::create_directories(portableDir / L"engine" / L"templates", ec);
    fs::create_directories(portableDir / L"assets" / L"shittim", ec);
    const StudioConfig portCfg = LoadConfig(cfgPath.wstring(), portableDir.wstring());
    assert(portCfg.engineDistDir == (portableDir / L"engine" / L"dist-studio").lexically_normal().wstring());
    assert(portCfg.engineProdDir == (portableDir / L"engine" / L"dist").lexically_normal().wstring());
    assert(portCfg.templateDir == (portableDir / L"engine" / L"templates").lexically_normal().wstring());
    assert(portCfg.shittimAssetsDir == (portableDir / L"assets" / L"shittim").lexically_normal().wstring());

    // Repo build layout: <repo>\build\Release\..\..\engine\{dist,dist-studio,templates}
    const fs::path repoDir = tmp / L"fake_repo";
    const fs::path repoBin = repoDir / L"build" / L"Release";
    fs::create_directories(repoBin, ec);
    fs::create_directories(repoDir / L"engine" / L"dist", ec);
    fs::create_directories(repoDir / L"engine" / L"dist-studio", ec);
    fs::create_directories(repoDir / L"engine" / L"templates", ec);
    fs::create_directories(repoDir / L"assets" / L"shittim", ec);
    const StudioConfig repoCfg = LoadConfig(cfgPath.wstring(), repoBin.wstring());
    assert(repoCfg.engineDistDir == (repoDir / L"engine" / L"dist-studio").lexically_normal().wstring());
    assert(repoCfg.engineProdDir == (repoDir / L"engine" / L"dist").lexically_normal().wstring());
    assert(repoCfg.templateDir == (repoDir / L"engine" / L"templates").lexically_normal().wstring());
    assert(repoCfg.shittimAssetsDir == (repoDir / L"assets" / L"shittim").lexically_normal().wstring());

    // Native D3D11 player exe resolution: portable -> dev -> empty (WebView2 fallback)
    const fs::path fakePlayerBin = tmp / L"fake_player_bin";
    const fs::path fakePortablePlayer = fakePlayerBin / L"player" / L"ba_l2d_windows.exe";
    const fs::path fakeDevPlayer = tmp / L"fake_dev_player" / L"ba_l2d_windows.exe";
    const fs::path missingDevPlayer = tmp / L"nonexistent_dev_player" / L"ba_l2d_windows.exe";
    fs::create_directories(fakePortablePlayer.parent_path(), ec);
    fs::create_directories(fakeDevPlayer.parent_path(), ec);
    std::ofstream(fakePortablePlayer) << "exe";
    std::ofstream(fakeDevPlayer) << "exe";
    assert(ResolveNativePlayerExe(fakePlayerBin.wstring(), fakeDevPlayer.wstring()) ==
           fakePortablePlayer.lexically_normal().wstring());
    assert(ResolveNativePlayerExe(isolatedExeDir.wstring(), fakeDevPlayer.wstring()) ==
           fakeDevPlayer.lexically_normal().wstring());
    assert(ResolveNativePlayerExe(isolatedExeDir.wstring(), missingDevPlayer.wstring()).empty());
  }

  // Milestone 4: ProjectProperties tests
  {
    const fs::path p4Dir = tmp / L"m4_char";
    const fs::path settingsPath = tmp / L"m4_settings.json";
    fs::create_directories(p4Dir, ec);
    std::ofstream(p4Dir / L"project.json") << R"({
      "general": {
        "properties": {
          "schemecolor": { "order": 0, "type": "color", "value": "0 0 0" },
          "pp_panini": { "order": 516, "index": 2, "type": "bool", "text": "Panini", "condition": "pp_expand.value == true", "value": false },
          "sec_pp": { "order": 500, "index": 0, "type": "text", "text": "── Effects ──" },
          "pp_expand": { "order": 510, "index": 1, "type": "bool", "text": "Expand", "value": false },
          "l2d_scale": { "order": 301, "index": 0, "type": "slider", "text": "Scale", "min": 0.5, "max": 2.0, "step": 0.01, "value": 0.8 }
        }
      }
    })";

    auto props = LoadProjectProperties(p4Dir, {}, settingsPath.wstring());
    assert(props.size() == 4);  // schemecolor skipped
    assert(props[0].key == "l2d_scale");
    assert(props[1].key == "sec_pp");
    assert(props[2].key == "pp_expand");
    assert(props[3].key == "pp_panini");
    assert(!EvaluateCondition(props[3].condition, props));

    props[2].currentValue = true;
    assert(EvaluateCondition(props[3].condition, props));

    const std::string cKey = MakeCharacterKey(p4Dir);
    assert(SaveCharacterPropertyOverrides(cKey, {{"pp_expand", true}, {"l2d_scale", 1.25}}, settingsPath.wstring()));
    auto merged = LoadProjectProperties(p4Dir, {}, settingsPath.wstring());
    assert(merged[0].currentValue.get<double>() == 1.25);
    assert(merged[2].currentValue.get<bool>() == true);
    assert(EvaluateCondition(merged[3].condition, merged));

    const json payload = BuildWePropertiesPayload(merged);
    assert(!payload.contains("sec_pp"));
    assert(payload["l2d_scale"]["value"].get<double>() == 1.25);
    assert(payload["pp_expand"]["value"].get<bool>() == true);

    assert(ResetCharacterPropertyOverrides(cKey, settingsPath.wstring()));
    auto reset = LoadProjectProperties(p4Dir, {}, settingsPath.wstring());
    assert(reset[0].currentValue.get<double>() == 0.8);
    assert(reset[2].currentValue.get<bool>() == false);

    assert(ColorRefToWeColor(WeColorToColorRef("1.0 0.0 0.5")) == "1.000 0.000 0.502");

    // Non-destructive template property merge (LoadProjectProperties + exportToWallpaperEngine)
    const fs::path legacyDir = tmp / L"legacy_char";
    const fs::path mergeTplDir = tmp / L"merge_tpl";
    fs::create_directories(legacyDir, ec);
    fs::create_directories(mergeTplDir, ec);
    std::ofstream(legacyDir / L"project.json") << R"({
      "title": "Legacy Char",
      "workshopid": "777",
      "general": {
        "properties": {
          "eco_mode": { "order": 103, "index": 3, "type": "bool", "text": "Eco", "value": true },
          "bgm_volume": { "order": 201, "index": 5, "type": "slider", "text": "BGM", "min": 0, "max": 100, "step": 1, "value": 25 }
        }
      }
    })";
    std::ofstream(mergeTplDir / L"project.json") << R"({
      "general": {
        "properties": {
          "eco_mode": { "order": 103, "index": 3, "type": "bool", "text": "Eco Default", "value": false },
          "show_fps": { "order": 104, "index": 4, "type": "bool", "text": "Show FPS Counter", "value": false }
        }
      }
    })";
    auto mergedLegacy = LoadProjectProperties(legacyDir, mergeTplDir, settingsPath.wstring());
    assert(mergedLegacy.size() == 3);
    assert(mergedLegacy[0].key == "eco_mode" && mergedLegacy[0].defaultValue.get<bool>() == true);
    assert(mergedLegacy[1].key == "show_fps" && mergedLegacy[1].defaultValue.get<bool>() == false);
    assert(mergedLegacy[2].key == "bgm_volume" && mergedLegacy[2].defaultValue.get<int>() == 25);

    ExportOptions mergeExp;
    mergeExp.sourceCharDir = legacyDir;
    mergeExp.weMyProjectsDir = weDir;
    mergeExp.engineProdDir = engDir;
    mergeExp.templateDir = mergeTplDir;
    mergeExp.targetFolderName = L"legacy_exported";
    mergeExp.title = "Legacy Char";
    mergeExp.preserveWorkshopId = true;
    const auto mRes = exportToWallpaperEngine(mergeExp);
    assert(mRes.ok);
    {
      json pj = json::parse(std::ifstream(mRes.targetDir / L"project.json"));
      assert(pj["workshopid"] == "777" && pj["title"] == "Legacy Char");
      assert(pj["general"]["properties"]["eco_mode"]["value"].get<bool>() == true);
      assert(pj["general"]["properties"].contains("show_fps"));
      assert(pj["general"]["properties"]["show_fps"]["value"].get<bool>() == false);
    }

    // First-run empty library & plug-and-play default lobbies folder checks
    const fs::path missingCfg = tmp / L"nonexistent_first_run_config.json";
    StudioConfig firstCfg = LoadConfig(missingCfg.wstring(), tmp.wstring());
    const std::wstring expectedLobbies = GetDefaultLobbiesDir();
    assert(!expectedLobbies.empty());
    assert(firstCfg.weMyProjectsDir == expectedLobbies);
    assert(fs::is_directory(fs::path(firstCfg.weMyProjectsDir), ec));
    assert(firstCfg.weWorkshopDir.empty());
    assert(firstCfg.uiTheme == "arona");
    assert(ScanLibrary({}).empty());

    auto checkUi = [](bool ok, const char* expr) {
      if (!ok) {
        std::fprintf(stderr, "smoke_test failed: %s\n", expr);
        std::abort();
      }
    };
    firstCfg.uiTheme = "plana";
    firstCfg.weMyProjectsDir = (tmp / L"custom_projects").wstring();
    firstCfg.uiPrefs["shittim_theme"] = "plana";
    firstCfg.uiPrefs["shittim_bgm_vol"] = "0.5";
    firstCfg.uiPrefs["ba_grid_dens"] = "lg";
    const bool savedCfg = SaveConfig(firstCfg, missingCfg.wstring());
    checkUi(savedCfg, "SaveConfig(firstCfg)");
    StudioConfig reloaded = LoadConfig(missingCfg.wstring(), tmp.wstring());
    checkUi(reloaded.uiTheme == "plana", "reloaded.uiTheme == plana");
    checkUi(reloaded.weMyProjectsDir == (tmp / L"custom_projects").wstring(), "reloaded.weMyProjectsDir");
    checkUi(reloaded.uiPrefs.size() == 3, "reloaded.uiPrefs.size() == 3");
    checkUi(reloaded.uiPrefs["shittim_theme"] == "plana", "uiPrefs[shittim_theme]");
    checkUi(reloaded.uiPrefs["shittim_bgm_vol"] == "0.5", "uiPrefs[shittim_bgm_vol]");
    checkUi(reloaded.uiPrefs["ba_grid_dens"] == "lg", "uiPrefs[ba_grid_dens]");

    // uiPrefs allowlist & value-type sanitization on LoadConfig
    {
      json rawCfg = json::parse(std::ifstream(missingCfg));
      rawCfg["uiPrefs"]["unknown_pref"] = "should_drop";
      rawCfg["uiPrefs"]["shittim_click_fx"] = true;  // non-string -> drop
      rawCfg["uiPrefs"]["shittim_clean_ui"] = std::string(200, 'x');  // >128 bytes -> drop
      rawCfg["uiPrefs"]["shittim_subtitle_style"] = "pill";
      std::ofstream(missingCfg) << rawCfg.dump(2);
      StudioConfig filtered = LoadConfig(missingCfg.wstring(), tmp.wstring());
      checkUi(filtered.uiPrefs.count("unknown_pref") == 0, "drop unknown_pref");
      checkUi(filtered.uiPrefs.count("shittim_click_fx") == 0, "drop non-string");
      checkUi(filtered.uiPrefs.count("shittim_clean_ui") == 0, "drop >128B value");
      checkUi(filtered.uiPrefs["shittim_subtitle_style"] == "pill", "keep shittim_subtitle_style");
      checkUi(filtered.uiPrefs["shittim_theme"] == "plana", "keep shittim_theme");
    }

    // Empty weMyProjectsDir export rejection
    ExportOptions emptyExp;
    emptyExp.sourceCharDir = legacyDir;
    emptyExp.weMyProjectsDir.clear();
    emptyExp.engineProdDir = engDir;
    emptyExp.templateDir = mergeTplDir;
    emptyExp.targetFolderName = L"valid_name";
    assert(!exportToWallpaperEngine(emptyExp).ok);

    // Built-in Shittim export rejection & speech bubble export seeding + compound EvaluateCondition
    {
      ExportOptions shittimExp = mergeExp;
      shittimExp.sourceCharDir = L"shittim://arona";
      assert(!exportToWallpaperEngine(shittimExp).ok);
      shittimExp.sourceCharDir = L"shittim://plana";
      assert(!exportToWallpaperEngine(shittimExp).ok);

      const fs::path bTplDir = tmp / L"bubble_tpl";
      fs::create_directories(bTplDir, ec);
      std::ofstream(bTplDir / L"project.json") << R"({
        "general": {
          "properties": {
            "subtitle_show": { "order": 401, "type": "bool", "value": true },
            "subtitle_display_mode": { "order": 402, "type": "combo", "condition": "subtitle_show.value == true", "value": "bubble" },
            "bubble_tail": { "order": 403, "type": "combo", "condition": "subtitle_show.value == true && subtitle_display_mode.value == 'bubble'", "value": "auto" },
            "bubble_offset_x": { "order": 404, "type": "slider", "min": -600, "max": 600, "step": 1, "condition": "subtitle_show.value == true && subtitle_display_mode.value == 'bubble'", "value": 0 },
            "bubble_offset_y": { "order": 405, "type": "slider", "min": -400, "max": 400, "step": 1, "condition": "subtitle_show.value == true && subtitle_display_mode.value == 'bubble'", "value": 0 },
            "subtitle_size": { "order": 406, "type": "slider", "min": 12, "max": 48, "step": 1, "condition": "subtitle_show.value == true && subtitle_display_mode.value == 'memorial'", "value": 30 }
          }
        }
      })";
      auto bProps = LoadProjectProperties(legacyDir, bTplDir, settingsPath.wstring());
      checkUi(EvaluateCondition("subtitle_show.value == true && subtitle_display_mode.value == 'bubble'", bProps), "bubble cond true");
      checkUi(!EvaluateCondition("subtitle_show.value == true && subtitle_display_mode.value == 'memorial'", bProps), "memorial cond false");

      const std::string legacyKey = MakeCharacterKey(legacyDir);
      checkUi(SaveCharacterPropertyOverrides(legacyKey, {{"subtitle_display_mode", "memorial"}, {"bubble_tail", "right"}, {"bubble_offset_x", -120}, {"bubble_offset_y", 85}}, settingsPath.wstring()), "save bubble overrides");
      auto bMerged = LoadProjectProperties(legacyDir, {}, settingsPath.wstring());
      const json bPayload = BuildWePropertiesPayload(bMerged);
      checkUi(bPayload["subtitle_display_mode"]["value"] == "memorial", "subtitle_display_mode preserved without template");
      checkUi(bPayload["bubble_tail"]["value"] == "right", "bubble_tail preserved without template");
      checkUi(bPayload["bubble_offset_x"]["value"] == -120, "bubble_offset_x preserved");
      checkUi(bPayload["bubble_offset_y"]["value"] == 85, "bubble_offset_y preserved");

      // Per-character subtitle_display_mode override wins over global default on export seeding
      const json savedOv = LoadCharacterPropertyOverrides(legacyKey, settingsPath.wstring());
      const std::string resolvedSeedMode =
          (savedOv.contains("subtitle_display_mode") && savedOv["subtitle_display_mode"].is_string())
              ? (savedOv["subtitle_display_mode"].get<std::string>() == "memorial" ? "memorial" : "bubble")
              : "bubble";
      ExportOptions bExp = mergeExp;
      bExp.templateDir = bTplDir;
      bExp.targetFolderName = L"bubble_seeded";
      bExp.subtitleDisplayMode = resolvedSeedMode;
      bExp.bubbleTail = "left";
      bExp.bubbleOffsetX = 900;   // clamped to 600
      bExp.bubbleOffsetY = -500;  // clamped to -400
      const auto bRes = exportToWallpaperEngine(bExp);
      checkUi(bRes.ok, "bubble seeded export ok");
      json bpj = json::parse(std::ifstream(bRes.targetDir / L"project.json"));
      checkUi(bpj["general"]["properties"]["subtitle_display_mode"]["value"] == "memorial", "seeded mode");
      checkUi(bpj["general"]["properties"]["bubble_tail"]["value"] == "left", "seeded tail");
      checkUi(bpj["general"]["properties"]["bubble_offset_x"]["value"] == 600, "seeded clamped X");
      checkUi(bpj["general"]["properties"]["bubble_offset_y"]["value"] == -400, "seeded clamped Y");
    }

    // IsSafeFolderName hardening (trailing dots/spaces, control chars, reserved Win32 names)
    assert(IsSafeFolderName(L"arona_l2d"));
    assert(!IsSafeFolderName(L""));
    assert(!IsSafeFolderName(L"."));
    assert(!IsSafeFolderName(L".."));
    assert(!IsSafeFolderName(L"char."));
    assert(!IsSafeFolderName(L"char "));
    assert(!IsSafeFolderName(L"a:b"));
    assert(!IsSafeFolderName(L"CON"));
    assert(!IsSafeFolderName(L"nul.txt"));
    assert(!IsSafeFolderName(L"COM1"));
    assert(!IsSafeFolderName(L"LPT9"));
    assert(!IsSafeFolderName(std::wstring(1, static_cast<wchar_t>(0x07)) + L"bad"));

    // UTF-8 <-> Wide CJK round-trip
    const std::string cjk = "\xE3\x82\xA2\xE3\x83\xAD\xE3\x83\x8A_\xE3\x83\x97\xE3\x83\xA9\xE3\x83\x8A";
    assert(WideToUtf8(Utf8ToWide(cjk)) == cjk);

    // Shittim Chest sentinel path helpers
    checkUi(IsShittimWallpaperPath(L"shittim://arona"), "IsShittimWallpaperPath(arona)");
    checkUi(IsShittimWallpaperPath(L"shittim://plana"), "IsShittimWallpaperPath(plana)");
    checkUi(IsShittimWallpaperPath(L"SHITTIM://ARONA"), "IsShittimWallpaperPath(ARONA)");
    checkUi(IsShittimWallpaperPath(L"Shittim://Plana"), "IsShittimWallpaperPath(Plana)");
    checkUi(!IsShittimWallpaperPath(L""), "IsShittimWallpaperPath(empty)");
    checkUi(!IsShittimWallpaperPath(L"shittim://other"), "IsShittimWallpaperPath(other)");
    checkUi(!IsShittimWallpaperPath(L"C:\\we\\myprojects\\arona"), "IsShittimWallpaperPath(fs path)");
    checkUi(ShittimThemeFromPath(L"shittim://arona") == "arona", "ShittimThemeFromPath(arona)");
    checkUi(ShittimThemeFromPath(L"SHITTIM://PLANA") == "plana", "ShittimThemeFromPath(PLANA)");
    checkUi(ShittimThemeFromPath(L"C:\\we\\myprojects\\arona").empty(), "ShittimThemeFromPath(fs path)");
    checkUi(IsAllowedUiPrefKey("shittim_wallpaper_sub_mode"), "IsAllowedUiPrefKey(shittim_wallpaper_sub_mode)");

    // Native ClickFX overlay shader path resolution & client-coordinate mapping
    auto check = [](bool ok, const char* expr) {
      if (!ok) {
        std::fprintf(stderr, "smoke_test failed: %s\n", expr);
        std::abort();
      }
    };
    const fs::path fxPortable = tmp / L"fx_portable";
    fs::create_directories(fxPortable / L"shaders", ec);
    {
      std::ofstream(fxPortable / L"shaders" / L"click_fx_d3d11.hlsl") << "// portable";
    }
    check(studio::clickfx::ResolveShaderPath(fxPortable) ==
              (fxPortable / L"shaders" / L"click_fx_d3d11.hlsl"),
          "portable shader path");

    const fs::path fxRepo = tmp / L"fx_repo";
    const fs::path fxRepoExe = fxRepo / L"studio" / L"build" / L"Release";
    fs::create_directories(fxRepo / L"player" / L"shaders", ec);
    fs::create_directories(fxRepoExe, ec);
    {
      std::ofstream(fxRepo / L"player" / L"shaders" / L"click_fx_d3d11.hlsl") << "// repo";
    }
    check(studio::clickfx::ResolveShaderPath(fxRepoExe) ==
              (fxRepo / L"player" / L"shaders" / L"click_fx_d3d11.hlsl"),
          "repo shader path");

    const fs::path fxMissing = tmp / L"fx_missing";
    fs::create_directories(fxMissing, ec);
    check(studio::clickfx::ResolveShaderPath(fxMissing).empty(), "missing shader fallback");

#ifdef _WIN32
    const RECT clientRc{100, 200, 1100, 800};
    check(studio::clickfx::IsScreenPointInClientRect(clientRc, POINT{100, 200}), "client top-left");
    check(studio::clickfx::IsScreenPointInClientRect(clientRc, POINT{1099, 799}), "client bottom-right");
    check(!studio::clickfx::IsScreenPointInClientRect(clientRc, POINT{99, 200}), "outside left");
    check(!studio::clickfx::IsScreenPointInClientRect(clientRc, POINT{1100, 799}), "outside right");
    check(!studio::clickfx::IsScreenPointInClientRect(RECT{10, 10, 10, 20}, POINT{10, 15}), "empty rect");
    float cx = -1.0f;
    float cy = -1.0f;
    check(studio::clickfx::MapScreenToClientPoint(clientRc, POINT{250, 350}, cx, cy), "map client");
    check(cx == 150.0f && cy == 150.0f, "mapped coords");
    check(!studio::clickfx::MapScreenToClientPoint(RECT{0, 0, 0, 0}, POINT{0, 0}, cx, cy), "map empty");
#endif
  }

  fs::remove_all(tmp, ec);
  std::puts("studio_tests: ALL PASSED");
  return 0;
}
