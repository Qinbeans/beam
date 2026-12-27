#pragma once

#include "beam/core/manager.h"
#include "beam/objects/game_object.h"
#include "raylib.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace beam {

class PlacedVoice;
struct Placement;

/**
 * @brief A one-shot/fire-and-forget sound effect, wrapping raylib's Sound.
 *
 * The underlying ::Sound is loaded once per file path and cached on the
 * Manager (keyed by `path + "Sound"`), mirroring Sprite's texture-cache
 * pattern, so multiple AudioSources for the same file share one buffer.
 * Loading a Sound lazily starts raylib's audio device via
 * Manager::ensureAudioDevice() (see manager.h).
 *
 * A source is plain stereo unless it is placed: place() makes it come from a
 * direction and a distance, for listeners with headphones. The model behind it
 * is described in src/audio/binaural.h.
 */
class AudioSource : public GameObject {
private:
  /// A copy of `sound` that plays by itself.
  struct Voice {
    Sound sound;
    // Set while it was last started from a place.
    std::shared_ptr<PlacedVoice> placed;
  };

  Sound sound;
  // This node's own copies of `sound` to play, if it was given any.
  std::vector<Voice> voices;
  size_t nextVoice = 0;
  // The copies play out of the Manager's sound, so that has to stay.
  SharedManager voiceManager;
  // The one from the constructor, for when placing needs a voice.
  std::weak_ptr<Manager> ownManager;
  float volume;
  float pitch;
  float pan;
  // Where it is, if it is placed: metres to the right, up and ahead.
  bool placedNext = false;
  Vector3 position{};
  float referenceDistance = 1.0f;

  std::function<void(float, AudioSource *, SharedManager)> updateCallback;

  void unloadVoices();
  Placement placement() const;
  /// @brief Call `apply` on every sound this node plays through.
  template <typename F> void eachSound(F apply) {
    if (voices.empty())
      apply(sound);
    for (Voice &voice : voices)
      apply(voice.sound);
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
  /// @brief Set the stereo pan (-1.0 is left, 0.0 center, 1.0 right). It has
  /// no effect on what plays from a place.
  void setPan(float pan);

  /**
   * @brief Let the next plays come from a place, given in metres to the right
   * of, above and ahead of the listener's head (negative: left, below, behind).
   *
   * What is already playing stays where it started, so with several voices (see
   * setVoices()) one source can be heard from several places at once: place,
   * play, place elsewhere, play again. Use moveTo() for a sound that moves, or a
   * listener that turns, while it plays.
   *
   * Straight ahead and up to the reference distance away its lows are as loud
   * as those of an unplaced sound with its pan in the middle, and its highs a
   * few dB softer, as the outer ear shapes them. To one side the highs at the
   * near ear are up to 6 dB louder, so leave very loud files some headroom.
   * Stereo files are mixed to mono first.
   *
   * A placed source plays on voices of its own. Without any it gets one with
   * the next play(), as from setVoices(manager, 1), and keeps it.
   */
  void place(float right, float up, float ahead);
  /// @brief Like place(), but takes along everything of this source that is
  /// playing from a place. Made to be called every frame: it glides there
  /// without a click.
  void moveTo(float right, float up, float ahead);
  /// @brief Let the next plays be plain stereo again, with the pan. What is
  /// already playing stays where it is.
  void unplace();
  /// @brief Whether the next play comes from a place.
  bool isPlaced() const;

  /// @brief Set the distance in metres up to which a placed sound has its full
  /// loudness (1.0 by default). From there on it halves with every doubling of
  /// the distance. Give loud things more. Counts from the next play() or
  /// moveTo().
  void setReferenceDistance(float metres);
  /// @brief Get the distance up to which a placed sound has its full loudness.
  float getReferenceDistance() const;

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
