#pragma once

#ifndef _WIN32

#include <sys/types.h>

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

class LinuxWallpaperHost {
 public:
  LinuxWallpaperHost() = default;
  ~LinuxWallpaperHost();

  LinuxWallpaperHost(const LinuxWallpaperHost&) = delete;
  LinuxWallpaperHost& operator=(const LinuxWallpaperHost&) = delete;

  bool Start(const std::filesystem::path& engineProdDir,
             const std::filesystem::path& templateDir,
             const std::filesystem::path& characterDir,
             int fps,
             bool muted,
             bool preferDiscreteGpu = false);
  void Stop();
  void SwitchCharacter(const std::filesystem::path& characterDir);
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

  static std::filesystem::path ResolveLinuxPlayerExe(
      const std::filesystem::path& exeDirOverride = {});
  static bool IsSystemOnBattery();

 private:
  bool SpawnProcess(const std::filesystem::path& playerExe,
                    const std::filesystem::path& characterDir,
                    int fps,
                    bool muted,
                    bool preferDiscreteGpu);
  void TerminateProcess();
  bool IsProcessAlive() const;
  bool ConnectSocket(int timeoutMs);
  void CloseSocket();
  void DrainSocket();
  bool SendJsonLine(const std::string& jsonLine,
                    int connectTimeoutMs,
                    int waitReplyMs = 0,
                    std::string* replyOut = nullptr);

  bool m_running = false;
  bool m_autoStopped = false;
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

  mutable pid_t m_pid = -1;
  int m_sockFd = -1;
  std::string m_socketPath;
  std::filesystem::path m_playerExe;
  std::filesystem::path m_engineProdDir;
  std::filesystem::path m_templateDir;
  std::filesystem::path m_charDir;
};

#endif  // !_WIN32
