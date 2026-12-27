#include "beam/objects/audio_source.h"

#include "audio/placed_voice.h"

#include <algorithm>

namespace beam {

AudioSource::AudioSource(SharedManager manager, const std::string &name,
                          const std::string &soundPath, float volume,
                          float pitch, float pan)
    : GameObject(name), ownManager(manager), volume(volume), pitch(pitch),
      pan(pan) {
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
    for (Voice &voice : voices) {
      voice.placed.reset(); // It has to let go of the sound first.
      UnloadSoundAlias(voice.sound);
    }
  }
  voices.clear();
  nextVoice = 0;
  voiceManager = nullptr;
}

void AudioSource::setVoices(SharedManager manager, int count) {
  stop();
  unloadVoices();
  // A sound that did not load has nothing to copy. LoadSoundAlias() does not
  // check for that, and crashes.
  for (int i = 0; i < count && sound.stream.buffer; i++) {
    Sound alias = LoadSoundAlias(sound);
    if (alias.stream.buffer)
      voices.push_back({alias, nullptr});
  }
  if (!voices.empty())
    voiceManager = manager;
  setVolume(volume);
  setPitch(pitch);
  setPan(pan);
}

void AudioSource::play() {
  if (placedNext && voices.empty()) {
    if (SharedManager manager = ownManager.lock())
      setVoices(manager, 1);
  }
  if (voices.empty()) {
    PlaySound(sound);
    return;
  }
  Voice &voice = voices[nextVoice];
  nextVoice = (nextVoice + 1) % voices.size();
  if (placedNext) {
    // Or the end of what it played last would jump to the new place.
    StopSound(voice.sound);
    if (!voice.placed) {
      voice.placed = std::make_shared<PlacedVoice>(voice.sound);
      SetSoundPan(voice.sound, 0.0f);
    }
    voice.placed->start(placement());
  } else if (voice.placed) {
    StopSound(voice.sound);
    voice.placed.reset();
    SetSoundPan(voice.sound, pan);
  }
  PlaySound(voice.sound);
}

void AudioSource::stop() { eachSound(StopSound); }

void AudioSource::pause() { eachSound(PauseSound); }

void AudioSource::resume() { eachSound(ResumeSound); }

bool AudioSource::isPlaying() const {
  if (voices.empty())
    return IsSoundPlaying(sound);
  return std::any_of(voices.begin(), voices.end(), [](const Voice &voice) {
    return IsSoundPlaying(voice.sound);
  });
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
  if (voices.empty())
    SetSoundPan(sound, pan);
  for (Voice &voice : voices) {
    if (!voice.placed)
      SetSoundPan(voice.sound, pan);
  }
}

Placement AudioSource::placement() const {
  return {position.x, position.y, position.z, referenceDistance};
}

void AudioSource::place(float right, float up, float ahead) {
  placedNext = true;
  position = {right, up, ahead};
}

void AudioSource::moveTo(float right, float up, float ahead) {
  place(right, up, ahead);
  for (Voice &voice : voices) {
    if (voice.placed)
      voice.placed->move(placement());
  }
}

void AudioSource::unplace() { placedNext = false; }

bool AudioSource::isPlaced() const { return placedNext; }

void AudioSource::setReferenceDistance(float metres) {
  referenceDistance = metres;
}

float AudioSource::getReferenceDistance() const { return referenceDistance; }

float AudioSource::getVolume() const { return volume; }

float AudioSource::getPitch() const { return pitch; }

float AudioSource::getPan() const { return pan; }

void AudioSource::onUpdate(
    std::function<void(float, AudioSource *, SharedManager)> callback) {
  updateCallback = callback;
}

} // namespace beam
