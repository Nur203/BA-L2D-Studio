#ifndef _WIN32

#include "linux/LinuxWallpaperHost.h"
#include "platform/StudioPlatform.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace {

int ActionRank(const std::string& action) {
  if (action == "stop") return 3;
  if (action == "pause") return 2;
  if (action == "mute") return 1;
  return 0;
}

std::string ReadTrimmedFirstLine(const fs::path& filePath) {
  std::ifstream f(filePath);
  if (!f) return {};
  std::string line;
  std::getline(f, line);
  while (!line.empty() &&
         (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' || line.back() == '\t')) {
    line.pop_back();
  }
  return line;
}

bool IsExecutableFile(const fs::path& p) {
  std::error_code ec;
  return fs::is_regular_file(p, ec) && !ec && ::access(p.c_str(), X_OK) == 0;
}

}  // namespace

LinuxWallpaperHost::~LinuxWallpaperHost() {
  Stop();
}

fs::path LinuxWallpaperHost::ResolveLinuxPlayerExe(const fs::path& exeDirOverride) {
  fs::path baseDir = exeDirOverride;
  if (baseDir.empty()) {
    const std::wstring wdir = studio::platform::GetExecutableDir();
    if (!wdir.empty()) baseDir = fs::path(studio::platform::WideToUtf8(wdir));
  }
  if (baseDir.empty()) return {};

  const std::vector<fs::path> candidates = {
      (baseDir / "ba_l2d_linux").lexically_normal(),
      (baseDir / "player" / "ba_l2d_linux").lexically_normal(),
      (baseDir / ".." / ".." / ".." / "player" / "build-linux" / "ba_l2d_linux").lexically_normal(),
      (baseDir / ".." / ".." / "player" / "build-linux" / "ba_l2d_linux").lexically_normal(),
  };
  for (const auto& cand : candidates) {
    if (IsExecutableFile(cand)) return cand;
  }
  return {};
}

bool LinuxWallpaperHost::IsSystemOnBattery() {
  const fs::path powerDir("/sys/class/power_supply");
  std::error_code ec;
  if (!fs::is_directory(powerDir, ec) || ec) return false;

  bool sawAc = false;
  bool anyAcOnline = false;
  bool anyBatDischarging = false;

  for (const auto& entry : fs::directory_iterator(powerDir, ec)) {
    if (ec) break;
    const std::string name = entry.path().filename().string();
    if (name.starts_with("AC") || name.starts_with("ACAD") || name.starts_with("ADP")) {
      const std::string online = ReadTrimmedFirstLine(entry.path() / "online");
      if (!online.empty()) {
        sawAc = true;
        if (online == "1") anyAcOnline = true;
      }
    } else if (name.starts_with("BAT")) {
      const std::string status = ReadTrimmedFirstLine(entry.path() / "status");
      if (status == "Discharging") anyBatDischarging = true;
    }
  }

  if (anyBatDischarging) return true;
  if (sawAc && !anyAcOnline) return true;
  return false;
}

bool LinuxWallpaperHost::IsRunning() const {
  return m_running && (m_autoStopped || IsProcessAlive());
}

bool LinuxWallpaperHost::IsProcessAlive() const {
  if (m_pid <= 0) return false;
  int status = 0;
  const pid_t r = ::waitpid(m_pid, &status, WNOHANG);
  if (r == 0) return true;
  if (r == m_pid) {
    m_pid = -1;
    return false;
  }
  if (r < 0 && errno == ECHILD) {
    m_pid = -1;
    return false;
  }
  return ::kill(m_pid, 0) == 0;
}

void LinuxWallpaperHost::CloseSocket() {
  if (m_sockFd >= 0) {
    ::close(m_sockFd);
    m_sockFd = -1;
  }
}

bool LinuxWallpaperHost::ConnectSocket(int timeoutMs) {
  if (m_sockFd >= 0) return true;
  if (m_socketPath.empty()) return false;

  sockaddr_un addr{};
  if (m_socketPath.size() >= sizeof(addr.sun_path)) return false;
  addr.sun_family = AF_UNIX;
  std::memcpy(addr.sun_path, m_socketPath.c_str(), m_socketPath.size() + 1);

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
  for (;;) {
    if (!IsProcessAlive()) return false;

    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;

    if (::connect(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == 0) {
      m_sockFd = fd;
      return true;
    }
    ::close(fd);

    if (std::chrono::steady_clock::now() >= deadline) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
}

void LinuxWallpaperHost::DrainSocket() {
  if (m_sockFd < 0) return;
  char buf[1024];
  for (;;) {
    pollfd pfd{m_sockFd, POLLIN, 0};
    if (::poll(&pfd, 1, 0) <= 0 || !(pfd.revents & POLLIN)) break;
    const ssize_t n = ::recv(m_sockFd, buf, sizeof(buf), MSG_DONTWAIT);
    if (n <= 0) break;
  }
}

bool LinuxWallpaperHost::SendJsonLine(const std::string& jsonLine,
                                      int connectTimeoutMs,
                                      int waitReplyMs,
                                      std::string* replyOut) {
  std::string line = jsonLine;
  if (line.empty() || line.back() != '\n') line.push_back('\n');

  for (int attempt = 0; attempt < 2; ++attempt) {
    if (!IsProcessAlive()) {
      CloseSocket();
      return false;
    }
    if (!ConnectSocket(connectTimeoutMs)) return false;
    DrainSocket();

    size_t sent = 0;
    bool writeOk = true;
    while (sent < line.size()) {
      const ssize_t n = ::send(m_sockFd, line.data() + sent, line.size() - sent, MSG_NOSIGNAL);
      if (n < 0) {
        if (errno == EINTR) continue;
        writeOk = false;
        break;
      }
      if (n == 0) {
        writeOk = false;
        break;
      }
      sent += static_cast<size_t>(n);
    }

    if (!writeOk) {
      CloseSocket();
      if (attempt == 0 && IsProcessAlive()) continue;
      return false;
    }

    if (waitReplyMs > 0) {
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitReplyMs);
      std::string reply;
      char buf[512];
      while (std::chrono::steady_clock::now() < deadline) {
        const auto remMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               deadline - std::chrono::steady_clock::now())
                               .count();
        if (remMs <= 0) break;
        pollfd pfd{m_sockFd, POLLIN, 0};
        const int pr = ::poll(&pfd, 1, static_cast<int>(remMs));
        if (pr <= 0) {
          if (pr < 0 && errno == EINTR) continue;
          break;
        }
        const ssize_t n = ::recv(m_sockFd, buf, sizeof(buf), 0);
        if (n <= 0) {
          if (n < 0 && errno == EINTR) continue;
          break;
        }
        reply.append(buf, static_cast<size_t>(n));
        if (reply.find('\n') != std::string::npos) break;
      }
      if (replyOut) *replyOut = std::move(reply);
    }
    return true;
  }
  return false;
}

bool LinuxWallpaperHost::SpawnProcess(const fs::path& playerExe,
                                      const fs::path& characterDir,
                                      int fps,
                                      bool muted,
                                      bool preferDiscreteGpu) {
  const char* runtimeDir = std::getenv("XDG_RUNTIME_DIR");
  const std::string sockBase = (runtimeDir && *runtimeDir) ? std::string(runtimeDir) : std::string("/tmp");
  m_socketPath = sockBase + "/ba-l2d-studio-" + std::to_string(static_cast<long>(::getpid())) + ".sock";
  ::unlink(m_socketPath.c_str());

  std::vector<std::string> args = {
      playerExe.string(),
      "--wallpaper",
      "--char",
      characterDir.string(),
      "--pipe",
      m_socketPath,
      "--fps",
      std::to_string(fps),
  };
  if (muted) {
    args.push_back("--muted");
    args.push_back("1");
  }
  args.push_back("--external-policy");
  if (preferDiscreteGpu) {
    args.push_back("--gpu");
    args.push_back("dgpu");
  }

  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (auto& a : args) argv.push_back(a.data());
  argv.push_back(nullptr);

  const pid_t pid = ::fork();
  if (pid < 0) {
    m_socketPath.clear();
    return false;
  }
  if (pid == 0) {
    ::execv(playerExe.c_str(), argv.data());
    ::_exit(127);
  }

  m_pid = pid;
  m_playerExe = playerExe;
  m_charDir = characterDir;
  m_fps = fps;
  m_muted = muted;
  m_autoMuted = false;
  m_lastEffectiveMuted = muted;
  m_preferDiscreteGpu = preferDiscreteGpu;
  m_manualPaused = false;
  m_autoPaused = false;
  m_sessionLocked = false;
  m_lastEffectivePaused = false;
  m_autoStopped = false;
  m_running = true;
  return true;
}

void LinuxWallpaperHost::TerminateProcess() {
  if (IsProcessAlive()) {
    SendJsonLine("{\"cmd\":\"quit\"}\n", 500, 250);
  }
  CloseSocket();

  if (m_pid > 0) {
    auto waitExited = [&](int timeoutMs) -> bool {
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
      while (std::chrono::steady_clock::now() < deadline) {
        int status = 0;
        const pid_t r = ::waitpid(m_pid, &status, WNOHANG);
        if (r == m_pid || (r < 0 && errno == ECHILD)) {
          m_pid = -1;
          return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
      }
      return false;
    };

    if (!waitExited(1200)) {
      ::kill(m_pid, SIGTERM);
      if (!waitExited(1000)) {
        ::kill(m_pid, SIGKILL);
        int status = 0;
        ::waitpid(m_pid, &status, 0);
        m_pid = -1;
      }
    }
  }

  if (!m_socketPath.empty()) {
    ::unlink(m_socketPath.c_str());
    m_socketPath.clear();
  }
}

bool LinuxWallpaperHost::Start(const fs::path& engineProdDir,
                               const fs::path& templateDir,
                               const fs::path& characterDir,
                               int fps,
                               bool muted,
                               bool preferDiscreteGpu) {
  m_engineProdDir = engineProdDir;
  m_templateDir = templateDir;

  if (m_running && !m_autoStopped && IsProcessAlive() && preferDiscreteGpu == m_preferDiscreteGpu) {
    SetFps(fps);
    SetMuted(muted);
    SwitchCharacter(characterDir);
    return true;
  }

  Stop();
  const fs::path exe = ResolveLinuxPlayerExe();
  if (exe.empty()) {
    std::fprintf(stderr, "[LinuxWallpaperHost] ba_l2d_linux executable not found.\n");
    return false;
  }

  if (!SpawnProcess(exe, characterDir, fps, muted, preferDiscreteGpu)) {
    return false;
  }

  // Probe status briefly so socket connection is primed if player is ready.
  std::string statusReply;
  SendJsonLine("{\"cmd\":\"status\"}\n", 1500, 250, &statusReply);
  return true;
}

void LinuxWallpaperHost::Stop() {
  TerminateProcess();
  m_running = false;
  m_autoStopped = false;
  m_manualPaused = false;
  m_autoPaused = false;
  m_autoMuted = false;
  m_lastEffectivePaused = false;
  m_lastEffectiveMuted = false;
}

void LinuxWallpaperHost::SwitchCharacter(const fs::path& characterDir) {
  m_charDir = characterDir;
  if (!m_running || m_autoStopped) return;
  const nlohmann::json msg = {{"cmd", "load"}, {"charDir", characterDir.string()}};
  SendJsonLine(msg.dump() + "\n", 2500);
}

void LinuxWallpaperHost::SetManualPaused(bool paused) {
  m_manualPaused = paused;
  if (!m_running || m_autoStopped) return;
  const bool eff = m_manualPaused || m_autoPaused || m_sessionLocked;
  m_lastEffectivePaused = eff;
  const nlohmann::json msg = {{"cmd", "setPaused"}, {"value", eff}};
  SendJsonLine(msg.dump() + "\n", 1500);
}

void LinuxWallpaperHost::SetMuted(bool muted) {
  m_muted = muted;
  const bool effMuted = m_muted || m_autoMuted;
  m_lastEffectiveMuted = effMuted;
  if (!m_running || m_autoStopped) return;
  const nlohmann::json msg = {{"cmd", "setMuted"}, {"value", effMuted}};
  SendJsonLine(msg.dump() + "\n", 1500);
}

void LinuxWallpaperHost::SetFps(int fps) {
  m_fps = fps;
  if (!m_running || m_autoStopped) return;
  const nlohmann::json msg = {{"cmd", "setFps"}, {"value", m_fps}};
  SendJsonLine(msg.dump() + "\n", 1500);
}

void LinuxWallpaperHost::SetPlaybackPolicy(const WallpaperPlaybackPolicy& policy) {
  m_policy = policy;
}

void LinuxWallpaperHost::EvaluatePlaybackPolicy(bool displayAsleep, bool sessionLocked) {
  m_displayAsleep = displayAsleep;
  m_sessionLocked = sessionLocked;
  if (!m_running) return;

  // shortcut: foreground-window & other-app-audio detection omitted on Linux; add X11/Wayland/Pulse hooks when needed
  int bestRank = 0;
  if (displayAsleep) {
    bestRank = std::max(bestRank, ActionRank(m_policy.displayAsleep));
  }
  if (IsSystemOnBattery()) {
    bestRank = std::max(bestRank, ActionRank(m_policy.onBattery));
  }

  if (bestRank >= 3) {
    if (!m_autoStopped) {
      TerminateProcess();
      m_autoStopped = true;
    }
    return;
  }

  if (m_autoStopped) {
    const bool prevManualPaused = m_manualPaused;
    const bool prevMuted = m_muted;
    const fs::path exe = m_playerExe.empty() ? ResolveLinuxPlayerExe() : m_playerExe;
    if (!exe.empty() &&
        SpawnProcess(exe, m_charDir, m_fps, prevMuted || (bestRank == 1), m_preferDiscreteGpu)) {
      m_manualPaused = prevManualPaused;
      m_muted = prevMuted;
      m_autoStopped = false;
      m_lastEffectivePaused = false;
      m_lastEffectiveMuted = prevMuted || (bestRank == 1);
    } else {
      return;
    }
  }

  if (!IsProcessAlive()) return;
  m_autoPaused = (bestRank == 2);
  m_autoMuted = (bestRank == 1);

  const bool effPaused = m_manualPaused || m_autoPaused || m_sessionLocked;
  const bool effMuted = m_muted || m_autoMuted;
  if (effPaused != m_lastEffectivePaused) {
    m_lastEffectivePaused = effPaused;
    const nlohmann::json msg = {{"cmd", "setPaused"}, {"value", effPaused}};
    SendJsonLine(msg.dump() + "\n", 800);
  }
  if (effMuted != m_lastEffectiveMuted) {
    m_lastEffectiveMuted = effMuted;
    const nlohmann::json msg = {{"cmd", "setMuted"}, {"value", effMuted}};
    SendJsonLine(msg.dump() + "\n", 800);
  }
}

void LinuxWallpaperHost::applyUserProperties(const std::string& jsonPayload) {
  if (jsonPayload.empty() || !m_running || m_autoStopped) return;
  nlohmann::json props = nlohmann::json::parse(jsonPayload, nullptr, false);
  if (!props.is_discarded() && props.is_object()) {
    const nlohmann::json msg = {{"cmd", "setProps"}, {"props", std::move(props)}};
    SendJsonLine(msg.dump() + "\n", 1500);
  }
}

#endif  // !_WIN32
