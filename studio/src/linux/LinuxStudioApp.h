#pragma once

#ifndef _WIN32

#include <gtk/gtk.h>
#include <webkit/webkit.h>

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "LibraryScanner.h"
#include "linux/LinuxWallpaperHost.h"

class LinuxStudioApp {
 public:
  LinuxStudioApp() = default;
  ~LinuxStudioApp();

  LinuxStudioApp(const LinuxStudioApp&) = delete;
  LinuxStudioApp& operator=(const LinuxStudioApp&) = delete;

  int Run(int argc, char** argv);

 private:
  enum class ViewMode { Library, Studio };

  static void OnActivate(GtkApplication* app, gpointer userData);
  static void OnWindowDestroy(GtkWidget* widget, gpointer userData);
  static void OnUriSchemeRequest(WebKitURISchemeRequest* request, gpointer userData);
  static void OnScriptMessage(WebKitUserContentManager* manager, JSCValue* value, gpointer userData);
  static gboolean OnPolicyTimer(gpointer userData);

  void BuildWindow(GtkApplication* app);
  void ConfigureWebView();
  void HandleUriSchemeRequest(WebKitURISchemeRequest* request);
  void HandleWebMessage(const nlohmann::json& msg);

  void PostJson(const nlohmann::json& msg);
  void EvalJs(const std::string& js);
  void SendToast(const std::string& message, const std::string& kind = "info");

  void ResolveLinuxDefaults();
  void SyncPlaybackPolicyToHost();
  void RefreshLibrary();
  void SelectInitialCharacter();
  void SelectCharacter(int charIdx);
  void SelectCharacterByPath(const std::wstring& fullPath);
  void SwitchToLibrary();
  void SwitchToStudio(int charIdx);
  bool IsStudioViewportAlive() const;
  bool StartStudioViewport(const std::filesystem::path& charDir);
  void StopStudioViewport();
  bool SendViewportIpc(const nlohmann::json& cmd, nlohmann::json& outReply,
                       int connectTimeoutMs, int readTimeoutMs);
  nlohmann::json HandleDevReadJson(const std::string& relPath) const;
  void PushLibraryData();
  void PushWallpaperState();
  void PushCharProperties(int charIdx);
  void UpdateStudioOverlayState();
  void StartWallpaperForIndex(int charIdx, const std::filesystem::path& explicitDir = {});
  void StopWallpaper();
  void ApplyPropertiesToViews(const std::filesystem::path& charDir, const std::string& jsonPayload);
  void ApplyFullscreen(bool enabled);
  void OpenPathInFileManager(const std::filesystem::path& target);

  std::filesystem::path FindCharacterPreviewFile(const CharacterEntry& ch) const;

  GtkApplication* m_app = nullptr;
  GtkWindow* m_window = nullptr;
  WebKitWebView* m_webView = nullptr;
  guint m_policyTimerId = 0;

  StudioConfig m_config;
  std::vector<CharacterEntry> m_allChars;
  int m_selectedIndex = -1;
  std::filesystem::path m_activeCharDir;
  ViewMode m_viewMode = ViewMode::Library;
  std::string m_uiTheme = "arona";
  bool m_isFullscreen = false;
  bool m_openExportOnLibraryReady = false;
  bool m_schemeRegistered = false;

  LinuxWallpaperHost m_wallpaperHost;

  struct StudioViewportSession {
    mutable pid_t pid = -1;
    int sockFd = -1;
    std::string socketPath;
    uint32_t seq = 0;
    std::mutex ioMutex;
  };
  StudioViewportSession m_viewport;
};

#endif  // !_WIN32
