#include "ipc/PipeServer.h"
#include "core/ProjectProperties.h"

#include <algorithm>
#include <cstring>

namespace ba {

namespace {

constexpr DWORD kPipeBufferSize = 64u * 1024u;
constexpr size_t kMaxLineBytes = 1024u * 1024u;

} // namespace

PipeServer::~PipeServer() {
    stop();
}

std::wstring PipeServer::defaultPipeNameForCurrentProcess() {
    return L"\\\\.\\pipe\\BA_L2D_Player_" + std::to_wstring(GetCurrentProcessId());
}

std::wstring PipeServer::normalizePipeName(const std::string& nameUtf8) {
    if (nameUtf8.empty() || nameUtf8 == "auto") {
        return defaultPipeNameForCurrentProcess();
    }
    const std::wstring wide = utf8ToWide(nameUtf8);
    if (wide.rfind(L"\\\\.\\pipe\\", 0) == 0) {
        return wide;
    }
    return L"\\\\.\\pipe\\" + wide;
}

std::string PipeServer::pipeNameUtf8() const {
    return wideToUtf8(m_pipeName);
}

bool PipeServer::start(const std::wstring& pipeName, HWND notifyHwnd, UINT notifyMsg) {
    stop();

    m_pipeName = pipeName.empty() ? defaultPipeNameForCurrentProcess() : pipeName;
    m_notifyHwnd = notifyHwnd;
    m_notifyMsg = notifyMsg;

    m_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    m_wakeEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    m_writeEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m_stopEvent || !m_wakeEvent || !m_writeEvent) {
        stop();
        return false;
    }

    // Create pipe synchronously before spawning thread so clients can connect immediately.
    m_pipe = CreateNamedPipeW(
        m_pipeName.c_str(),
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
        1,
        kPipeBufferSize,
        kPipeBufferSize,
        0,
        nullptr);
    if (m_pipe == INVALID_HANDLE_VALUE) {
        stop();
        return false;
    }

    m_running = true;
    m_thread = std::thread(&PipeServer::threadMain, this);
    return true;
}

void PipeServer::stop() {
    m_running = false;
    if (m_stopEvent) SetEvent(m_stopEvent);
    if (m_thread.joinable()) m_thread.join();

    {
        std::lock_guard<std::mutex> lock(m_writeMutex);
        m_clientConnected = false;
        if (m_pipe != INVALID_HANDLE_VALUE) {
            DisconnectNamedPipe(m_pipe);
            CloseHandle(m_pipe);
            m_pipe = INVALID_HANDLE_VALUE;
        }
    }
    if (m_writeEvent) {
        CloseHandle(m_writeEvent);
        m_writeEvent = nullptr;
    }
    if (m_wakeEvent) {
        CloseHandle(m_wakeEvent);
        m_wakeEvent = nullptr;
    }
    if (m_stopEvent) {
        CloseHandle(m_stopEvent);
        m_stopEvent = nullptr;
    }
    std::lock_guard<std::mutex> qlock(m_queueMutex);
    m_queue.clear();
}

std::vector<nlohmann::json> PipeServer::drainCommands() {
    std::vector<nlohmann::json> out;
    std::lock_guard<std::mutex> lock(m_queueMutex);
    while (!m_queue.empty()) {
        out.push_back(std::move(m_queue.front()));
        m_queue.pop_front();
    }
    return out;
}

void PipeServer::writeLineLocked(const std::string& line) {
    if (!m_clientConnected || m_pipe == INVALID_HANDLE_VALUE || !m_writeEvent) return;

    size_t sent = 0;
    while (sent < line.size()) {
        ResetEvent(m_writeEvent);
        OVERLAPPED ov{};
        ov.hEvent = m_writeEvent;
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(line.size() - sent, 64u * 1024u));
        DWORD written = 0;
        BOOL ok = WriteFile(m_pipe, line.data() + sent, chunk, &written, &ov);
        if (!ok) {
            const DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                const DWORD w = WaitForSingleObject(m_writeEvent, 200);
                if (w != WAIT_OBJECT_0) {
                    CancelIoEx(m_pipe, &ov);
                    DWORD unused = 0;
                    GetOverlappedResult(m_pipe, &ov, &unused, TRUE);
                    m_clientConnected = false;
                    DisconnectNamedPipe(m_pipe);
                    return;
                }
                if (!GetOverlappedResult(m_pipe, &ov, &written, FALSE)) {
                    m_clientConnected = false;
                    DisconnectNamedPipe(m_pipe);
                    return;
                }
            } else {
                m_clientConnected = false;
                return;
            }
        }
        if (written == 0) {
            m_clientConnected = false;
            return;
        }
        sent += written;
    }
}

void PipeServer::sendResponse(const nlohmann::json& resp) {
    std::string line = resp.dump();
    line.push_back('\n');
    std::lock_guard<std::mutex> lock(m_writeMutex);
    writeLineLocked(line);
}

void PipeServer::threadMain() {
    HANDLE ioEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ioEvt) return;

    std::string readBuf;
    readBuf.reserve(4096);
    char chunk[4096]{};

    while (WaitForSingleObject(m_stopEvent, 0) == WAIT_TIMEOUT) {
        ResetEvent(ioEvt);
        OVERLAPPED ovConnect{};
        ovConnect.hEvent = ioEvt;
        BOOL connected = ConnectNamedPipe(m_pipe, &ovConnect);
        if (!connected) {
            const DWORD err = GetLastError();
            if (err == ERROR_PIPE_CONNECTED) {
                connected = TRUE;
            } else if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = {ioEvt, m_stopEvent};
                const DWORD w = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                if (w == WAIT_OBJECT_0 + 1) {
                    CancelIoEx(m_pipe, &ovConnect);
                    DWORD unused = 0;
                    GetOverlappedResult(m_pipe, &ovConnect, &unused, TRUE);
                    break;
                }
                DWORD unused = 0;
                if (GetOverlappedResult(m_pipe, &ovConnect, &unused, FALSE)) {
                    connected = TRUE;
                }
            } else {
                WaitForSingleObject(m_stopEvent, 50);
                continue;
            }
        }
        if (!connected) continue;

        {
            std::lock_guard<std::mutex> lock(m_writeMutex);
            m_clientConnected = true;
        }
        readBuf.clear();
        bool discardUntilNewline = false;

        while (WaitForSingleObject(m_stopEvent, 0) == WAIT_TIMEOUT) {
            ResetEvent(ioEvt);
            OVERLAPPED ovRead{};
            ovRead.hEvent = ioEvt;
            DWORD bytesRead = 0;
            BOOL ok = ReadFile(m_pipe, chunk, sizeof(chunk), &bytesRead, &ovRead);
            if (!ok) {
                const DWORD err = GetLastError();
                if (err == ERROR_IO_PENDING) {
                    HANDLE waits[2] = {ioEvt, m_stopEvent};
                    const DWORD w = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                    if (w == WAIT_OBJECT_0 + 1) {
                        CancelIoEx(m_pipe, &ovRead);
                        DWORD unused = 0;
                        GetOverlappedResult(m_pipe, &ovRead, &unused, TRUE);
                        break;
                    }
                    if (!GetOverlappedResult(m_pipe, &ovRead, &bytesRead, FALSE) || bytesRead == 0) {
                        break;
                    }
                } else {
                    break;
                }
            } else if (bytesRead == 0) {
                break;
            }

            const char* data = chunk;
            size_t len = bytesRead;
            if (discardUntilNewline) {
                const void* nl = std::memchr(data, '\n', len);
                if (!nl) continue;
                const size_t skip = static_cast<const char*>(nl) - data + 1;
                data += skip;
                len -= skip;
                discardUntilNewline = false;
            }
            if (readBuf.size() + len > kMaxLineBytes) {
                readBuf.clear();
                const void* nl = std::memchr(data, '\n', len);
                if (!nl) discardUntilNewline = true;
                std::lock_guard<std::mutex> wlock(m_writeMutex);
                writeLineLocked("{\"ok\":false,\"error\":\"line_too_large\"}\n");
                continue;
            }
            readBuf.append(data, len);

            size_t nlPos = 0;
            while ((nlPos = readBuf.find('\n')) != std::string::npos) {
                std::string line = readBuf.substr(0, nlPos);
                readBuf.erase(0, nlPos + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;

                nlohmann::json msg = nlohmann::json::parse(line, nullptr, false);
                if (msg.is_discarded() || !msg.is_object()) {
                    std::lock_guard<std::mutex> wlock(m_writeMutex);
                    writeLineLocked("{\"ok\":false,\"error\":\"invalid_json\"}\n");
                    continue;
                }

                {
                    std::lock_guard<std::mutex> qlock(m_queueMutex);
                    m_queue.push_back(std::move(msg));
                }
                SetEvent(m_wakeEvent);
                if (m_notifyHwnd && m_notifyMsg != 0) {
                    PostMessageW(m_notifyHwnd, m_notifyMsg, 0, 0);
                }
            }
        }

        {
            std::lock_guard<std::mutex> lock(m_writeMutex);
            m_clientConnected = false;
            DisconnectNamedPipe(m_pipe);
        }
    }

    CloseHandle(ioEvt);
}

} // namespace ba
