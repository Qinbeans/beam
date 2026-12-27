#include "audio/binaural.h"

#include <algorithm>
#include <cmath>

namespace beam {

namespace {

constexpr float PI_F = 3.14159265f;
constexpr float HEAD_RADIUS = 0.0875f; // metres
constexpr float SPEED_OF_SOUND = 343.0f;
constexpr float HEAD_TIME = HEAD_RADIUS / SPEED_OF_SOUND;

// Closer than this a sound moves into the middle of the head, instead of
// jumping from one ear to the other as it passes through.
constexpr float INSIDE_HEAD = 0.2f;

constexpr float SHELF_FREQUENCY = 3000.0f;
constexpr float NOTCH_DAMPING = 0.6f;

// How long gliding to a new place takes: after this, 63 % of the way is done.
constexpr float GLIDE_SECONDS = 0.02f;
// Frames per straight piece of that glide.
constexpr size_t PIECE = 32;

// The interpolation reads one frame after the wanted one, so there has to be
// some delay. More than 1, so that rounding cannot take it below that.
constexpr float LEAST_DELAY = 2.0f;

float decibels(float value) { return std::pow(10.0f, value / 20.0f); }

/// Coefficient of a one-pole low-pass.
float pole(float frequency, float sampleRate) {
  return 1.0f - std::exp(-2.0f * PI_F * frequency / sampleRate);
}

/// Keeps nonsense out of the filters, where it would stay.
float sane(float value) {
  return std::isnan(value) ? 0.0f : std::clamp(value, -1e6f, 1e6f);
}

} // namespace

Binaural::Binaural(float sampleRate)
    : sampleRate(sampleRate),
      shadowPole(pole(1.0f / (PI_F * HEAD_TIME), sampleRate)),
      shelfPole(pole(SHELF_FREQUENCY, sampleRate)) {
  place(Placement{});
}

void Binaural::place(const Placement &placement) {
  // A seqlock with one writer: see Boehm, "Can seqlocks get along with
  // programming language memory models?", 2012.
  unsigned before = version.load(std::memory_order_relaxed);
  version.store(before + 1, std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_release);
  wanted[0].store(sane(placement.right), std::memory_order_relaxed);
  wanted[1].store(sane(placement.up), std::memory_order_relaxed);
  wanted[2].store(sane(placement.ahead), std::memory_order_relaxed);
  wanted[3].store(std::max(sane(placement.referenceDistance), 0.01f),
                  std::memory_order_relaxed);
  version.store(before + 2, std::memory_order_release);
}

void Binaural::restart() { restarting.store(true, std::memory_order_release); }

/// Whether there is a new place. One that is being written right now is left
/// for the next time.
bool Binaural::readPlacement(Placement &placement) {
  unsigned before = version.load(std::memory_order_acquire);
  if (before == seen || before % 2 != 0)
    return false;
  placement.right = wanted[0].load(std::memory_order_relaxed);
  placement.up = wanted[1].load(std::memory_order_relaxed);
  placement.ahead = wanted[2].load(std::memory_order_relaxed);
  placement.referenceDistance = wanted[3].load(std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_acquire);
  if (version.load(std::memory_order_relaxed) != before)
    return false;
  seen = before;
  return true;
}

Binaural::Shape Binaural::shapeOf(const Placement &placement) const {
  float distance = std::sqrt(placement.right * placement.right +
                             placement.up * placement.up +
                             placement.ahead * placement.ahead);
  float scale = 1.0f / std::max(distance, INSIDE_HEAD);
  float right = std::clamp(placement.right * scale, -1.0f, 1.0f);
  float up = std::clamp(placement.up * scale, -1.0f, 1.0f);
  float ahead = std::clamp(placement.ahead * scale, -1.0f, 1.0f);

  Shape shape;
  for (int ear = 0; ear < 2; ear++) {
    // The angle between the sound and the axis through this ear.
    float towards = ear == 0 ? -right : right;
    float angle = std::acos(towards);
    // Straight to the ear on the near side, around the head on the far one.
    float path = angle < PI_F / 2.0f ? 1.0f - towards
                                     : 1.0f + angle - PI_F / 2.0f;
    shape[DELAY + ear] = LEAST_DELAY + path * HEAD_TIME * sampleRate;
    // Loudest towards the ear, and quietest not quite opposite of it, where
    // the waves around the head meet again.
    shape[SHADOW + ear] = 1.05f + 0.95f * std::cos(angle * 180.0f / 150.0f);
  }

  shape[GAIN] = placement.referenceDistance /
               std::max(distance, placement.referenceDistance);
  shape[AIR] = pole(20000.0f / (1.0f + distance / 30.0f), sampleRate);

  float behind = 0.5f * (1.0f - ahead);
  shape[SHELF] = decibels(-14.0f * behind * behind +
                          (up > 0.0f ? 3.0f : 6.0f) * up);

  // From 5 kHz below to 10 kHz above. The outer ear shapes sounds from behind
  // less.
  float frequency = std::min(7071.0f * std::exp2(0.5f * up), 0.45f * sampleRate);
  shape[NOTCH] = std::tan(PI_F * frequency / sampleRate);
  shape[DEPTH] = 0.85f - 0.4f * behind;
  return shape;
}

void Binaural::process(float *frames, size_t count) {
  // Before the place: whoever restarts has placed the sound already.
  bool restarted = restarting.exchange(false, std::memory_order_acquire);
  Placement placement;
  if (readPlacement(placement))
    target = shapeOf(placement);
  if (restarted) {
    now = target;
    history.fill(0.0f);
    airState = shelfState = 0.0f;
    std::fill_n(notchState, 2, 0.0f);
    std::fill_n(shadowState, 2, 0.0f);
  }

  while (count > 0) {
    size_t piece = std::min(count, PIECE);
    float part = 1.0f - std::exp(-static_cast<float>(piece) /
                                 (GLIDE_SECONDS * sampleRate));
    Shape step;
    for (size_t i = 0; i < PARTS; i++)
      step[i] = (target[i] - now[i]) * part / static_cast<float>(piece);
    render(frames, piece, step);
    frames += 2 * piece;
    count -= piece;
  }
}

void Binaural::render(float *frames, size_t count, const Shape &step) {
  for (size_t i = 0; i < count; i++) {
    for (size_t j = 0; j < PARTS; j++)
      now[j] += step[j];

    // What both ears share: distance, behind, height.
    float in = 0.5f * (frames[2 * i] + frames[2 * i + 1]) * now[GAIN];
    airState += now[AIR] * (in - airState);
    shelfState += shelfPole * (airState - shelfState);
    float sound = shelfState + now[SHELF] * (airState - shelfState);

    // A state variable filter (A. Simper, "Solving the continuous SVF
    // equations", 2013), which stays stable while its frequency moves. Taking
    // its band away leaves the notch.
    float g = now[NOTCH];
    float high = sound - notchState[1];
    float band = (g * high + notchState[0]) /
                 (1.0f + g * (g + NOTCH_DAMPING));
    float low = notchState[1] + g * band;
    notchState[0] = 2.0f * band - notchState[0];
    notchState[1] = 2.0f * low - notchState[1];
    history[head] = sound - now[DEPTH] * NOTCH_DAMPING * band;

    for (int ear = 0; ear < 2; ear++) {
      // Between frames b and c, by cubic interpolation (Catmull-Rom).
      size_t whole = static_cast<size_t>(now[DELAY + ear]);
      float t = now[DELAY + ear] - static_cast<float>(whole);
      auto past = [&](size_t age) {
        return history[(head - age) & (HISTORY - 1)];
      };
      float a = past(whole - 1), b = past(whole), c = past(whole + 1),
            d = past(whole + 2);
      float heard =
          b + 0.5f * t *
                  (c - a +
                   t * (2.0f * a - 5.0f * b + 4.0f * c - d +
                        t * (3.0f * (b - c) + d - a)));

      // The head's shadow: the lows go around it, the highs do not.
      shadowState[ear] += shadowPole * (heard - shadowState[ear]);
      frames[2 * i + ear] =
          shadowState[ear] + now[SHADOW + ear] * (heard - shadowState[ear]);
    }
    head = (head + 1) & (HISTORY - 1);
  }
}

} // namespace beam
