#pragma once

#include <windows.h>

#include <filesystem>
#include <functional>
#include <string>

struct ICoreWebView2Environment;

void CloseActivePropertiesDialog();

bool ShowPropertiesDialog(HWND owner,
                          const std::filesystem::path& charDir,
                          const std::filesystem::path& templateDir,
                          const std::wstring& title,
                          std::function<void(const std::string& jsonPayload)> onApply,
                          const std::string& theme = "arona",
                          ICoreWebView2Environment* sharedEnv = nullptr,
                          const std::string& defaultSubtitleMode = "bubble");
