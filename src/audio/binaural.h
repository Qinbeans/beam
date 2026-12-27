#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace beam {

/// @brief Where a sound is, seen from the listener: metres to the right of,
/// above and ahead of them.
struct Placement {
  float right = 0.0f;
  float up = 0.0f;
  float ahead = 0.0f;
  /// Up to this distance a sound has its full loudness.
  float referenceDistance = 1.0f;
};

/**
 * @brief Turns one voice into what the two ears of a listener would hear of it
 * from a given place.
 *
 * All of it is a model, there is no measured data in here: a spherical head
 * (C. P. Brown and R. O. Duda, "A structural model for binaural sound
 * synthesis", 1998) for the time and level differences between the ears, a
 * notch that rises with the height of the sound and a shelf that dulls what is
 * behind for the outer ear, and loudness and highs that fall with distance.
 *
 * place() and restart() may be called from one thread while another one is in
 * process(). Nothing in here allocates, locks or throws after construction, and
 * it needs no audio device.
 */
class Binaural {
public:
  explicit Binaural(float sampleRate);

  /// @brief Move the sound. What is playing glides there, without a click.
  void place(const Placement &placement);
  /// @brief Forget what was played, and start where the sound is now instead
  /// of gliding there. For a new sound on the same voice.
  void restart();

  /// @brief Replace interleaved stereo frames with what the ears hear.
  void process(float *frames, size_t count);

private:
  /// Everything that depends on the place. process() glides from one set of
  /// these to the next, so that no change of place is heard as a step.
  enum Part {
    DELAY,            // of the left and right ear, in frames
    SHADOW = 2,       // gain of the highs at the left and right ear
    GAIN = 4,         // for the distance
    AIR,              // coefficient of the low-pass for the distance
    SHELF,            // gain of the highs, less than 1 behind and below
    NOTCH,            // coefficient for the frequency of the notch
    DEPTH,            // how much of that frequency the notch takes
    PARTS
  };
  using Shape = std::array<float, PARTS>;

  // Long enough for the largest delay at 384 kHz, the most raylib's backend
  // can run at. A power of two.
  static constexpr size_t HISTORY = 512;

  Shape shapeOf(const Placement &placement) const;
  bool readPlacement(Placement &placement);
  void render(float *frames, size_t count, const Shape &step);

  const float sampleRate;
  const float shadowPole;
  const float shelfPole;

  // The place as last set, with a counter that is odd while it is written.
  std::atomic<unsigned> version{0};
  std::array<std::atomic<float>, 4> wanted;
  std::atomic<bool> restarting{true};

  // From here on only process() uses it.
  unsigned seen = 0;
  Shape target{};
  Shape now{};
  std::array<float, HISTORY> history{};
  size_t head = 0;
  float airState = 0.0f;
  float shelfState = 0.0f;
  float notchState[2] = {};
  float shadowState[2] = {};
};

} // namespace beam
