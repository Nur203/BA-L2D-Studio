#pragma once

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <mutex>
#include <thread>

// Pure helpers shared with studio_tests (no GPU required).
namespace studio::clickfx {

inline std::filesystem::path ResolveShaderPath(const std::filesystem::path& exeDir) {
  std::error_code ec;
  if (!exeDir.empty()) {
    const auto besideExe = exeDir / L"shaders" / L"click_fx_d3d11.hlsl";
    if (std::filesystem::is_regular_file(besideExe, ec) && !ec) {
      return besideExe;
    }
    std::filesystem::path cur = exeDir;
    for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
      const auto repoShader = cur / L"player" / L"shaders" / L"click_fx_d3d11.hlsl";
      if (std::filesystem::is_regular_file(repoShader, ec) && !ec) {
        return repoShader;
      }
      const auto parent = cur.parent_path();
      if (parent == cur) break;
      cur = parent;
    }
  }
  return {};
}

#ifdef _WIN32
inline bool MapScreenToClientPoint(const RECT& clientScreenRect, POINT screenPt,
                                   float& outX, float& outY) {
  if (clientScreenRect.right <= clientScreenRect.left ||
      clientScreenRect.bottom <= clientScreenRect.top) {
    return false;
  }
  outX = static_cast<float>(screenPt.x - clientScreenRect.left);
  outY = static_cast<float>(screenPt.y - clientScreenRect.top);
  return true;
}

inline bool IsScreenPointInClientRect(const RECT& clientScreenRect, POINT screenPt) {
  return clientScreenRect.right > clientScreenRect.left &&
         clientScreenRect.bottom > clientScreenRect.top &&
         screenPt.x >= clientScreenRect.left && screenPt.x < clientScreenRect.right &&
         screenPt.y >= clientScreenRect.top && screenPt.y < clientScreenRect.bottom;
}
#endif

}  // namespace studio::clickfx

#ifdef _WIN32

class StudioClickFxOverlay {
 public:
  StudioClickFxOverlay() = default;
  ~StudioClickFxOverlay();

  StudioClickFxOverlay(const StudioClickFxOverlay&) = delete;
  StudioClickFxOverlay& operator=(const StudioClickFxOverlay&) = delete;

  bool Init(HWND ownerHwnd, const std::filesystem::path& shaderPath = {});
  void Shutdown();

  bool IsAvailable() const { return m_initialized.load(std::memory_order_acquire); }

  void SetEnabled(bool enabled);
  void SetEcoMode(bool eco);
  void SetModeActive(bool active);
  void SyncToOwner();
  void OnOwnerHidden();
  void CancelPointers();

 private:
  struct PointerEvent {
    enum class Kind : uint8_t { Down, Move, Up, Cancel };
    Kind kind = Kind::Cancel;
    float x = 0.0f;
    float y = 0.0f;
    double timeSec = 0.0;
  };

  static LRESULT CALLBACK OverlayWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  static LRESULT CALLBACK LowLevelMouseProc(int code, WPARAM wp, LPARAM lp);
  LRESULT HandleMouseHook(WPARAM wp, const MSLLHOOKSTRUCT* ms);

  void InstallMouseHook();
  void UninstallMouseHook();
  void PushPointerEvent(const PointerEvent& ev);
  void WakeRenderThread();
  void RenderThreadMain(uint32_t initialWidth, uint32_t initialHeight,
                        std::filesystem::path shaderPath);

  HWND m_ownerHwnd = nullptr;
  HWND m_overlayHwnd = nullptr;
  HHOOK m_mouseHook = nullptr;
  HANDLE m_wakeEvent = nullptr;

  // UI-thread-only state (also read by WH_MOUSE_LL on the same UI thread)
  RECT m_clientScreenRect{0, 0, 0, 0};
  bool m_enabled = true;
  bool m_ecoMode = false;
  bool m_modeActive = true;
  bool m_overlayVisible = false;
  bool m_hookDragging = false;
  uint32_t m_lastClientW = 0;
  uint32_t m_lastClientH = 0;

  // Cross-thread handshake & render-thread state
  std::atomic<bool> m_initialized{false};
  std::atomic<bool> m_stopRequested{false};
  std::mutex m_initMutex;
  std::condition_variable m_initCv;
  bool m_initDone = false;
  bool m_initOk = false;

  std::mutex m_stateMutex;
  std::deque<PointerEvent> m_inputQueue;
  uint32_t m_pendingWidth = 0;
  uint32_t m_pendingHeight = 0;
  bool m_resizeDirty = false;
  bool m_pendingEnabled = true;
  bool m_pendingEco = false;
  bool m_pendingVisible = false;
  bool m_pendingPauseClear = false;
  bool m_settingsDirty = false;

  std::thread m_renderThread;
};

#endif  // _WIN32
