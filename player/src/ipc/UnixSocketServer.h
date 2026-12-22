#pragma once

#include "platform/IIpcServer.h"

#include <nlohmann/json.hpp>

#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ba {

class UnixSocketServer : public platform::IIpcServer {
public:
    UnixSocketServer() = default;
    ~UnixSocketServer() override;

    UnixSocketServer(const UnixSocketServer&) = delete;
    UnixSocketServer& operator=(const UnixSocketServer&) = delete;

    static std::string defaultSocketPathForCurrentProcess();
    static std::string normalizeSocketPath(const std::string& path);

    bool start(const std::string& socketPath);
    void stop() override;

    std::vector<nlohmann::json> drainCommands() override;
    void sendResponse(const nlohmann::json& resp) override;

    bool isRunning() const override { return m_running.load(std::memory_order_acquire); }
    std::string pipeNameUtf8() const override { return m_socketPath; }

private:
#ifndef _WIN32
    void threadMain();
    void handleClient(int clientFd);
    void writeLineLocked(const std::string& line);
#endif

    std::string m_socketPath;
    int m_listenFd = -1;
    int m_clientFd = -1;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stopRequested{false};
    std::thread m_thread;

    std::mutex m_queueMutex;
    std::deque<nlohmann::json> m_queue;
    std::mutex m_writeMutex;
};

} // namespace ba
