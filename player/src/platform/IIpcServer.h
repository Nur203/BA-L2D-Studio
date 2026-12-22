#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace ba::platform {

class IIpcServer {
public:
    virtual ~IIpcServer() = default;

    virtual void stop() = 0;

    virtual std::vector<nlohmann::json> drainCommands() = 0;
    virtual void sendResponse(const nlohmann::json& resp) = 0;

    virtual bool isRunning() const = 0;
    virtual std::string pipeNameUtf8() const = 0;
};

} // namespace ba::platform
