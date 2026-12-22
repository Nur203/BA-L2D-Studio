#pragma once

#include <filesystem>
#include <string>

namespace ba::platform {

struct ProcessMemorySample {
    double workingSetMB = 0.0;
    double privateBytesMB = 0.0;
    double peakWorkingSetMB = 0.0;
};

bool sampleProcessMemory(ProcessMemorySample& out);
std::filesystem::path getUserAppDataDir(bool roaming = false);
bool atomicWriteFile(const std::filesystem::path& target, const std::string& content);

std::wstring utf8ToWide(const std::string& utf8);
std::string wideToUtf8(const std::wstring& wide);
std::wstring toLowerWide(const std::wstring& s);

} // namespace ba::platform
