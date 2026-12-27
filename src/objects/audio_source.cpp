#include "beam/objects/audio_source.h"

#include <algorithm>

namespace beam {

AudioSource::AudioSource(SharedManager manager, const std::string &name,
                          const std::string &soundPath, float volume,
                          float pitch, float pan)
    : GameObject(name), volume(volume), pitch(pitch), pan(pan) {
  std::string assetKey = soundPath + "Sound";
  if (!manager->hasAsset(assetKey)) {
    manager->ensureAudioDevice();
    manager->setAsset<Sound>(assetKey, LoadSound(soundPath.c_str()));
  }
  sound = manager->getAsset<Sound>(assetKey);

  SetSoundVolume(sound, volume);
  SetSoundPitch(sound, pitch);
  SetSoundPan(sound, pan);
}

void AudioSource::update(float delta, SharedManager manager) {
  GameObject::update(delta, manager);
  if (updateCallback) {
    updateCallback(delta, this, manager);
  }
}

AudioSource::~AudioSource() { unloadVoices(); }

void AudioSource::unloadVoices() {
  if (IsAudioDeviceReady()) {
    for (Sound &voice : voices)
      UnloadSoundAlias(voice);
  }
  voices.clear();
  nextVoice = 0;
  voiceManager = nullptr;
}

void AudioSource::setVoices(SharedManager manager, int count) {
  stop();
  unloadVoices();
  for (int i = 0; i < count; i++)
    voices.push_back(LoadSoundAlias(sound));
  if (!voices.empty())
    voiceManager = manager;
  setVolume(volume);
  setPitch(pitch);
  setPan(pan);
}

void AudioSource::play() {
  if (voices.empty()) {
    PlaySound(sound);
    return;
  }
  PlaySound(voices[nextVoice]);
  nextVoice = (nextVoice + 1) % voices.size();
}

void AudioSource::stop() { eachSound(StopSound); }

void AudioSource::pause() { eachSound(PauseSound); }

void AudioSource::resume() { eachSound(ResumeSound); }

bool AudioSource::isPlaying() const {
  if (voices.empty())
    return IsSoundPlaying(sound);
  return std::any_of(voices.begin(), voices.end(), IsSoundPlaying);
}

void AudioSource::setVolume(float volume) {
  this->volume = volume;
  eachSound([&](Sound s) { SetSoundVolume(s, volume); });
}

void AudioSource::setPitch(float pitch) {
  this->pitch = pitch;
  eachSound([&](Sound s) { SetSoundPitch(s, pitch); });
}

void AudioSource::setPan(float pan) {
  this->pan = pan;
  eachSound([&](Sound s) { SetSoundPan(s, pan); });
}

float AudioSource::getVolume() const { return volume; }

float AudioSource::getPitch() const { return pitch; }

float AudioSource::getPan() const { return pan; }

void AudioSource::onUpdate(
    std::function<void(float, AudioSource *, SharedManager)> callback) {
  updateCallback = callback;
}

} // namespace beam
