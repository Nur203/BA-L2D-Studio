#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace studio::platform {

std::wstring Utf8ToWide(const std::string& utf8);
std::string WideToUtf8(const std::wstring& wide);
std::wstring ToLowerWide(const std::wstring& s);

std::wstring GetExecutableDir();
std::filesystem::path GetUserConfigDir();
std::filesystem::path GetUserLocalDataDir();
std::filesystem::path GetUserHomeDir();
std::wstring MakeUniqueTempSuffix();

bool AtomicWriteFile(const std::filesystem::path& target,
                     const void* data,
                     size_t size,
                     std::string* errorOut = nullptr);
bool AtomicWriteFile(const std::filesystem::path& target,
                     const std::string& content,
                     std::string* errorOut = nullptr);

bool IsLaunchOnStartupEnabled();
bool SetLaunchOnStartup(bool enabled);
bool IsHighPriorityStartupEnabled();
bool SetHighPriorityStartup(bool enabled, std::string* errorOut = nullptr);
void UpgradeLaunchOnStartupIfMatchingExe();

bool RunProcessCaptured(const std::filesystem::path& exePath,
                        const std::vector<std::wstring>& args,
                        const std::filesystem::path& workDir,
                        const std::function<void(const std::string&)>& onLog,
                        uint32_t& exitCodeOut,
                        std::string& errOut);

}  // namespace studio::platform
