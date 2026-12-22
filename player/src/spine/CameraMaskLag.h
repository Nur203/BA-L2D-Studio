#pragma once

#include "core/CharacterConfig.h"

#include <string>

namespace spine {
class Bone;
class Skeleton;
} // namespace spine

namespace ba {

struct MaskLagOffset {
    float x = 0.0f;
    float y = 0.0f;
    float scale = 1.0f;
};

spine::Bone* findBoneCaseInsensitive(spine::Skeleton* skeleton, const std::string& boneName);
bool matchSlotPattern(const std::string& slotName, const std::string& pattern);

class CameraMaskLag {
public:
    void reset();

    void update(spine::Skeleton* skeleton,
                const std::string& track0AnimName,
                bool hasStartedIdle,
                const CharacterConfig& cfg,
                float baseL2dScale,
                float canvasW,
                float canvasH,
                float elapsedTime);

    const MaskLagOffset& offset() const { return m_offset; }
    const std::string& cameraBoneName() const { return m_cameraBoneName; }
    const std::string& panBoneName() const { return m_panBoneName; }
    int cutCount() const { return m_cutCount; }

private:
    bool m_initialized = false;
    spine::Skeleton* m_skeletonRef = nullptr;
    spine::Bone* m_camBone = nullptr;
    spine::Bone* m_panBone = nullptr;
    std::string m_cameraBoneName;
    std::string m_panBoneName;
    float m_anchorPanX = 0.0f;
    float m_anchorPanY = 0.0f;
    float m_anchorScaleX = 1.0f;
    float m_anchorScaleY = 1.0f;
    float m_prevPanX = 0.0f;
    float m_prevPanY = 0.0f;
    float m_prevScaleX = 1.0f;
    float m_prevScaleY = 1.0f;
    int m_cutSettleFrames = 0;
    int m_cutCount = 0;
    MaskLagOffset m_offset;
};

} // namespace ba
