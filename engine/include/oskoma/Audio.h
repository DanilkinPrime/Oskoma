#pragma once
#include <memory>
#include <string>

namespace oskoma {

// WAV, MP3 and FLAC. Without an audio device every call is a harmless no-op.
class Audio {
public:
    using SoundId = int;   // -1 means "not loaded"

    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    bool Init();           // false if no audio device can be opened
    void Shutdown();

    // voices = how many copies of this sound can overlap.
    SoundId Load(const std::string& path, int voices = 8);
    void Play(SoundId id, float volume = 1.0f, float pitch = 1.0f);
    void PlayLoop(SoundId id, float volume = 1.0f);
    void Stop(SoundId id);
    void SetMasterVolume(float volume);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace oskoma
