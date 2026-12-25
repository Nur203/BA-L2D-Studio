#include "platform/StudioPlatform.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <fstream>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#else
#include <cerrno>
#include <cstdio>
#include <cwctype>
#include <cstring>
#include <fcntl.h>
#include <limits.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace studio::platform {

namespace fs = std::filesystem;

namespace {

std::string TrimAscii(const std::string& s) {
  size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

#ifdef _WIN32
std::wstring GetExecutablePathWin() {
  std::wstring buf(MAX_PATH, L'\0');
  for (;;) {
    const DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (len == 0) return {};
    if (len < buf.size() - 1) {
      buf.resize(len);
      return buf;
    }
    buf.resize(buf.size() * 2);
  }
}

std::wstring QuoteWinArg(const std::wstring& arg) {
  if (arg.empty()) return L"\"\"";
  if (arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) return arg;
  std::wstring out = L"\"";
  size_t backslashes = 0;
  for (wchar_t c : arg) {
    if (c == L'\\') {
      ++backslashes;
    } else if (c == L'"') {
      out.append(backslashes * 2 + 1, L'\\');
      out.push_back(L'"');
      backslashes = 0;
    } else {
      out.append(backslashes, L'\\');
      backslashes = 0;
      out.push_back(c);
    }
  }
  out.append(backslashes * 2, L'\\');
  out.push_back(L'"');
  return out;
}

constexpr wchar_t kStartupRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kStartupValueName[] = L"ShittimChestStudio";
constexpr wchar_t kHighPriorityTaskName[] = L"ShittimChestStudioHighPriority";

std::wstring EscapeXmlWide(const std::wstring& s) {
  std::wstring out;
  out.reserve(s.size() + 16);
  for (wchar_t c : s) {
    switch (c) {
      case L'&': out += L"&amp;"; break;
      case L'<': out += L"&lt;"; break;
      case L'>': out += L"&gt;"; break;
      case L'"': out += L"&quot;"; break;
      case L'\'': out += L"&apos;"; break;
      default: out.push_back(c); break;
    }
  }
  return out;
}

std::wstring GetCurrentSamUserWide() {
  wchar_t dom[256]{};
  wchar_t usr[256]{};
  const DWORD domLen = GetEnvironmentVariableW(L"USERDOMAIN", dom, 256);
  const DWORD usrLen = GetEnvironmentVariableW(L"USERNAME", usr, 256);
  if (usrLen == 0 || usrLen >= 256) return {};
  if (domLen > 0 && domLen < 256) {
    return std::wstring(dom, domLen) + L"\\" + std::wstring(usr, usrLen);
  }
  return std::wstring(usr, usrLen);
}

bool RunElevatedSchtasks(const std::wstring& args, std::string* errorOut) {
  SHELLEXECUTEINFOW sei{};
  sei.cbSize = sizeof(sei);
  sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
  sei.lpVerb = L"runas";
  sei.lpFile = L"schtasks.exe";
  sei.lpParameters = args.c_str();
  sei.nShow = SW_HIDE;
  if (!ShellExecuteExW(&sei)) {
    const DWORD err = GetLastError();
    if (errorOut) {
      *errorOut = (err == ERROR_CANCELLED)
                      ? "Administrator permission was cancelled."
                      : "Failed to request administrator permission for Task Scheduler.";
    }
    return false;
  }
  DWORD exitCode = 1;
  if (sei.hProcess) {
    WaitForSingleObject(sei.hProcess, 15000);
    GetExitCodeProcess(sei.hProcess, &exitCode);
    CloseHandle(sei.hProcess);
  }
  if (exitCode != 0) {
    if (errorOut) *errorOut = "Task Scheduler command failed (exit code " + std::to_string(exitCode) + ").";
    return false;
  }
  return true;
}

bool DeleteRunStartupKeyWin() {
  HKEY hKey = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKey, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
    return false;
  }
  LONG rc = RegDeleteValueW(hKey, kStartupValueName);
  if (rc == ERROR_FILE_NOT_FOUND) rc = ERROR_SUCCESS;
  RegCloseKey(hKey);
  return rc == ERROR_SUCCESS;
}
#elif defined(__linux__)
fs::path GetLinuxAutostartFile() {
  const fs::path home = GetUserHomeDir();
  if (home.empty()) return {};
  return home / ".config" / "autostart" / "shittim-chest-studio.desktop";
}

std::string GetExecutablePathLinux() {
  std::string buf(PATH_MAX, '\0');
  const ssize_t len = readlink("/proc/self/exe", buf.data(), buf.size() - 1);
  if (len <= 0) return {};
  buf.resize(static_cast<size_t>(len));
  return buf;
}
#endif

}  // namespace

std::wstring Utf8ToWide(const std::string& utf8) {
  if (utf8.empty()) return {};
#ifdef _WIN32
  const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  if (n <= 0) return {};
  std::wstring out(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
  return out;
#else
  std::wstring out;
  out.reserve(utf8.size());
  size_t i = 0;
  while (i < utf8.size()) {
    const unsigned char c = static_cast<unsigned char>(utf8[i]);
    uint32_t cp = 0;
    size_t extra = 0;
    if (c < 0x80) {
      cp = c;
    } else if ((c & 0xE0) == 0xC0) {
      cp = c & 0x1F;
      extra = 1;
    } else if ((c & 0xF0) == 0xE0) {
      cp = c & 0x0F;
      extra = 2;
    } else if ((c & 0xF8) == 0xF0) {
      cp = c & 0x07;
      extra = 3;
    } else {
      ++i;
      continue;
    }
    if (i + extra >= utf8.size()) break;
    bool valid = true;
    for (size_t k = 1; k <= extra; ++k) {
      const unsigned char cc = static_cast<unsigned char>(utf8[i + k]);
      if ((cc & 0xC0) != 0x80) {
        valid = false;
        break;
      }
      cp = (cp << 6) | (cc & 0x3F);
    }
    if (valid) out.push_back(static_cast<wchar_t>(cp));
    i += extra + 1;
  }
  return out;
#endif
}

std::string WideToUtf8(const std::wstring& wide) {
  if (wide.empty()) return {};
#ifdef _WIN32
  const int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                    nullptr, 0, nullptr, nullptr);
  if (n <= 0) return {};
  std::string out(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                      out.data(), n, nullptr, nullptr);
  return out;
#else
  std::string out;
  out.reserve(wide.size());
  for (wchar_t wc : wide) {
    const uint32_t cp = static_cast<uint32_t>(wc);
    if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  return out;
#endif
}

std::wstring ToLowerWide(const std::wstring& s) {
  std::wstring out = s;
#ifdef _WIN32
  if (!out.empty()) CharLowerBuffW(out.data(), static_cast<DWORD>(out.size()));
#else
  for (wchar_t& c : out) c = static_cast<wchar_t>(std::towlower(c));
#endif
  return out;
}

std::wstring GetExecutableDir() {
#ifdef _WIN32
  const std::wstring exePath = GetExecutablePathWin();
  if (exePath.empty()) return {};
  return fs::path(exePath).parent_path().lexically_normal().wstring();
#elif defined(__linux__)
  const std::string exePath = GetExecutablePathLinux();
  if (exePath.empty()) return {};
  return Utf8ToWide(fs::path(exePath).parent_path().lexically_normal().string());
#else
  return {};
#endif
}

fs::path GetUserConfigDir() {
#ifdef _WIN32
  PWSTR roaming = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming)) || !roaming) {
    return {};
  }
  fs::path p = fs::path(roaming) / L"Shittim-Chest-Studio";
  fs::path legacy = fs::path(roaming) / L"BA-L2D-Studio";
  CoTaskMemFree(roaming);
  std::error_code ec;
  if (!fs::exists(p, ec) && fs::is_directory(legacy, ec)) {
    fs::copy(legacy, p, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
  }
  return p;
#else
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg) {
    return fs::path(xdg) / "shittim-chest-studio";
  }
  const fs::path home = GetUserHomeDir();
  if (home.empty()) return {};
  return home / ".config" / "shittim-chest-studio";
#endif
}

fs::path GetUserLocalDataDir() {
#ifdef _WIN32
  PWSTR local = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local) {
    fs::path p = fs::path(local) / L"Shittim-Chest-Studio";
    CoTaskMemFree(local);
    return p;
  }
  return GetUserConfigDir();
#else
  if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) {
    return fs::path(xdg) / "shittim-chest-studio";
  }
  const fs::path home = GetUserHomeDir();
  if (home.empty()) return {};
  return home / ".local" / "share" / "shittim-chest-studio";
#endif
}

fs::path GetUserHomeDir() {
#ifdef _WIN32
  wchar_t userProfile[MAX_PATH]{};
  const DWORD upLen = GetEnvironmentVariableW(L"USERPROFILE", userProfile, MAX_PATH);
  return (upLen > 0 && upLen < MAX_PATH) ? fs::path(userProfile) : fs::path();
#else
  const char* home = std::getenv("HOME");
  return (home && *home) ? fs::path(home) : fs::path();
#endif
}

std::wstring MakeUniqueTempSuffix() {
#ifdef _WIN32
  return std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
#else
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count();
  return std::to_wstring(static_cast<long long>(getpid())) + L"-" + std::to_wstring(ms);
#endif
}

bool AtomicWriteFile(const fs::path& target,
                     const void* data,
                     size_t size,
                     std::string* errorOut) {
  std::error_code ec;
  const fs::path parent = target.parent_path();
  if (!parent.empty()) {
    fs::create_directories(parent, ec);
    if (ec) {
      if (errorOut) *errorOut = "Failed to create parent directory";
      return false;
    }
  }

  static std::atomic<uint64_t> s_tmpSeq{0};
  const uint64_t seq = s_tmpSeq.fetch_add(1, std::memory_order_relaxed);
#ifdef _WIN32
  const std::wstring tmpPath =
      target.wstring() + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
      std::to_wstring(GetTickCount64()) + L"." + std::to_wstring(seq) + L".tmp";

  HANDLE h = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    if (errorOut) *errorOut = "Failed to open temp file";
    return false;
  }

  const auto* bytes = static_cast<const uint8_t*>(data);
  size_t writtenTotal = 0;
  bool ok = true;
  while (writtenTotal < size) {
    const DWORD chunk = static_cast<DWORD>(std::min<size_t>(size - writtenTotal, 64 * 1024));
    DWORD written = 0;
    if (!WriteFile(h, bytes + writtenTotal, chunk, &written, nullptr) || written != chunk) {
      ok = false;
      break;
    }
    writtenTotal += written;
  }
  if (ok && !FlushFileBuffers(h)) ok = false;
  CloseHandle(h);

  if (!ok) {
    DeleteFileW(tmpPath.c_str());
    if (errorOut) *errorOut = "Failed to write temp file";
    return false;
  }
  if (!MoveFileExW(tmpPath.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(tmpPath.c_str());
    if (errorOut) *errorOut = "Failed to replace target file";
    return false;
  }
  return true;
#else
  const std::string tmpPath =
      target.string() + "." + std::to_string(getpid()) + "." + std::to_string(seq) + ".tmp";
  const int fd = ::open(tmpPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) {
    if (errorOut) *errorOut = "Failed to open temp file";
    return false;
  }
  const auto* bytes = static_cast<const uint8_t*>(data);
  size_t writtenTotal = 0;
  bool ok = true;
  while (writtenTotal < size) {
    const ssize_t n = ::write(fd, bytes + writtenTotal, size - writtenTotal);
    if (n < 0) {
      if (errno == EINTR) continue;
      ok = false;
      break;
    }
    writtenTotal += static_cast<size_t>(n);
  }
  if (ok && ::fsync(fd) != 0) ok = false;
  if (::close(fd) != 0) ok = false;
  if (!ok) {
    std::remove(tmpPath.c_str());
    if (errorOut) *errorOut = "Failed to write temp file";
    return false;
  }
  if (std::rename(tmpPath.c_str(), target.c_str()) != 0) {
    std::remove(tmpPath.c_str());
    if (errorOut) *errorOut = "Failed to replace target file";
    return false;
  }
  return true;
#endif
}

bool AtomicWriteFile(const fs::path& target,
                     const std::string& content,
                     std::string* errorOut) {
  return AtomicWriteFile(target, content.data(), content.size(), errorOut);
}

bool IsHighPriorityStartupEnabled() {
#ifdef _WIN32
  wchar_t sysDir[MAX_PATH]{};
  const UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) return false;
  std::wstring taskFile(sysDir, len);
  if (!taskFile.empty() && taskFile.back() != L'\\') taskFile.push_back(L'\\');
  taskFile += L"Tasks\\";
  taskFile += kHighPriorityTaskName;
  const DWORD attrs = GetFileAttributesW(taskFile.c_str());
  return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
  return false;
#endif
}

bool SetHighPriorityStartup(bool enabled, std::string* errorOut) {
#ifdef _WIN32
  if (!enabled) {
    if (!IsHighPriorityStartupEnabled()) return true;
    const std::wstring args = std::wstring(L"/Delete /F /TN \"") + kHighPriorityTaskName + L"\"";
    return RunElevatedSchtasks(args, errorOut);
  }

  const std::wstring exePath = GetExecutablePathWin();
  if (exePath.empty()) {
    if (errorOut) *errorOut = "Unable to locate Shittim-Chest-Studio executable path.";
    return false;
  }
  const std::wstring workDir = fs::path(exePath).parent_path().wstring();
  const std::wstring samUser = GetCurrentSamUserWide();

  std::wstring xml =
      L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n"
      L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
      L"  <RegistrationInfo>\r\n"
      L"    <Description>Launches Shittim Chest Studio wallpaper on Windows logon with high startup priority.</Description>\r\n"
      L"  </RegistrationInfo>\r\n"
      L"  <Triggers>\r\n"
      L"    <LogonTrigger>\r\n"
      L"      <Enabled>true</Enabled>\r\n";
  if (!samUser.empty()) {
    xml += L"      <UserId>" + EscapeXmlWide(samUser) + L"</UserId>\r\n";
  }
  xml +=
      L"    </LogonTrigger>\r\n"
      L"  </Triggers>\r\n"
      L"  <Principals>\r\n"
      L"    <Principal id=\"Author\">\r\n";
  if (!samUser.empty()) {
    xml += L"      <UserId>" + EscapeXmlWide(samUser) + L"</UserId>\r\n";
  }
  xml +=
      L"      <LogonType>InteractiveToken</LogonType>\r\n"
      L"      <RunLevel>LeastPrivilege</RunLevel>\r\n"
      L"    </Principal>\r\n"
      L"  </Principals>\r\n"
      L"  <Settings>\r\n"
      L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\r\n"
      L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\r\n"
      L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\r\n"
      L"    <AllowHardTerminate>false</AllowHardTerminate>\r\n"
      L"    <StartWhenAvailable>true</StartWhenAvailable>\r\n"
      L"    <RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>\r\n"
      L"    <AllowStartOnDemand>true</AllowStartOnDemand>\r\n"
      L"    <Enabled>true</Enabled>\r\n"
      L"    <Hidden>false</Hidden>\r\n"
      L"    <RunOnlyIfIdle>false</RunOnlyIfIdle>\r\n"
      L"    <WakeToRun>false</WakeToRun>\r\n"
      L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\r\n"
      L"    <Priority>4</Priority>\r\n"
      L"  </Settings>\r\n"
      L"  <Actions Context=\"Author\">\r\n"
      L"    <Exec>\r\n"
      L"      <Command>" + EscapeXmlWide(exePath) + L"</Command>\r\n"
      L"      <Arguments>--startup</Arguments>\r\n"
      L"      <WorkingDirectory>" + EscapeXmlWide(workDir) + L"</WorkingDirectory>\r\n"
      L"    </Exec>\r\n"
      L"  </Actions>\r\n"
      L"</Task>\r\n";

  std::error_code ec;
  const fs::path tmpXml = fs::temp_directory_path(ec) /
                          (L"shittim_startup_" + std::to_wstring(GetCurrentProcessId()) + L".xml");
  {
    std::ofstream ofs(tmpXml, std::ios::binary | std::ios::trunc);
    if (!ofs) {
      if (errorOut) *errorOut = "Failed to write temporary Task Scheduler XML.";
      return false;
    }
    const uint16_t bom = 0xFEFF;
    ofs.write(reinterpret_cast<const char*>(&bom), sizeof(bom));
    ofs.write(reinterpret_cast<const char*>(xml.data()),
              static_cast<std::streamsize>(xml.size() * sizeof(wchar_t)));
    if (!ofs.good()) {
      if (errorOut) *errorOut = "Failed to save temporary Task Scheduler XML.";
      return false;
    }
  }

  const std::wstring args = std::wstring(L"/Create /F /TN \"") + kHighPriorityTaskName +
                            L"\" /XML " + QuoteWinArg(tmpXml.wstring());
  const bool ok = RunElevatedSchtasks(args, errorOut);
  fs::remove(tmpXml, ec);
  if (ok) {
    DeleteRunStartupKeyWin();
  }
  return ok;
#else
  (void)enabled;
  if (errorOut) *errorOut = "High-priority startup is only supported on Windows.";
  return false;
#endif
}

bool IsLaunchOnStartupEnabled() {
#ifdef _WIN32
  if (IsHighPriorityStartupEnabled()) return true;
  HKEY hKey = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKey, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
    return false;
  }
  DWORD type = 0;
  DWORD size = 0;
  const LONG rc = RegQueryValueExW(hKey, kStartupValueName, nullptr, &type, nullptr, &size);
  RegCloseKey(hKey);
  return rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > sizeof(wchar_t);
#elif defined(__linux__)
  std::error_code ec;
  const fs::path desktopFile = GetLinuxAutostartFile();
  return !desktopFile.empty() && fs::is_regular_file(desktopFile, ec);
#else
  return false;
#endif
}

bool SetLaunchOnStartup(bool enabled) {
#ifdef _WIN32
  if (enabled) {
    if (IsHighPriorityStartupEnabled()) return true;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKey, 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
      return false;
    }
    const std::wstring exePath = GetExecutablePathWin();
    if (exePath.empty()) {
      RegCloseKey(hKey);
      return false;
    }
    const std::wstring cmd = L"\"" + exePath + L"\" --startup";
    const LONG rc = RegSetValueExW(hKey, kStartupValueName, 0, REG_SZ,
                                   reinterpret_cast<const BYTE*>(cmd.c_str()),
                                   static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS;
  } else {
    const bool runDeleted = DeleteRunStartupKeyWin();
    if (IsHighPriorityStartupEnabled()) {
      return SetHighPriorityStartup(false);
    }
    return runDeleted;
  }
#elif defined(__linux__)
  const fs::path desktopFile = GetLinuxAutostartFile();
  if (desktopFile.empty()) return false;
  std::error_code ec;
  if (!enabled) {
    fs::remove(desktopFile, ec);
    return !ec;
  }
  const std::string exePath = GetExecutablePathLinux();
  if (exePath.empty()) return false;
  const std::string entry =
      "[Desktop Entry]\n"
      "Type=Application\n"
      "Name=Shittim Chest Studio\n"
      "Exec=\"" + exePath + "\"\n"
      "X-GNOME-Autostart-enabled=true\n";
  return AtomicWriteFile(desktopFile, entry);
#else
  (void)enabled;
  return false;
#endif
}

void UpgradeLaunchOnStartupIfMatchingExe() {
#ifdef _WIN32
  const std::wstring exePath = GetExecutablePathWin();
  if (exePath.empty()) return;

  HKEY hKey = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, kStartupRunKey, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
    return;
  }

  DWORD type = 0;
  DWORD size = 0;
  if (RegQueryValueExW(hKey, kStartupValueName, nullptr, &type, nullptr, &size) == ERROR_SUCCESS &&
      (type == REG_SZ || type == REG_EXPAND_SZ) && size >= sizeof(wchar_t)) {
    std::wstring current(size / sizeof(wchar_t), L'\0');
    if (RegQueryValueExW(hKey, kStartupValueName, nullptr, &type,
                         reinterpret_cast<BYTE*>(current.data()), &size) == ERROR_SUCCESS) {
      while (!current.empty() && current.back() == L'\0') current.pop_back();
      const std::wstring bareQuoted = L"\"" + exePath + L"\"";
      if (_wcsicmp(current.c_str(), bareQuoted.c_str()) == 0 ||
          _wcsicmp(current.c_str(), exePath.c_str()) == 0) {
        const std::wstring upgraded = bareQuoted + L" --startup";
        RegSetValueExW(hKey, kStartupValueName, 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(upgraded.c_str()),
                       static_cast<DWORD>((upgraded.size() + 1) * sizeof(wchar_t)));
      }
    }
  }
  RegCloseKey(hKey);
#endif
}

bool RunProcessCaptured(const fs::path& exePath,
                        const std::vector<std::wstring>& args,
                        const fs::path& workDir,
                        const std::function<void(const std::string&)>& onLog,
                        uint32_t& exitCodeOut,
                        std::string& errOut) {
  exitCodeOut = 1;
#ifdef _WIN32
  SECURITY_ATTRIBUTES sa{};
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;

  HANDLE hRead = nullptr;
  HANDLE hWrite = nullptr;
  if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
    errOut = "CreatePipe failed.";
    return false;
  }
  SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

  std::wstring cmdLine = QuoteWinArg(exePath.wstring());
  for (const auto& a : args) {
    cmdLine.push_back(L' ');
    cmdLine += QuoteWinArg(a);
  }

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;
  si.hStdOutput = hWrite;
  si.hStdError = hWrite;
  si.hStdInput = nullptr;

  PROCESS_INFORMATION pi{};
  const std::wstring cwdW = workDir.empty() ? std::wstring() : workDir.wstring();
  const BOOL ok = CreateProcessW(
      exePath.c_str(), cmdLine.data(), nullptr, nullptr, TRUE,
      CREATE_NO_WINDOW, nullptr, cwdW.empty() ? nullptr : cwdW.c_str(), &si, &pi);
  CloseHandle(hWrite);

  if (!ok) {
    CloseHandle(hRead);
    errOut = "Failed to launch " + WideToUtf8(exePath.filename().wstring()) +
             " (Win32 error " + std::to_string(GetLastError()) + ").";
    return false;
  }

  std::string lineBuf;
  char chunk[4096];
  DWORD bytesRead = 0;
  while (ReadFile(hRead, chunk, sizeof(chunk), &bytesRead, nullptr) && bytesRead > 0) {
    for (DWORD i = 0; i < bytesRead; ++i) {
      const char ch = chunk[i];
      if (ch == '\n' || ch == '\r') {
        const std::string trimmed = TrimAscii(lineBuf);
        if (!trimmed.empty() && onLog) onLog(trimmed);
        lineBuf.clear();
      } else if (lineBuf.size() < 4 * 1024 * 1024) {
        lineBuf.push_back(ch);
      }
    }
  }
  const std::string tail = TrimAscii(lineBuf);
  if (!tail.empty() && onLog) onLog(tail);

  CloseHandle(hRead);
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD winExitCode = 1;
  GetExitCodeProcess(pi.hProcess, &winExitCode);
  exitCodeOut = static_cast<uint32_t>(winExitCode);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);

  if (exitCodeOut != 0) {
    errOut = WideToUtf8(exePath.filename().wstring()) + " exited with code " + std::to_string(exitCodeOut) + ".";
    return false;
  }
  return true;
#else
  int pipefd[2]{-1, -1};
  if (pipe(pipefd) != 0) {
    errOut = "pipe failed.";
    return false;
  }

  std::vector<std::string> argvStrs;
  argvStrs.reserve(args.size() + 1);
  argvStrs.push_back(exePath.string());
  for (const auto& a : args) argvStrs.push_back(WideToUtf8(a));
  std::vector<char*> argvPtrs;
  argvPtrs.reserve(argvStrs.size() + 1);
  for (auto& s : argvStrs) argvPtrs.push_back(s.data());
  argvPtrs.push_back(nullptr);

  const pid_t pid = fork();
  if (pid < 0) {
    close(pipefd[0]);
    close(pipefd[1]);
    errOut = "Failed to fork for " + exePath.filename().string() + ".";
    return false;
  }
  if (pid == 0) {
    close(pipefd[0]);
    dup2(pipefd[1], STDOUT_FILENO);
    dup2(pipefd[1], STDERR_FILENO);
    close(pipefd[1]);
    if (!workDir.empty() && chdir(workDir.c_str()) != 0) {
      _exit(127);
    }
    execv(argvStrs[0].c_str(), argvPtrs.data());
    _exit(127);
  }

  close(pipefd[1]);
  std::string lineBuf;
  char chunk[4096];
  ssize_t n = 0;
  while ((n = read(pipefd[0], chunk, sizeof(chunk))) > 0) {
    for (ssize_t i = 0; i < n; ++i) {
      const char ch = chunk[i];
      if (ch == '\n' || ch == '\r') {
        const std::string trimmed = TrimAscii(lineBuf);
        if (!trimmed.empty() && onLog) onLog(trimmed);
        lineBuf.clear();
      } else if (lineBuf.size() < 4 * 1024 * 1024) {
        lineBuf.push_back(ch);
      }
    }
  }
  const std::string tail = TrimAscii(lineBuf);
  if (!tail.empty() && onLog) onLog(tail);
  close(pipefd[0]);

  int status = 0;
  waitpid(pid, &status, 0);
  if (WIFEXITED(status)) {
    exitCodeOut = static_cast<uint32_t>(WEXITSTATUS(status));
  } else {
    exitCodeOut = 1;
  }
  if (exitCodeOut != 0) {
    errOut = exePath.filename().string() + " exited with code " + std::to_string(exitCodeOut) + ".";
    return false;
  }
  return true;
#endif
}

}  // namespace studio::platform
