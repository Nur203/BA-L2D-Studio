#pragma once

#include "platform/IIpcServer.h"

#include <windows.h>
#include <nlohmann/json.hpp>

#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ba {

class PipeServer : public platform::IIpcServer {
public:
    PipeServer() = default;
    ~PipeServer() override;

    PipeServer(const PipeServer&) = delete;
    PipeServer& operator=(const PipeServer&) = delete;

    static std::wstring defaultPipeNameForCurrentProcess();
    static std::wstring normalizePipeName(const std::string& nameUtf8);

    bool start(const std::wstring& pipeName, HWND notifyHwnd = nullptr, UINT notifyMsg = 0);
    void stop() override;

    std::vector<nlohmann::json> drainCommands() override;
    void sendResponse(const nlohmann::json& resp) override;

    bool isRunning() const override { return m_running; }
    HANDLE wakeEvent() const { return m_wakeEvent; }
    const std::wstring& pipeName() const { return m_pipeName; }
    std::string pipeNameUtf8() const override;

private:
    void threadMain();
    void writeLineLocked(const std::string& line);

    std::wstring m_pipeName;
    HWND m_notifyHwnd = nullptr;
    UINT m_notifyMsg = 0;

    HANDLE m_pipe = INVALID_HANDLE_VALUE;
    HANDLE m_stopEvent = nullptr;
    HANDLE m_wakeEvent = nullptr;
    HANDLE m_writeEvent = nullptr;
    std::thread m_thread;
    bool m_running = false;
    bool m_clientConnected = false;

    std::mutex m_queueMutex;
    std::deque<nlohmann::json> m_queue;
    std::mutex m_writeMutex;
};

} // namespace ba
