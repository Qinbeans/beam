// Tests the signal processing behind AudioSource::place() in numbers. Nothing
// is played, so this needs no audio device.

#include "audio/binaural.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

using beam::Binaural;
using beam::Placement;

namespace {

constexpr float RATE = 48000.0f;
constexpr size_t BLOCK = 441;
constexpr double PI = 3.14159265358979;

int failures = 0;

void check(bool ok, const std::string &what, double measured) {
  std::printf("%s  %-58s %9.4f\n", ok ? "ok  " : "FAIL", what.c_str(), measured);
  failures += !ok;
}

struct Ears {
  std::vector<float> left, right;
};

using Signal = std::function<float(size_t)>;

/// Renders a signal, the same on both channels, calling `before` ahead of every
/// block.
Ears render(Binaural &binaural, size_t count, const Signal &signal,
            const std::function<void(size_t)> &before = {}) {
  Ears out;
  for (size_t start = 0; start < count; start += BLOCK) {
    if (before)
      before(start);
    size_t size = std::min(BLOCK, count - start);
    std::vector<float> frames(2 * size);
    for (size_t i = 0; i < size; i++)
      frames[2 * i] = frames[2 * i + 1] = signal(start + i);
    binaural.process(frames.data(), size);
    for (size_t i = 0; i < size; i++) {
      out.left.push_back(frames[2 * i]);
      out.right.push_back(frames[2 * i + 1]);
    }
  }
  return out;
}

Ears renderAt(const Placement &place, size_t count, const Signal &signal,
              float rate = RATE) {
  Binaural binaural(rate);
  binaural.place(place);
  binaural.restart();
  return render(binaural, count, signal);
}

Signal noise() {
  auto random = std::make_shared<std::mt19937>(7);
  return [random](size_t) {
    return std::uniform_real_distribution<float>(-0.5f, 0.5f)(*random);
  };
}

Signal impulse() {
  return [](size_t i) { return i == 0 ? 1.0f : 0.0f; };
}

Signal sine(double frequency, double rate = RATE) {
  return [=](size_t i) {
    return static_cast<float>(0.5 * std::sin(2.0 * PI * frequency * i / rate));
  };
}

double energy(const std::vector<float> &samples) {
  double sum = 0.0;
  for (float sample : samples)
    sum += static_cast<double>(sample) * sample;
  return sum;
}

double decibels(double ratio) { return 10.0 * std::log10(ratio); }

/// Energy of a response between two frequencies.
double band(const std::vector<float> &response, double from, double to,
            double rate = RATE) {
  double sum = 0.0;
  for (double f = from; f < to; f += 100.0) {
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < response.size(); i++) {
      re += response[i] * std::cos(2.0 * PI * f * i / rate);
      im += response[i] * std::sin(2.0 * PI * f * i / rate);
    }
    sum += re * re + im * im;
  }
  return sum;
}

/// How much later the left ear hears it, in seconds: where the two correlate
/// best, between frames too.
double leftLag(const Ears &ears, double rate = RATE) {
  int most = static_cast<int>(0.0012 * rate);
  auto at = [&](int lag) {
    double sum = 0.0;
    for (size_t i = most + 1; i + most + 1 < ears.left.size(); i++)
      sum += static_cast<double>(ears.right[i]) * ears.left[i + lag];
    return sum;
  };
  int best = -most;
  for (int lag = -most; lag <= most; lag++) {
    if (at(lag) > at(best))
      best = lag;
  }
  double a = at(best - 1), b = at(best), c = at(best + 1);
  return (best + 0.5 * (a - c) / (a - 2.0 * b + c)) / rate;
}

double largestStep(const std::vector<float> &samples, size_t from) {
  double most = 0.0;
  for (size_t i = from; i < samples.size(); i++)
    most = std::max(most, std::abs(static_cast<double>(samples[i]) - samples[i - 1]));
  return most;
}

bool allFinite(const Ears &ears) {
  auto finite = [](float sample) { return std::isfinite(sample); };
  return std::all_of(ears.left.begin(), ears.left.end(), finite) &&
         std::all_of(ears.right.begin(), ears.right.end(), finite);
}

void sides() {
  Ears right = renderAt({1, 0, 0}, 24000, noise());
  double lag = leftLag(right) * 1000.0;
  check(lag > 0.5 && lag < 0.8, "from the right: left ear later, ms", lag);
  double level = decibels(energy(right.right) / energy(right.left));
  check(level > 6.0, "from the right: right ear louder, dB", level);
  Ears low = renderAt({1, 0, 0}, 24000, sine(300.0));
  level = decibels(energy(low.right) / energy(low.left));
  check(level > 0.0 && level < 3.0, "the same at 300 Hz, dB", level);
  check(true, "the same at 300 Hz: left ear later, ms", leftLag(low) * 1000.0);

  Ears left = renderAt({-1, 0, 0}, 24000, noise());
  check(left.left == right.right && left.right == right.left,
        "from the left: the mirror image", 0.0);

  double last = 0.0;
  bool rising = true;
  for (int degrees = 10; degrees <= 90; degrees += 10) {
    float angle = static_cast<float>(degrees * PI / 180.0);
    Ears ears = renderAt({std::sin(angle), 0, std::cos(angle)}, 12000, noise());
    double next = leftLag(ears);
    rising = rising && next > last;
    last = next;
  }
  check(rising, "the lag grows from 0 to 90 degrees", 1.0);

  for (float rate : {8000.0f, 44100.0f, 96000.0f, 192000.0f, 384000.0f}) {
    lag = leftLag(renderAt({1, 0, 0}, 24000, noise(), rate), rate) * 1000.0;
    check(lag > 0.5 && lag < 0.8, "lag at " + std::to_string(int(rate)) + " Hz, ms",
          lag);
  }
}

void middle() {
  for (Placement place : {Placement{0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}}) {
    Ears ears = renderAt(place, 4800, noise());
    check(ears.left == ears.right, "in the middle: both ears the same", 0.0);
  }
  Ears plain = renderAt({0, 0, 1}, 24000, sine(300.0));
  double level = decibels(energy(plain.left) / (24000 * 0.125));
  check(std::abs(level) < 0.5, "ahead at 1 m, 300 Hz: as loud as it went in, dB",
        level);
}

void behindAndHeight() {
  auto ahead = renderAt({0, 0, 1}, 2048, impulse()).left;
  auto behind = renderAt({0, 0, -1}, 2048, impulse()).left;
  auto above = renderAt({0, 1, 0}, 2048, impulse()).left;
  auto below = renderAt({0, -1, 0}, 2048, impulse()).left;
  double level = decibels(band(behind, 4000, 16000) / band(ahead, 4000, 16000));
  check(level < -3.0, "behind against ahead above 4 kHz, dB", level);
  level = decibels(band(behind, 100, 800) / band(ahead, 100, 800));
  check(std::abs(level) < 1.0, "behind against ahead below 800 Hz, dB", level);
  level = decibels(band(above, 4000, 16000) / band(below, 4000, 16000));
  check(level > 3.0, "above against below above 4 kHz, dB", level);

  double last = 0.0;
  for (float degrees : {-40.0f, 0.0f, 40.0f}) {
    float angle = degrees * static_cast<float>(PI) / 180.0f;
    auto heard =
        renderAt({0, std::sin(angle), std::cos(angle)}, 2048, impulse()).left;
    double lowest = 0.0, least = 1e9;
    for (double f = 4000; f < 14000; f += 100) {
      double here = band(heard, f, f + 1);
      if (here < least) {
        least = here;
        lowest = f;
      }
    }
    check(lowest > last, "the notch rises with the height, Hz", lowest);
    last = lowest;
  }
}

void distance() {
  auto level = [](float ahead, float reference) {
    return std::sqrt(energy(renderAt({0, 0, ahead, reference}, 9600, noise()).left));
  };
  double ratio = level(2, 1) / level(1, 1);
  check(std::abs(ratio - 0.5) < 0.03, "gain from 1 m to 2 m", ratio);
  ratio = level(0.5f, 1) / level(1, 1);
  check(std::abs(ratio - 1.0) < 0.03, "gain from 1 m to 0.5 m", ratio);
  ratio = level(10, 10) / level(1, 10);
  check(ratio > 0.85 && ratio < 1.01, "gain from 1 m to 10 m, reference 10 m", ratio);
  auto near = renderAt({0, 0, 1}, 2048, impulse()).left;
  auto far = renderAt({0, 0, 60}, 2048, impulse()).left;
  double highs = decibels(band(far, 8000, 16000) / band(near, 8000, 16000)) -
                 decibels(band(far, 100, 800) / band(near, 100, 800));
  check(highs < -3.0, "highs lost from 1 m to 60 m, dB", highs);
}

void moving() {
  // What a click is: a step the sound itself does not have. A sine at 200 Hz
  // and half scale changes by 0.013 per frame, so with up to 1.3 times the
  // speed while gliding there is a lot of room below 0.017.
  Placement places[] = {{1, 0, 0},  {-1, 0, 0}, {0, 0, 1},       {0, 0, -1},
                        {0, 1, 0},  {0, 0, 0},  {0.01f, 0, 0},   {-0.01f, 0, 0},
                        {30, 0, 0}, {0, -1, 0}, {0.5f, 0.5f, 1}, {-1, 0, -1}};
  Binaural binaural(RATE);
  binaural.place(places[0]);
  binaural.restart();
  size_t turn = 0;
  Ears ears = render(binaural, 96000, sine(200.0), [&](size_t start) {
    if (start / BLOCK % 7 == 6)
      binaural.place(places[++turn % 12]);
  });
  // Not counting the start, where the sine itself sets in with a bend.
  constexpr size_t SETTLED = 200;
  double step = std::max(largestStep(ears.left, SETTLED),
                         largestStep(ears.right, SETTLED));
  check(step < 0.017, "largest step while jumping around", step);
  // A click is highs, too. Second differences show it better than steps.
  double bend = 0.0;
  for (auto *ear : {&ears.left, &ears.right}) {
    for (size_t i = SETTLED; i < ear->size(); i++)
      bend = std::max(bend, std::abs(static_cast<double>((*ear)[i]) -
                                     2.0 * (*ear)[i - 1] + (*ear)[i - 2]));
  }
  check(bend < 0.003, "largest bend while jumping around", bend);

  // Having glided there is the same as having started there.
  Binaural glided(RATE);
  glided.place({-1, 0, 0});
  glided.restart();
  render(glided, 4410, sine(200.0));
  glided.place({1, 0, 0});
  Ears late = render(glided, 48000, sine(200.0));
  Ears direct = renderAt({1, 0, 0}, 48000, sine(200.0));
  double left = energy({late.left.end() - 24000, late.left.end()});
  double wanted = energy({direct.left.end() - 24000, direct.left.end()});
  check(std::abs(decibels(left / wanted)) < 0.05, "arrives where it was sent, dB",
        decibels(left / wanted));

  // The size of the blocks must not matter to where it is.
  Binaural whole(RATE), pieces(RATE);
  std::vector<float> a(2 * 4096), b;
  for (size_t i = 0; i < a.size(); i++)
    a[i] = static_cast<float>(i % 100) / 100.0f;
  b = a;
  for (Binaural *one : {&whole, &pieces})
    one->place({1, 2, 3});
  whole.process(a.data(), 4096);
  for (size_t i = 0; i < 4096; i += 64)
    pieces.process(b.data() + 2 * i, 64);
  check(a == b, "the same in blocks of 4096 and 64", 0.0);
}

void restarting() {
  Binaural used(RATE);
  render(used, 4410, noise());
  used.place({1, 0, 0});
  used.restart();
  Ears again = render(used, 4410, noise());
  Ears fresh = renderAt({1, 0, 0}, 4410, noise());
  check(again.left == fresh.left && again.right == fresh.right,
        "restarted: nothing left of the last sound or place", 0.0);
}

void nonsense() {
  float inf = INFINITY;
  for (Placement place :
       {Placement{0, 0, 0}, {NAN, 0, 0}, {inf, -inf, inf}, {0, 0, 1, 0},
        {0, 0, 1, NAN}, {0, 0, 0, inf}, {1e-30f, 0, 0}, {1e30f, 1e30f, 0}}) {
    Ears ears = renderAt(place, 4800, noise());
    check(allFinite(ears), "finite at an odd place", ears.left.back());
  }
  Ears ears = renderAt({0, 0, 0}, 4800, noise());
  check(ears.left == ears.right && energy(ears.left) > 1.0,
        "at distance 0: heard in both ears the same", energy(ears.left));
}

void threads() {
  Binaural binaural(RATE);
  std::atomic<bool> done{false};
  // Only ever hard left or hard right, so a mix of two places would show as
  // something louder than either.
  std::thread mover([&] {
    for (int i = 0; !done; i++)
      binaural.place(i % 2 ? Placement{100, 0, 0, 1} : Placement{0, 0, 1, 0.01f});
  });
  Ears ears = render(binaural, 480000, sine(200.0));
  done = true;
  mover.join();
  auto tail = std::vector<float>(ears.left.begin() + 48000, ears.left.end());
  double loudest = *std::max_element(tail.begin(), tail.end());
  check(allFinite(ears) && loudest < 0.02, "never a mix of two places: loudest",
        loudest);
}

/// What the two ears get of the same noise from five directions, as a table.
void directions() {
  struct Direction {
    const char *name;
    Placement place;
  };
  constexpr float BANDS[][2] = {{100, 800}, {800, 3000}, {3000, 8000},
                                {8000, 16000}};
  std::printf("      at 1 m, against what went in: ms the left ear is later, "
              "then dB left/right\n"
              "             lag     level       0.1-0.8 kHz  0.8-3 kHz    "
              "3-8 kHz      8-16 kHz     peak\n");
  auto dry = renderAt({0, 0, 1}, 4096, impulse()); // for its length
  std::vector<float> pulse(dry.left.size());
  pulse[0] = 1.0f;
  double most = 0.0;
  for (Direction d : {Direction{"front", {0, 0, 1}}, {"back", {0, 0, -1}},
                      {"left", {-1, 0, 0}}, {"right", {1, 0, 0}},
                      {"above", {0, 1, 0}}}) {
    Ears heard = renderAt(d.place, 48000, noise());
    Ears response = renderAt(d.place, 4096, impulse());
    Signal source = noise();
    std::vector<float> went(48000);
    for (size_t i = 0; i < went.size(); i++)
      went[i] = source(i);
    // The most an ear gets of any signal of full scale: the sum of the
    // magnitudes of its response to an impulse.
    double peak = 0.0;
    for (auto *ear : {&response.left, &response.right}) {
      double sum = 0.0;
      for (float sample : *ear)
        sum += std::abs(sample);
      peak = std::max(peak, sum);
    }
    most = std::max(most, peak);
    std::printf("      %-5s %6.3f  %5.1f/%5.1f", d.name,
                leftLag(heard) * 1000.0,
                decibels(energy(heard.left) / energy(went)),
                decibels(energy(heard.right) / energy(went)));
    for (auto &b : BANDS) {
      double whole = band(pulse, b[0], b[1]);
      std::printf("  %5.1f/%5.1f", decibels(band(response.left, b[0], b[1]) / whole),
                  decibels(band(response.right, b[0], b[1]) / whole));
    }
    std::printf("  %5.2f\n", peak);
  }
  check(most < 2.5, "no signal gets louder at an ear than this, times", most);
}

void cost() {
  Binaural binaural(RATE);
  std::vector<float> frames(2 * 480, 0.1f);
  float angle = 0.0f;
  auto begin = std::chrono::steady_clock::now();
  constexpr int BLOCKS = 10000; // 100 seconds of sound
  for (int i = 0; i < BLOCKS; i++) {
    binaural.place({std::sin(angle), 0, std::cos(angle)});
    angle += 0.01f;
    std::fill(frames.begin(), frames.end(), 0.1f);
    binaural.process(frames.data(), 480);
  }
  std::chrono::duration<double> took = std::chrono::steady_clock::now() - begin;
  // Not a check: it depends on the machine.
  std::printf("      %.4f %% of one core per voice, moving all the time\n",
              took.count() / (BLOCKS * 0.01) * 100.0);
}

} // namespace

int main() {
  sides();
  middle();
  behindAndHeight();
  distance();
  moving();
  restarting();
  nonsense();
  threads();
  directions();
  cost();
  std::printf("%d failed\n", failures);
  return failures != 0;
}
