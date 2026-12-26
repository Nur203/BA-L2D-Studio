#include "audio/AudioEngine.h"

#include <miniaudio.h>
#include <miniaudio_libopus.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace ba {

namespace {

std::string pathToUtf8(const std::filesystem::path& p) {
    const std::u8string u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

ma_result ma_decoding_backend_init__libopus(
    void* pUserData,
    ma_read_proc onRead,
    ma_seek_proc onSeek,
    ma_tell_proc onTell,
    void* pReadSeekTellUserData,
    const ma_decoding_backend_config* pConfig,
    const ma_allocation_callbacks* pAllocationCallbacks,
    ma_data_source** ppBackend) {
    (void)pUserData;
    auto* pOpus = static_cast<ma_libopus*>(ma_malloc(sizeof(ma_libopus), pAllocationCallbacks));
    if (!pOpus) return MA_OUT_OF_MEMORY;

    ma_result res = ma_libopus_init(onRead, onSeek, onTell, pReadSeekTellUserData, pConfig, pAllocationCallbacks, pOpus);
    if (res != MA_SUCCESS) {
        ma_free(pOpus, pAllocationCallbacks);
        return res;
    }
    *ppBackend = pOpus;
    return MA_SUCCESS;
}

void ma_decoding_backend_uninit__libopus(
    void* pUserData,
    ma_data_source* pBackend,
    const ma_allocation_callbacks* pAllocationCallbacks) {
    (void)pUserData;
    ma_libopus_uninit(reinterpret_cast<ma_libopus*>(pBackend), pAllocationCallbacks);
    ma_free(pBackend, pAllocationCallbacks);
}

ma_decoding_backend_vtable g_ma_decoding_backend_vtable_libopus = {
    ma_decoding_backend_init__libopus,
    nullptr,
    nullptr,
    nullptr,
    ma_decoding_backend_uninit__libopus
};

} // namespace

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized) return true;

    // Register custom Ogg Opus decoding backend so Blue Archive .ogg (Opus) files stream natively
    static ma_decoding_backend_vtable* kCustomDecoders[] = {
        &g_ma_decoding_backend_vtable_libopus
    };

    m_resourceManager = new ma_resource_manager();
    ma_resource_manager_config rmCfg = ma_resource_manager_config_init();
    rmCfg.jobThreadCount = 1;
    rmCfg.decodedFormat = ma_format_f32;
    rmCfg.decodedChannels = 0;
    rmCfg.decodedSampleRate = 48000;
    rmCfg.ppCustomDecodingBackendVTables = kCustomDecoders;
    rmCfg.customDecodingBackendCount = static_cast<ma_uint32>(std::size(kCustomDecoders));
    rmCfg.pCustomDecodingBackendUserData = nullptr;

    if (ma_resource_manager_init(&rmCfg, m_resourceManager) != MA_SUCCESS) {
        delete m_resourceManager;
        m_resourceManager = nullptr;
        return false;
    }

    m_engine = new ma_engine();
    ma_engine_config engCfg = ma_engine_config_init();
    engCfg.pResourceManager = m_resourceManager;

    if (ma_engine_init(&engCfg, m_engine) != MA_SUCCESS) {
        ma_resource_manager_uninit(m_resourceManager);
        delete m_resourceManager;
        m_resourceManager = nullptr;
        delete m_engine;
        m_engine = nullptr;
        return false;
    }

    m_initialized = true;
    return true;
}

void AudioEngine::shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized && m_engine) {
        ma_engine_stop(m_engine);
    }
    stopVoiceLocked();
    stopBgmLocked();
    if (m_initialized && m_engine) {
        ma_engine_uninit(m_engine);
    }
    delete m_engine;
    m_engine = nullptr;

    if (m_resourceManager) {
        ma_resource_manager_uninit(m_resourceManager);
        delete m_resourceManager;
        m_resourceManager = nullptr;
    }
    m_initialized = false;
}

bool AudioEngine::playBgm(const std::filesystem::path& filePath, bool loop) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized || filePath.empty()) return false;

    std::error_code ec;
    if (!std::filesystem::is_regular_file(filePath, ec)) return false;

    if (m_bgmLoaded && m_bgmSound && m_bgmPath == filePath) {
        ma_sound_set_looping(m_bgmSound, loop ? MA_TRUE : MA_FALSE);
        applyGainLocked();
        if (!m_paused && ma_sound_is_playing(m_bgmSound) != MA_TRUE) {
            ma_sound_start(m_bgmSound);
        }
        return true;
    }

    stopBgmLocked();

    m_bgmSound = new ma_sound{};
    const ma_uint32 flags = MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_SPATIALIZATION;
#ifdef _WIN32
    const std::wstring wpath = filePath.wstring();
    ma_result res = ma_sound_init_from_file_w(
        m_engine, wpath.c_str(), flags, nullptr, nullptr, m_bgmSound);
#else
    const std::string u8path = pathToUtf8(filePath);
    ma_result res = ma_sound_init_from_file(
        m_engine, u8path.c_str(), flags, nullptr, nullptr, m_bgmSound);
#endif
    if (res != MA_SUCCESS) {
        std::fprintf(stderr, "[Audio] Failed to load BGM %s (err=%d)\n", pathToUtf8(filePath).c_str(), static_cast<int>(res));
        delete m_bgmSound;
        m_bgmSound = nullptr;
        return false;
    }

    ma_sound_set_looping(m_bgmSound, loop ? MA_TRUE : MA_FALSE);
    m_bgmLoaded = true;
    m_bgmPath = filePath;
    m_trackName = pathToUtf8(filePath.filename());
    applyGainLocked();
    if (!m_paused) {
        ma_sound_start(m_bgmSound);
    }
    return true;
}

void AudioEngine::stopBgm() {
    std::lock_guard<std::mutex> lock(m_mutex);
    stopBgmLocked();
}

void AudioEngine::stopBgmLocked() {
    if (m_bgmLoaded && m_bgmSound) {
        ma_sound_stop(m_bgmSound);
        ma_sound_uninit(m_bgmSound);
    }
    delete m_bgmSound;
    m_bgmSound = nullptr;
    m_bgmLoaded = false;
    m_bgmPath.clear();
    m_trackName.clear();
}

bool AudioEngine::playVoice(const std::filesystem::path& filePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized || filePath.empty()) return false;

    std::error_code ec;
    if (!std::filesystem::is_regular_file(filePath, ec)) return false;

    stopVoiceLocked();

    m_voiceSound = new ma_sound{};
#ifdef _WIN32
    const std::wstring wpath = filePath.wstring();
    ma_result res = ma_sound_init_from_file_w(
        m_engine, wpath.c_str(), MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, nullptr, m_voiceSound);
#else
    const std::string u8path = pathToUtf8(filePath);
    ma_result res = ma_sound_init_from_file(
        m_engine, u8path.c_str(), MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, nullptr, m_voiceSound);
#endif
    if (res != MA_SUCCESS) {
        std::fprintf(stderr, "[Audio] Failed to load voice %s (err=%d)\n", pathToUtf8(filePath).c_str(), static_cast<int>(res));
        delete m_voiceSound;
        m_voiceSound = nullptr;
        return false;
    }

    float lenSec = 0.0f;
    if (ma_sound_get_length_in_seconds(m_voiceSound, &lenSec) == MA_SUCCESS &&
        std::isfinite(lenSec) && lenSec > 0.0f) {
        m_voiceDurationMs = lenSec * 1000.0f;
    } else {
        m_voiceDurationMs = 0.0f;
    }

    m_voiceLoaded = true;
    applyGainLocked();
    if (m_paused) {
        m_voicePausedBySystem = true;
    } else {
        m_voicePausedBySystem = false;
        ma_sound_start(m_voiceSound);
    }
    return true;
}

void AudioEngine::stopVoice() {
    std::lock_guard<std::mutex> lock(m_mutex);
    stopVoiceLocked();
}

void AudioEngine::stopVoiceLocked() {
    if (m_voiceLoaded && m_voiceSound) {
        ma_sound_stop(m_voiceSound);
        ma_sound_uninit(m_voiceSound);
    }
    delete m_voiceSound;
    m_voiceSound = nullptr;
    m_voiceLoaded = false;
    m_voicePausedBySystem = false;
    m_voiceDurationMs = 0.0f;
}

bool AudioEngine::isVoicePlaying() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return isVoicePlayingLocked();
}

bool AudioEngine::isVoicePlayingLocked() const {
    if (!m_voiceLoaded || !m_voiceSound) return false;
    return ma_sound_is_playing(m_voiceSound) == MA_TRUE;
}

float AudioEngine::voiceDurationMs() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_voiceDurationMs;
}

float AudioEngine::voicePositionSec() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_voiceLoaded || !m_voiceSound) return 0.0f;
    float sec = 0.0f;
    if (ma_sound_get_cursor_in_seconds(m_voiceSound, &sec) == MA_SUCCESS &&
        std::isfinite(sec) && sec >= 0.0f) {
        return sec;
    }
    return 0.0f;
}

std::vector<float> AudioEngine::decodeRmsEnvelope30Hz(const std::filesystem::path& filePath) {
    std::vector<float> env;
    if (filePath.empty()) return env;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(filePath, ec)) return env;

    static ma_decoding_backend_vtable* kCustomDecoders[] = {
        &g_ma_decoding_backend_vtable_libopus
    };
    constexpr ma_uint32 kSampleRate = 48000;
    constexpr ma_uint32 kBinFrames = kSampleRate / 30;  // 1600 frames = 30 Hz

    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, kSampleRate);
    cfg.ppCustomBackendVTables = kCustomDecoders;
    cfg.customBackendCount = static_cast<ma_uint32>(std::size(kCustomDecoders));
    cfg.pCustomBackendUserData = nullptr;

    ma_decoder decoder{};
#ifdef _WIN32
    const std::wstring wpath = filePath.wstring();
    ma_result res = ma_decoder_init_file_w(wpath.c_str(), &cfg, &decoder);
#else
    const std::string u8path = pathToUtf8(filePath);
    ma_result res = ma_decoder_init_file(u8path.c_str(), &cfg, &decoder);
#endif
    if (res != MA_SUCCESS) return env;

    float pcm[4096];
    double sumSq = 0.0;
    ma_uint32 binCount = 0;

    for (;;) {
        ma_uint64 framesRead = 0;
        const ma_result r = ma_decoder_read_pcm_frames(&decoder, pcm, std::size(pcm), &framesRead);
        if (framesRead == 0) break;
        for (ma_uint64 i = 0; i < framesRead; ++i) {
            const double s = static_cast<double>(pcm[i]);
            sumSq += s * s;
            ++binCount;
            if (binCount >= kBinFrames) {
                const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(binCount)));
                env.push_back(std::clamp(rms * 2.4f, 0.0f, 1.0f));
                sumSq = 0.0;
                binCount = 0;
            }
        }
        if (r != MA_SUCCESS) break;
    }
    if (binCount > 0) {
        const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(binCount)));
        env.push_back(std::clamp(rms * 2.4f, 0.0f, 1.0f));
    }
    ma_decoder_uninit(&decoder);
    return env;
}

float AudioEngine::volume() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_volume;
}

float AudioEngine::voiceVolume() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_voiceVolume;
}

float AudioEngine::currentBgmDuckGain() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_currentDuckGain;
}

bool AudioEngine::isMuted() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_muted;
}

bool AudioEngine::isPaused() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_paused;
}

bool AudioEngine::isBgmLoaded() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_bgmLoaded;
}

bool AudioEngine::isBgmPlaying() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_bgmLoaded && m_bgmSound && ma_sound_is_playing(m_bgmSound) == MA_TRUE;
}

float AudioEngine::bgmCursorSeconds() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_bgmLoaded || !m_bgmSound) return 0.0f;
    float sec = 0.0f;
    if (ma_sound_get_cursor_in_seconds(m_bgmSound, &sec) == MA_SUCCESS &&
        std::isfinite(sec) && sec >= 0.0f) {
        return sec;
    }
    return 0.0f;
}

std::string AudioEngine::currentTrackName() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_trackName;
}

void AudioEngine::setVolume(float volume01) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_volume = std::clamp(volume01, 0.0f, 1.0f);
    applyGainLocked();
}

void AudioEngine::setVoiceVolume(float volume01) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_voiceVolume = std::clamp(volume01, 0.0f, 1.0f);
    applyGainLocked();
}

void AudioEngine::setMuted(bool muted) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_muted = muted;
    applyGainLocked();
}

void AudioEngine::setPaused(bool paused) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_paused == paused) return;
    m_paused = paused;
    if (m_paused) {
        if (m_bgmLoaded && m_bgmSound) {
            ma_sound_stop(m_bgmSound);
        }
        if (m_voiceLoaded && m_voiceSound && ma_sound_is_playing(m_voiceSound) == MA_TRUE) {
            m_voicePausedBySystem = true;
            ma_sound_stop(m_voiceSound);
        }
        if (m_initialized && m_engine) {
            ma_engine_stop(m_engine);
        }
    } else {
        if (m_initialized && m_engine) {
            ma_engine_start(m_engine);
        }
        if (m_bgmLoaded && m_bgmSound) {
            ma_sound_start(m_bgmSound);
        }
        if (m_voicePausedBySystem && m_voiceLoaded && m_voiceSound) {
            m_voicePausedBySystem = false;
            ma_sound_start(m_voiceSound);
        }
    }
}

void AudioEngine::setBgmDuckFactor(float factor01) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_bgmDuckFactor = std::clamp(factor01, 0.0f, 1.0f);
}

void AudioEngine::update(float dtSeconds) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_voiceLoaded && m_voiceSound && !m_paused && !m_voicePausedBySystem &&
        ma_sound_at_end(m_voiceSound) == MA_TRUE) {
        stopVoiceLocked();
    }
    const float dt = std::isfinite(dtSeconds) ? std::max(0.0f, dtSeconds) : 0.0f;
    const float target = (!m_paused && isVoicePlayingLocked()) ? m_bgmDuckFactor : 1.0f;
    const float rate = (target < m_currentDuckGain) ? 10.0f : 3.5f;
    const float alpha = 1.0f - std::exp(-rate * dt);
    const float next = m_currentDuckGain + (target - m_currentDuckGain) * alpha;
    if (std::abs(next - m_currentDuckGain) > 1e-4f) {
        m_currentDuckGain = next;
        applyGainLocked();
    }
}

void AudioEngine::applyGainLocked() {
    if (m_bgmLoaded && m_bgmSound) {
        ma_sound_set_volume(m_bgmSound, m_muted ? 0.0f : (m_volume * m_currentDuckGain));
    }
    if (m_voiceLoaded && m_voiceSound) {
        ma_sound_set_volume(m_voiceSound, m_muted ? 0.0f : m_voiceVolume);
    }
}

} // namespace ba
