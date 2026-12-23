#pragma once

#include <windows.h>
#include <wrl.h>
#include <WebView2.h>

#include <filesystem>
#include <string>

struct WallpaperPlaybackPolicy {
  std::string otherFocused = "keep_running";       // keep_running, mute, pause
  std::string otherMaximized = "pause";            // keep_running, mute, pause, stop
  std::string otherFullscreen = "pause";           // keep_running, mute, pause, stop
  std::string otherPlayingAudio = "keep_running";  // keep_running, mute, pause
  std::string displayAsleep = "stop";              // keep_running, pause, stop
  std::string onBattery = "keep_running";          // keep_running, pause, stop
};

class WallpaperHost {
 public:
  WallpaperHost() = default;
  ~WallpaperHost();

  bool Start(HINSTANCE hInstance,
             const std::filesystem::path& engineProdDir,
             const std::filesystem::path& templateDir,
             const std::filesystem::path& characterDir,
             int fps,
             bool muted,
             bool preferDiscreteGpu,
             HWND studioHwnd);
  void Stop();
  bool SwitchCharacter(const std::filesystem::path& characterDir);
  void SetManualPaused(bool paused);
  void SetMuted(bool muted);
  void SetFps(int fps);
  void SetPlaybackPolicy(const WallpaperPlaybackPolicy& policy);
  void EvaluatePlaybackPolicy(bool displayAsleep, bool sessionLocked);
  void applyUserProperties(const std::string& jsonPayload);

  bool IsRunning() const;
  bool IsAutoStopped() const { return m_autoStopped; }
  bool IsManualPaused() const { return m_manualPaused; }
  bool IsEffectivelyPaused() const { return m_manualPaused || m_autoPaused || m_sessionLocked; }
  bool IsMuted() const { return m_muted; }
  int GetFps() const { return m_fps; }
  const std::filesystem::path& GetCharacterDir() const { return m_charDir; }

 private:
  static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  static LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wp, LPARAM lp);

  bool StartNative(const std::filesystem::path& playerExe,
                   const std::filesystem::path& templateDir,
                   const std::filesystem::path& characterDir,
                   int fps,
                   bool muted,
                   bool preferDiscreteGpu,
                   HWND studioHwnd);
  void StopNative();
  bool IsNativeProcessAlive() const;
  bool ConnectNativePipe(DWORD timeoutMs);
  void CloseNativePipe();
  void DrainNativePipe();
  bool SendNativeJsonLine(const std::string& jsonLine, DWORD connectTimeoutMs, DWORD waitReplyMs = 0, std::string* outReply = nullptr, const char* expectedCmd = nullptr);

  bool AttachToDesktop();
  void InitWebView();
  void ConfigureWebView();
  void HandleWebResourceRequested(ICoreWebView2WebResourceRequestedEventArgs* args);
  void SyncPageState();
  void ApplyEffectivePause();
  void HandleMouseMessage(WPARAM wp, int screenX, int screenY);
  bool IsPointOnDesktop(POINT pt) const;

  static WallpaperHost* s_activeInstance;

  bool m_running = false;
  bool m_nativeMode = false;
  bool m_autoStopped = false;
  std::wstring m_nativeExe;
  HANDLE m_nativeJob = nullptr;
  HANDLE m_nativeProcess = nullptr;
  DWORD m_nativePid = 0;
  HANDLE m_nativePipe = INVALID_HANDLE_VALUE;
  std::wstring m_nativePipeName;
  bool m_manualPaused = false;
  bool m_autoPaused = false;
  bool m_sessionLocked = false;
  bool m_displayAsleep = false;
  bool m_lastEffectivePaused = false;
  bool m_muted = false;
  bool m_autoMuted = false;
  bool m_lastEffectiveMuted = false;
  bool m_preferDiscreteGpu = false;
  int m_fps = 30;
  WallpaperPlaybackPolicy m_policy;
  ULONGLONG m_lastOtherAudioTick = 0;
  bool m_draggingOnDesktop = false;
  ULONGLONG m_lastMoveTick = 0;

  HWND m_hwnd = nullptr;
  HWND m_studioHwnd = nullptr;
  HHOOK m_mouseHook = nullptr;
  RECT m_monitorRect{};

  std::filesystem::path m_engineProdDir;
  std::filesystem::path m_templateDir;
  std::filesystem::path m_charDir;

  Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
  Microsoft::WRL::ComPtr<ICoreWebView2> m_webview;
  Microsoft::WRL::ComPtr<ICoreWebView2Environment> m_env;
};
