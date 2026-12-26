#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

struct ma_engine;
struct ma_resource_manager;
struct ma_sound;

namespace ba {

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool init();
    void shutdown();

    bool playBgm(const std::filesystem::path& filePath, bool loop = true);
    void stopBgm();
    void setVolume(float volume01);
    void setMuted(bool muted);
    void setPaused(bool paused);
    void setBgmDuckFactor(float factor01);
    void update(float dtSeconds);

    bool playVoice(const std::filesystem::path& filePath);
    void stopVoice();
    bool isVoicePlaying() const;
    float voiceDurationMs() const;
    float voicePositionSec() const;
    void setVoiceVolume(float volume01);

    // Decodes any miniaudio-supported file (Ogg Vorbis, Ogg Opus, WAV, MP3, FLAC)
    // into a 30 Hz normalized RMS envelope [0..1] for lip-sync.
    static std::vector<float> decodeRmsEnvelope30Hz(const std::filesystem::path& filePath);

    float volume() const;
    float voiceVolume() const;
    float currentBgmDuckGain() const;
    bool isMuted() const;
    bool isPaused() const;
    bool isBgmLoaded() const;
    bool isBgmPlaying() const;
    float bgmCursorSeconds() const;
    std::string currentTrackName() const;

private:
    void stopBgmLocked();
    void stopVoiceLocked();
    bool isVoicePlayingLocked() const;
    void applyGainLocked();

    mutable std::mutex m_mutex;
    ma_resource_manager* m_resourceManager = nullptr;
    ma_engine* m_engine = nullptr;
    ma_sound* m_bgmSound = nullptr;
    ma_sound* m_voiceSound = nullptr;

    bool m_initialized = false;
    bool m_bgmLoaded = false;
    bool m_voiceLoaded = false;
    bool m_voicePausedBySystem = false;
    bool m_muted = false;
    bool m_paused = false;
    float m_volume = 0.10f;
    float m_voiceVolume = 0.30f;
    float m_bgmDuckFactor = 0.55f;
    float m_currentDuckGain = 1.0f;
    float m_voiceDurationMs = 0.0f;
    std::filesystem::path m_bgmPath;
    std::string m_trackName;
};

} // namespace ba
