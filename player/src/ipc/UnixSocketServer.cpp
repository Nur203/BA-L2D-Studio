#include "ipc/UnixSocketServer.h"

#ifndef _WIN32
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace ba {

UnixSocketServer::~UnixSocketServer() {
    stop();
}

std::string UnixSocketServer::defaultSocketPathForCurrentProcess() {
#ifndef _WIN32
    const char* runtimeDir = std::getenv("XDG_RUNTIME_DIR");
    const std::string base = (runtimeDir && *runtimeDir) ? std::string(runtimeDir) : std::string("/tmp");
    return base + "/ba-l2d-player-" + std::to_string(static_cast<long>(::getpid())) + ".sock";
#else
    return {};
#endif
}

std::string UnixSocketServer::normalizeSocketPath(const std::string& path) {
    return (path.empty() || path == "auto") ? defaultSocketPathForCurrentProcess() : path;
}

bool UnixSocketServer::start(const std::string& socketPath) {
#ifndef _WIN32
    stop();
    m_socketPath = normalizeSocketPath(socketPath);
    if (m_socketPath.empty()) return false;

    sockaddr_un addr{};
    if (m_socketPath.size() >= sizeof(addr.sun_path)) {
        std::fprintf(stderr, "[UnixSocketServer] Socket path too long: %s\n", m_socketPath.c_str());
        return false;
    }

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        std::fprintf(stderr, "[UnixSocketServer] socket() failed: %s\n", std::strerror(errno));
        return false;
    }

    ::unlink(m_socketPath.c_str());
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, m_socketPath.c_str(), m_socketPath.size() + 1);

    if (::bind(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::fprintf(stderr, "[UnixSocketServer] bind(%s) failed: %s\n", m_socketPath.c_str(), std::strerror(errno));
        ::close(fd);
        return false;
    }

    if (::listen(fd, 4) < 0) {
        std::fprintf(stderr, "[UnixSocketServer] listen() failed: %s\n", std::strerror(errno));
        ::close(fd);
        ::unlink(m_socketPath.c_str());
        return false;
    }

    m_listenFd = fd;
    m_stopRequested.store(false, std::memory_order_release);
    m_running.store(true, std::memory_order_release);
    m_thread = std::thread(&UnixSocketServer::threadMain, this);
    return true;
#else
    (void)socketPath;
    return false;
#endif
}

void UnixSocketServer::stop() {
#ifndef _WIN32
    m_stopRequested.store(true, std::memory_order_release);
    if (m_listenFd >= 0) {
        ::shutdown(m_listenFd, SHUT_RDWR);
    }
    {
        std::lock_guard<std::mutex> lock(m_writeMutex);
        if (m_clientFd >= 0) {
            ::shutdown(m_clientFd, SHUT_RDWR);
        }
    }
    if (m_thread.joinable()) {
        m_thread.join();
    }
    if (m_listenFd >= 0) {
        ::close(m_listenFd);
        m_listenFd = -1;
    }
    {
        std::lock_guard<std::mutex> lock(m_writeMutex);
        if (m_clientFd >= 0) {
            ::close(m_clientFd);
            m_clientFd = -1;
        }
    }
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        m_queue.clear();
    }
    if (!m_socketPath.empty()) {
        ::unlink(m_socketPath.c_str());
    }
    m_running.store(false, std::memory_order_release);
#endif
}

std::vector<nlohmann::json> UnixSocketServer::drainCommands() {
    std::vector<nlohmann::json> out;
    std::lock_guard<std::mutex> lock(m_queueMutex);
    out.reserve(m_queue.size());
    while (!m_queue.empty()) {
        out.push_back(std::move(m_queue.front()));
        m_queue.pop_front();
    }
    return out;
}

void UnixSocketServer::sendResponse(const nlohmann::json& resp) {
#ifndef _WIN32
    std::lock_guard<std::mutex> lock(m_writeMutex);
    writeLineLocked(resp.dump());
#else
    (void)resp;
#endif
}

#ifndef _WIN32
void UnixSocketServer::writeLineLocked(const std::string& line) {
    if (m_clientFd < 0) return;
    std::string payload = line;
    payload.push_back('\n');
    size_t sent = 0;
    while (sent < payload.size()) {
        const ssize_t n = ::send(m_clientFd, payload.data() + sent, payload.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        sent += static_cast<size_t>(n);
    }
}

void UnixSocketServer::handleClient(int clientFd) {
    timeval tv{};
    tv.tv_sec = 0;
    tv.tv_usec = 200000;
    ::setsockopt(clientFd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    {
        std::lock_guard<std::mutex> lock(m_writeMutex);
        m_clientFd = clientFd;
    }

    constexpr size_t kMaxLineBytes = 1024 * 1024;
    std::string accum;
    bool discardUntilNewline = false;
    char buf[4096];
    while (!m_stopRequested.load(std::memory_order_acquire)) {
        pollfd pfd{clientFd, POLLIN, 0};
        const int pr = ::poll(&pfd, 1, 100);
        if (pr == 0) continue;
        if (pr < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if ((pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) && !(pfd.revents & POLLIN)) {
            break;
        }

        const ssize_t n = ::recv(clientFd, buf, sizeof(buf), 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }

        const char* data = buf;
        size_t len = static_cast<size_t>(n);
        if (discardUntilNewline) {
            const void* nl = std::memchr(data, '\n', len);
            if (!nl) continue;
            const size_t skip = static_cast<const char*>(nl) - data + 1;
            data += skip;
            len -= skip;
            discardUntilNewline = false;
        }
        if (accum.size() + len > kMaxLineBytes) {
            accum.clear();
            const void* nl = std::memchr(data, '\n', len);
            if (!nl) discardUntilNewline = true;
            std::lock_guard<std::mutex> lock(m_writeMutex);
            writeLineLocked("{\"ok\":false,\"error\":\"line_too_large\"}");
            continue;
        }
        accum.append(data, len);
        size_t pos = 0;
        while ((pos = accum.find('\n')) != std::string::npos) {
            std::string line = accum.substr(0, pos);
            accum.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;

            auto parsed = nlohmann::json::parse(line, nullptr, false);
            if (parsed.is_object()) {
                std::lock_guard<std::mutex> lock(m_queueMutex);
                m_queue.push_back(std::move(parsed));
            } else {
                std::lock_guard<std::mutex> lock(m_writeMutex);
                writeLineLocked("{\"ok\":false,\"error\":\"invalid_json\"}");
            }
        }
    }

    {
        std::lock_guard<std::mutex> lock(m_writeMutex);
        if (m_clientFd == clientFd) {
            ::close(m_clientFd);
            m_clientFd = -1;
        }
    }
}

void UnixSocketServer::threadMain() {
    while (!m_stopRequested.load(std::memory_order_acquire)) {
        if (m_listenFd < 0) break;
        pollfd pfd{m_listenFd, POLLIN, 0};
        const int pr = ::poll(&pfd, 1, 100);
        if (pr == 0) continue;
        if (pr < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) break;

        const int clientFd = ::accept(m_listenFd, nullptr, nullptr);
        if (clientFd < 0) {
            if (errno == EINTR) continue;
            break;
        }
        handleClient(clientFd);
    }
    m_running.store(false, std::memory_order_release);
}
#endif

} // namespace ba
