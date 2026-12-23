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

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) return 1;

  StudioApp app;
  const int code = app.Run(hInstance, nCmdShow, HasStartupFlag());

  CoUninitialize();
  return code;
}
