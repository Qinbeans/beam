#pragma once

#include "audio/binaural.h"
#include "raylib.h"
#include <cstddef>

namespace beam {

/**
 * @brief Lets the listener hear a raylib Sound from a place, for as long as
 * this exists. raylib goes on doing the playback, volume and pitch.
 *
 * raylib calls the processor of a sound without saying which sound it is for.
 * So there is a function of its own for each of up to `LIMIT` placed voices.
 * Sounds past that stay plain stereo.
 */
class PlacedVoice {
public:
  static constexpr size_t LIMIT = 1024;

  explicit PlacedVoice(Sound sound);
  ~PlacedVoice();
  PlacedVoice(const PlacedVoice &) = delete;
  PlacedVoice &operator=(const PlacedVoice &) = delete;

  /// @brief Get ready for playing the sound from the start, at that place.
  void start(const Placement &placement);
  /// @brief Move what is playing.
  void move(const Placement &placement);

private:
  Sound sound;
  Binaural binaural;
  size_t slot; // LIMIT if there was none left
};

} // namespace beam
