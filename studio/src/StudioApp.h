#pragma once

#include <windows.h>
#include <shellapi.h>
#include <wrl.h>
#include <WebView2.h>

#include <atomic>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "LibraryScanner.h"
#include "WallpaperHost.h"

class StudioApp {
 public:
  StudioApp() = default;
  ~StudioApp();

  int Run(HINSTANCE hInstance, int nCmdShow);

 private:
  enum class ViewMode { Library, Studio };

  static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

  void Layout();
  void InitWebView();
  void ConfigureWebView();
  void RefreshLibrary();
  void SelectCharacter(int charIdx);
  void SelectCharacterByPath(const std::wstring& fullPath);
  void SelectInitialCharacter();
  void SwitchToLibrary();
  void SwitchToStudio(int charIdx);
  void ReloadViewport();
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
  void DestroyStudioWebView();
  void SyncPlaybackPolicyToHost();
  void ExitApp();

  void HandleWebResourceRequested(ICoreWebView2WebResourceRequestedEventArgs* args);
  void HandleWebMessage(ICoreWebView2WebMessageReceivedEventArgs* args);

  HWND m_hwnd = nullptr;

  NOTIFYICONDATAW m_trayIcon{};
  bool m_trayAdded = false;
  bool m_exiting = false;
  bool m_openExportOnLibraryReady = false;
  bool m_openSettingsOnLibraryReady = false;
  bool m_isFullscreen = false;
  WINDOWPLACEMENT m_savedPlacement{sizeof(WINDOWPLACEMENT)};
  ViewMode m_viewMode = ViewMode::Library;
  WallpaperHost m_wallpaperHost;

  HBRUSH m_bgBrush = nullptr;

  Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
  Microsoft::WRL::ComPtr<ICoreWebView2> m_webview;
  Microsoft::WRL::ComPtr<ICoreWebView2Environment> m_env;

  StudioConfig m_config;
  std::vector<CharacterEntry> m_allChars;
  std::filesystem::path m_activeCharDir;
  int m_selectedIndex = -1;
  bool m_webviewSuspended = false;
  HPOWERNOTIFY m_powerNotify = nullptr;
  bool m_displayAsleep = false;
  bool m_sessionLocked = false;
  std::atomic<bool> m_importRunning{false};
  std::thread m_importThread;
};
