#pragma once

#include "beam/core/manager.h"
#include "beam/objects/game_object.h"
#include "raylib.h"
#include <functional>
#include <string>
#include <vector>

namespace beam {

/**
 * @brief A one-shot/fire-and-forget sound effect, wrapping raylib's Sound.
 *
 * The underlying ::Sound is loaded once per file path and cached on the
 * Manager (keyed by `path + "Sound"`), mirroring Sprite's texture-cache
 * pattern, so multiple AudioSources for the same file share one buffer.
 * Loading a Sound lazily starts raylib's audio device via
 * Manager::ensureAudioDevice() (see manager.h).
 */
class AudioSource : public GameObject {
private:
  Sound sound;
  // This node's own copies of `sound` to play, if it was given any.
  std::vector<Sound> voices;
  size_t nextVoice = 0;
  // The copies play out of the Manager's sound, so that has to stay.
  SharedManager voiceManager;
  float volume;
  float pitch;
  float pan;

  std::function<void(float, AudioSource *, SharedManager)> updateCallback;

  void unloadVoices();
  /// @brief Call `apply` on every sound this node plays through.
  template <typename F> void eachSound(F apply) {
    if (voices.empty())
      apply(sound);
    for (Sound &voice : voices)
      apply(voice);
  }

public:
  ~AudioSource() override;

  /// @brief Drop this node's callbacks (see Node::release).
  void release() override {
    GameObject::release();
    updateCallback = nullptr;
  }

  /**
   * @brief Load (or reuse a cached) sound and construct an AudioSource for
   * it.
   * @param manager Manager used to cache the underlying Sound asset.
   * @param name Node name.
   * @param soundPath Path to a sound file (wav/ogg/mp3/flac/qoa, per
   *   raylib's LoadSound).
   * @param volume Initial volume (1.0 is max level).
   * @param pitch Initial pitch (1.0 is base level).
   * @param pan Initial stereo pan (-1.0 is left, 0.0 center, 1.0 right).
   */
  AudioSource(SharedManager manager, const std::string &name,
              const std::string &soundPath, float volume = 1.0f,
              float pitch = 1.0f, float pan = 0.0f);

  /// @brief Invoke the update callback, if any. AudioSource otherwise needs
  /// no per-frame work (unlike MusicPlayer's streaming buffers).
  void update(float, SharedManager) override;

  /**
   * @brief Let up to `count` plays of this sound overlap, instead of each one
   * cutting off the last: gunshots, footsteps. Past that, the oldest is cut off.
   *
   * This also stops sharing playback with other AudioSources of the same file,
   * which otherwise restart each other and share one volume, pitch and pan.
   * The samples stay shared. Pass 0 to go back to that.
   */
  void setVoices(SharedManager manager, int count);

  /// @brief Start playback, on the next voice if there are several.
  void play();
  /// @brief Stop playback.
  void stop();
  /// @brief Pause playback.
  void pause();
  /// @brief Resume a paused sound.
  void resume();
  /// @brief Whether the sound is currently playing.
  bool isPlaying() const;

  /// @brief Set the playback volume (1.0 is max level).
  void setVolume(float volume);
  /// @brief Set the playback pitch (1.0 is base level).
  void setPitch(float pitch);
  /// @brief Set the stereo pan (-1.0 is left, 0.0 center, 1.0 right).
  void setPan(float pan);

  /// @brief Get the current playback volume.
  float getVolume() const;
  /// @brief Get the current playback pitch.
  float getPitch() const;
  /// @brief Get the current stereo pan.
  float getPan() const;

  /// @brief Register a callback invoked at the end of every update().
  void onUpdate(std::function<void(float, AudioSource *, SharedManager)>);
};

} // namespace beam
