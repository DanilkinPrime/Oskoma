#include "oskoma/Audio.h"

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include <cstdio>
#include <vector>

namespace oskoma {
namespace {

// ma_sound must not move in memory, so each voice lives on the heap.
struct VoiceDeleter {
    void operator()(ma_sound* sound) const {
        ma_sound_uninit(sound);
        delete sound;
    }
};
struct Sound {
    std::vector<std::unique_ptr<ma_sound, VoiceDeleter>> voices;
    size_t next = 0;
};

} // namespace

struct Audio::Impl {
    ma_engine engine{};
    bool ready = false;
    std::vector<Sound> sounds;

    bool Valid(SoundId id) const { return ready && id >= 0 && id < static_cast<int>(sounds.size()); }
};

Audio::Audio() : m_impl(std::make_unique<Impl>()) {}
Audio::~Audio() { Shutdown(); }

bool Audio::Init() {
    if (m_impl->ready) return true;
    m_impl->ready = ma_engine_init(nullptr, &m_impl->engine) == MA_SUCCESS;
    if (!m_impl->ready) std::fprintf(stderr, "No audio device, running without sound\n");
    return m_impl->ready;
}

void Audio::Shutdown() {
    if (!m_impl->ready) return;
    m_impl->sounds.clear();   // voices must go before the engine
    ma_engine_uninit(&m_impl->engine);
    m_impl->ready = false;
}

Audio::SoundId Audio::Load(const std::string& path, int voices) {
    if (!m_impl->ready) return -1;
    Sound sound;
    for (int i = 0; i < voices; ++i) {
        auto voice = std::make_unique<ma_sound>();
        if (ma_sound_init_from_file(&m_impl->engine, path.c_str(), MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION,
                                    nullptr, nullptr, voice.get()) != MA_SUCCESS) {
            std::fprintf(stderr, "Cannot load sound '%s'\n", path.c_str());
            return -1;
        }
        sound.voices.emplace_back(voice.release());
    }
    if (sound.voices.empty()) return -1;
    m_impl->sounds.push_back(std::move(sound));
    return static_cast<SoundId>(m_impl->sounds.size()) - 1;
}

void Audio::Play(SoundId id, float volume, float pitch) {
    if (!m_impl->Valid(id)) return;
    Sound& sound = m_impl->sounds[id];
    ma_sound* voice = sound.voices[sound.next].get();   // reuse the oldest voice
    sound.next = (sound.next + 1) % sound.voices.size();
    ma_sound_stop(voice);
    ma_sound_seek_to_pcm_frame(voice, 0);
    ma_sound_set_volume(voice, volume);
    ma_sound_set_pitch(voice, pitch);
    ma_sound_start(voice);
}

void Audio::PlayLoop(SoundId id, float volume) {
    if (!m_impl->Valid(id)) return;
    ma_sound* voice = m_impl->sounds[id].voices.front().get();
    ma_sound_set_looping(voice, MA_TRUE);
    ma_sound_set_volume(voice, volume);
    ma_sound_start(voice);
}

void Audio::Stop(SoundId id) {
    if (!m_impl->Valid(id)) return;
    for (auto& voice : m_impl->sounds[id].voices) ma_sound_stop(voice.get());
}

void Audio::SetMasterVolume(float volume) {
    if (m_impl->ready) ma_engine_set_volume(&m_impl->engine, volume);
}

} // namespace oskoma
