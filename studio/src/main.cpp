#include <windows.h>
#include <shellapi.h>

#include "StudioApp.h"

namespace {

bool HasStartupFlag() {
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (!argv) return false;
  bool startup = false;
  for (int i = 1; i < argc; ++i) {
    if (_wcsicmp(argv[i], L"--startup") == 0 ||
        _wcsicmp(argv[i], L"--minimized") == 0 ||
        _wcsicmp(argv[i], L"--tray") == 0) {
      startup = true;
      break;
    }
  }
  LocalFree(argv);
  return startup;
}

constexpr wchar_t kSingleInstanceMutexName[] = L"Local\\ShittimChestStudio_SingleInstance";
constexpr wchar_t kActivateExistingMsgName[] = L"ShittimChestStudio_ActivateExisting";
constexpr wchar_t kStudioWindowClassName[] = L"BAL2DStudioWnd";

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
  const bool launchedOnStartup = HasStartupFlag();
  HANDLE singleInstanceMutex = CreateMutexW(nullptr, FALSE, kSingleInstanceMutexName);
  if (singleInstanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
    if (!launchedOnStartup) {
      const UINT wmActivate = RegisterWindowMessageW(kActivateExistingMsgName);
      HWND existing = FindWindowW(kStudioWindowClassName, nullptr);
      if (existing && wmActivate != 0) {
        DWORD existingPid = 0;
        GetWindowThreadProcessId(existing, &existingPid);
        if (existingPid != 0) AllowSetForegroundWindow(existingPid);
        PostMessageW(existing, wmActivate, 0, 0);
      }
    }
    CloseHandle(singleInstanceMutex);
    return 0;
  }

  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) {
    if (singleInstanceMutex) CloseHandle(singleInstanceMutex);
    return 1;
  }

  StudioApp app;
  const int code = app.Run(hInstance, nCmdShow, launchedOnStartup);

  CoUninitialize();
  if (singleInstanceMutex) CloseHandle(singleInstanceMutex);
  return code;
}
