#include "platform/PlatformUtils.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#include <shlobj.h>
#elif defined(__linux__)
#include <cstdio>
#include <cwctype>
#include <sstream>
#include <unistd.h>
#else
#include <cstdio>
#include <cwctype>
#endif

namespace ba::platform {

namespace fs = std::filesystem;

bool sampleProcessMemory(ProcessMemorySample& out) {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
                              reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
                              sizeof(pmc))) {
        return false;
    }
    constexpr double kToMB = 1.0 / (1024.0 * 1024.0);
    out.workingSetMB = static_cast<double>(pmc.WorkingSetSize) * kToMB;
    out.privateBytesMB = static_cast<double>(pmc.PrivateUsage) * kToMB;
    out.peakWorkingSetMB = static_cast<double>(pmc.PeakWorkingSetSize) * kToMB;
    return true;
#elif defined(__linux__)
    std::ifstream f("/proc/self/status");
    if (!f) return false;
    bool gotAny = false;
    std::string line;
    constexpr double kKbToMB = 1.0 / 1024.0;
    while (std::getline(f, line)) {
        auto parseKb = [&](const char* prefix, double& dst) {
            const size_t len = std::char_traits<char>::length(prefix);
            if (line.compare(0, len, prefix) == 0) {
                std::istringstream iss(line.substr(len));
                double kb = 0.0;
                if (iss >> kb) {
                    dst = kb * kKbToMB;
                    gotAny = true;
                }
            }
        };
        parseKb("VmRSS:", out.workingSetMB);
        parseKb("VmData:", out.privateBytesMB);
        parseKb("VmHWM:", out.peakWorkingSetMB);
    }
    return gotAny;
#else
    (void)out;
    return false;
#endif
}

fs::path getUserAppDataDir(bool roaming) {
#ifdef _WIN32
    PWSTR folderPath = nullptr;
    const KNOWNFOLDERID folderId = roaming ? FOLDERID_RoamingAppData : FOLDERID_LocalAppData;
    if (FAILED(SHGetKnownFolderPath(folderId, 0, nullptr, &folderPath)) || !folderPath) {
        return {};
    }
    fs::path p(folderPath);
    CoTaskMemFree(folderPath);
    return p;
#elif defined(__linux__)
    (void)roaming;
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg) {
        return fs::path(xdg);
    }
    if (const char* home = std::getenv("HOME"); home && *home) {
        return fs::path(home) / ".config";
    }
    return {};
#else
    (void)roaming;
    return {};
#endif
}

bool atomicWriteFile(const fs::path& target, const std::string& content) {
    std::error_code ec;
    const fs::path parent = target.parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent, ec);
        if (ec) return false;
    }

#ifdef _WIN32
    const std::wstring tmpPath =
        target.wstring() + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
        std::to_wstring(GetTickCount64()) + L".tmp";

    HANDLE h = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    size_t writtenTotal = 0;
    bool ok = true;
    while (writtenTotal < content.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(content.size() - writtenTotal, 64 * 1024));
        DWORD written = 0;
        if (!WriteFile(h, content.data() + writtenTotal, chunk, &written, nullptr) || written != chunk) {
            ok = false;
            break;
        }
        writtenTotal += written;
    }
    if (ok && !FlushFileBuffers(h)) ok = false;
    CloseHandle(h);

    if (!ok) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    if (!MoveFileExW(tmpPath.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    return true;
#else
    const std::string tmpPath = target.string() + "." + std::to_string(getpid()) + ".tmp";
    {
        std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(content.data(), static_cast<std::streamsize>(content.size()));
        f.flush();
        if (!f.good()) {
            std::remove(tmpPath.c_str());
            return false;
        }
    }
    if (std::rename(tmpPath.c_str(), target.c_str()) != 0) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
#endif
}

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return {};
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
#else
    return fs::path(utf8).wstring();
#endif
}

std::string wideToUtf8(const std::wstring& wide) {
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
    return fs::path(wide).string();
#endif
}

std::wstring toLowerWide(const std::wstring& s) {
    std::wstring out = s;
#ifdef _WIN32
    if (!out.empty()) CharLowerBuffW(out.data(), static_cast<DWORD>(out.size()));
#else
    for (wchar_t& c : out) c = static_cast<wchar_t>(std::towlower(c));
#endif
    return out;
}

} // namespace ba::platform
