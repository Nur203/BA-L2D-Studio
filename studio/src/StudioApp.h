#pragma once

#include <windows.h>
#include <shellapi.h>
#include <wrl.h>
#include <WebView2.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "LibraryScanner.h"
#include "StudioClickFxOverlay.h"
#include "WallpaperHost.h"

class StudioApp {
 public:
  StudioApp() = default;
  ~StudioApp();

  int Run(HINSTANCE hInstance, int nCmdShow, bool launchedOnStartup = false);

 private:
  enum class ViewMode { Library, Studio };

  static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

  void Layout();
  void SyncViewportRect(bool sendIpc);
  void InitWebView();
  void InitDevWebView();
  void RevealMainWindowIfNeeded();
  void StartInitialLibraryScanAsync();
  void ConfigureWebView(ICoreWebView2* wv, bool isDev);
  void PostJson(ICoreWebView2* target, const nlohmann::json& msg);
  void BeginViewportRevealWatch();
  void FinishViewportReveal();
  void RefreshLibrary(const std::wstring& selectPath = {});
  void SelectCharacter(int charIdx);
  void SelectCharacterByPath(const std::wstring& fullPath);
  void SelectInitialCharacter();
  void SwitchToLibrary();
  void SwitchToStudio(int charIdx);
  void ReloadViewport();
  bool IsStudioViewportAlive() const;
  bool StartStudioViewport(const std::filesystem::path& charDir);
  void StopStudioViewport(bool async = false);
  bool SendViewportIpc(const nlohmann::json& cmd, nlohmann::json& outReply,
                       DWORD connectTimeoutMs, DWORD readTimeoutMs);
  void StartDevIpcWorker();
  void StopDevIpcWorker();
  nlohmann::json HandleDevReadJson(const std::string& relPath) const;
  void OpenCharacterFolder(int charIdx);
  void StartWallpaperForIndex(int charIdx);
  void StopWallpaper();
  void OnOpenSettings(const std::filesystem::path& charDirOverride = {});
  void ApplyPropertiesToViews(const std::filesystem::path& charDir, const std::string& jsonPayload);

  void PushLibraryData();
  void PushWallpaperState();
  void PushCharProperties(int charIdx);
  void UpdateStudioOverlayState();
  void SendToast(const std::string& message, const std::string& kind = "info");
  std::filesystem::path FindCharacterPreviewFile(const CharacterEntry& ch) const;

  void InitTrayIcon();
  void RemoveTrayIcon();
  void ShowTrayMenu();
  void ShowStudioWindow();
  void ApplyFullscreen(bool enabled);
  void RefreshFullscreenDwm();
  void SyncFullscreenWallpaperPause();
  void FinalizeHideToTray();
  void DestroyStudioWebView();
  void SyncPlaybackPolicyToHost();
  std::filesystem::path ResolveShittimDir() const;
  void SyncShittimSettingsToHost();
  void ExitApp();

  void HandleWebResourceRequested(ICoreWebView2WebResourceRequestedEventArgs* args);
  void HandleWebMessage(ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args);

  HWND m_hwnd = nullptr;

  NOTIFYICONDATAW m_trayIcon{};
  bool m_trayAdded = false;
  UINT m_wmTaskbarCreated = 0;
  UINT m_wmActivateExisting = 0;
  bool m_exiting = false;
  bool m_openExportOnLibraryReady = false;
  bool m_openSettingsOnLibraryReady = false;
  bool m_isFullscreen = false;
  bool m_fullscreenPauseApplied = false;
  bool m_pausedByFullscreen = false;
  WINDOWPLACEMENT m_savedPlacement{sizeof(WINDOWPLACEMENT)};
  ViewMode m_viewMode = ViewMode::Library;
  WallpaperHost m_wallpaperHost;
  StudioClickFxOverlay m_clickFxOverlay;

  struct StudioViewportSession {
    HANDLE job = nullptr;
    HANDLE process = nullptr;
    DWORD pid = 0;
    HWND childHwnd = nullptr;
    HANDLE pipe = INVALID_HANDLE_VALUE;
    std::wstring pipeName;
    uint32_t seq = 0;
    std::mutex ioMutex;
  };
  StudioViewportSession m_viewport;
  int m_devPanelWidth = 424;
  int m_devTopBarHeight = 42;
  int m_devTimelineHeight = 72;
  bool m_devUiOpen = true;
  bool m_inSizeMove = false;
  bool m_viewportRevealPending = false;
  bool m_devOverlayReady = false;
  bool m_devHoldReady = false;
  uint64_t m_devHoldToken = 0;
  ULONGLONG m_devHoldReadyTick = 0;
  std::string m_uiTheme = "arona";
  ULONGLONG m_viewportRevealStartTick = 0;
  static constexpr UINT_PTR kTimerViewportResize = 42;
  static constexpr UINT_PTR kTimerViewportReveal = 43;
  static constexpr UINT_PTR kTimerViewportShow = 44;
  static constexpr UINT_PTR kTimerBootShowFallback = 45;
  static constexpr UINT_PTR kTimerDevPrewarm = 46;
  int m_initialCmdShow = SW_SHOW;
  bool m_initialBootPending = true;
  bool m_windowShown = false;
  bool m_libraryReady = false;
  bool m_uiReady = false;
  bool m_libWebViewNavigatedAway = false;
  int m_pendingStudioCharIdx = -1;
  uint64_t m_webviewGen = 0;
  std::mutex m_scanMutex;
  std::vector<CharacterEntry> m_scannedChars;
  std::thread m_scanThread;
  bool m_scanInFlight = false;
  bool m_rescanQueued = false;
  std::wstring m_pendingSelectPath;

  HBRUSH m_bgBrush = nullptr;

  Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
  Microsoft::WRL::ComPtr<ICoreWebView2> m_webview;
  HWND m_libHostHwnd = nullptr;
  HWND m_devHostHwnd = nullptr;
  Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_devController;
  Microsoft::WRL::ComPtr<ICoreWebView2> m_devWebview;
  Microsoft::WRL::ComPtr<ICoreWebView2Environment> m_env;

  StudioConfig m_config;
  std::vector<CharacterEntry> m_allChars;
  std::filesystem::path m_activeCharDir;
  int m_selectedIndex = -1;
  bool m_webviewSuspended = false;
  bool m_devWebviewSuspended = false;
  HPOWERNOTIFY m_powerNotify = nullptr;
  bool m_displayAsleep = false;
  bool m_sessionLocked = false;
  std::atomic<bool> m_importRunning{false};
  std::atomic<bool> m_importCancel{false};
  std::thread m_importThread;
  std::atomic<bool> m_updaterRunning{false};
  bool m_updaterSilent = false;
  std::thread m_updaterThread;

  struct DevIpcJob {
    nlohmann::json idVal;
    nlohmann::json payload;
    bool isDevTarget = true;
    bool isPoll = false;
  };
  struct DevIpcResult {
    nlohmann::json idVal;
    nlohmann::json reply;
    bool isDevTarget = true;
    bool isPoll = false;
  };
  std::mutex m_devIpcMutex;
  std::condition_variable m_devIpcCv;
  std::deque<DevIpcJob> m_devIpcQueue;
  std::deque<DevIpcResult> m_devIpcResults;
  bool m_devIpcStop = false;
  std::thread m_devIpcThread;
};
