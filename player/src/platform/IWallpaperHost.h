#pragma once

#include <cstdint>

namespace ba::platform {

class IWallpaperHost {
public:
    virtual ~IWallpaperHost() = default;

    virtual void stop() = 0;

    virtual void setManualPaused(bool paused) = 0;
    virtual void setSessionLockedForTest(bool locked) = 0;
    virtual void setTargetFpsHint(int fps) = 0;
    virtual void setAutoPauseEnabled(bool enabled) = 0;
    virtual void checkFullscreenAutoPause() = 0;

    virtual bool isRunning() const = 0;
    virtual bool isManualPaused() const = 0;
    virtual bool isAutoPaused() const = 0;
    virtual bool isSessionLocked() const = 0;
    virtual bool isEffectivelyPaused() const = 0;
    virtual bool hasMouseHook() const = 0;

    virtual const char* attachModeName() const = 0;
    virtual uint32_t width() const = 0;
    virtual uint32_t height() const = 0;
};

} // namespace ba::platform
