#pragma once

#include <windows.h>

#include <filesystem>
#include <functional>
#include <string>

bool ShowPropertiesDialog(HWND owner,
                          const std::filesystem::path& charDir,
                          const std::filesystem::path& templateDir,
                          const std::wstring& title,
                          std::function<void(const std::string& jsonPayload)> onApply);
