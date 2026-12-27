// Tests placed AudioSources through raylib's own mixer. The mix is recorded and
// then silenced before it gets to the device, so nothing is heard. Skipped
// without an audio device. The device has to take its time: ALSA's null one asks
// for more without a pause, and hardly lets anybody else at raylib's lock.

#include "beam/core/manager.h"
#include "beam/objects/audio_source.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr int SKIPPED = 77;
int failures = 0;

void check(bool ok, const std::string &what, double measured) {
  std::printf("%s  %-58s %9.4f\n", ok ? "ok  " : "FAIL", what.c_str(), measured);
  failures += !ok;
}

std::mutex recordLock;
double heard[2];
size_t frames;

void record(void *data, unsigned int count) {
  auto *samples = static_cast<float *>(data);
  std::lock_guard<std::mutex> guard(recordLock);
  for (unsigned int i = 0; i < 2 * count; i++)
    heard[i % 2] += static_cast<double>(samples[i]) * samples[i];
  frames += count;
  std::fill_n(samples, 2 * count, 0.0f);
}

struct Levels {
  double left, right;
  /// How much louder the right ear is, in dB.
  double balance() const { return 20.0 * std::log10(right / left); }
};

/// The levels of the next tenth of a second.
Levels listen() {
  auto wait = [](size_t count) {
    for (int i = 0; i < 2000; i++) {
      {
        std::lock_guard<std::mutex> guard(recordLock);
        if (frames >= count)
          return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::printf("the audio device takes no sound\n");
    std::_Exit(SKIPPED);
  };
  auto clear = [] {
    std::lock_guard<std::mutex> guard(recordLock);
    heard[0] = heard[1] = 0.0;
    frames = 0;
  };
  // Leave out what was on its way already, and the glide to a new place.
  clear();
  wait(9600);
  clear();
  wait(4800);
  std::lock_guard<std::mutex> guard(recordLock);
  return {std::sqrt(heard[0] / frames), std::sqrt(heard[1] / frames)};
}

/// Half a minute of noise, the same in every channel.
std::string makeFile(unsigned int rate, unsigned int channels) {
  std::vector<short> samples;
  unsigned int state = 1;
  for (unsigned int i = 0; i < 30 * rate; i++) {
    state = state * 1664525u + 1013904223u;
    samples.insert(samples.end(), channels,
                   static_cast<short>(static_cast<int>(state >> 18) - 8192));
  }
  auto path = std::filesystem::temp_directory_path() /
              ("beam-placed-" + std::to_string(rate) + "-" +
               std::to_string(channels) + ".wav");
  ExportWave({30 * rate, rate, 16, channels, samples.data()}, path.string().c_str());
  return path.string();
}

void placing(const SharedManager &manager, const std::string &file) {
  std::printf("%s\n", file.c_str());
  beam::AudioSource source(manager, "noise", file);
  source.play();
  Levels plain = listen();
  check(plain.left > 0.01 && std::abs(plain.balance()) < 0.01,
        "the default pan is the middle, dB", plain.balance());
  source.stop();

  source.place(0, 0, 1);
  source.play();
  Levels ahead = listen();
  check(std::abs(ahead.balance()) < 0.01, "ahead: both ears the same, dB",
        ahead.balance());
  source.place(1, 0, 0);
  Levels still = listen();
  check(std::abs(still.balance()) < 0.01, "place() leaves what is playing, dB",
        still.balance());
  source.moveTo(1, 0, 0);
  Levels right = listen();
  check(right.balance() > 6.0, "moveTo() takes it to the right, dB",
        right.balance());
  source.setPan(-1.0f);
  check(std::abs(listen().balance() - right.balance()) < 1.0,
        "the pan leaves it alone, dB", listen().balance());
  source.setVolume(0.5f);
  double half = listen().right / right.right;
  check(std::abs(half - 0.5) < 0.05, "the volume does not", half);
  source.setVolume(1.0f);
  source.pause();
  check(listen().right == 0.0 && !source.isPlaying(), "pause", 0.0);
  source.resume();
  check(listen().right > 0.0 && source.isPlaying(), "resume", 1.0);

  source.unplace();
  source.play();
  Levels panned = listen();
  check(panned.left > 0.01 && panned.right < 1e-6,
        "unplaced, the pan counts again", panned.right);
  source.setPan(0.0f);
  Levels again = listen();
  check(std::abs(again.left / plain.left - 1.0) < 0.05,
        "and it is as loud as before it was placed", again.left / plain.left);

  source.setVoices(manager, 2);
  source.place(1, 0, 0);
  source.play();
  source.place(-1, 0, 0);
  source.play();
  Levels both = listen();
  check(std::abs(both.balance()) < 1.0 && both.left > ahead.left,
        "two voices, one on either side, dB", both.balance());
  source.moveTo(-1, 0, 0);
  check(listen().balance() < -6.0, "both taken to the left, dB",
        listen().balance());

  source.setReferenceDistance(4.0f);
  source.setVoices(manager, 1);
  source.place(0, 0, 4);
  source.play();
  double loudness = listen().left / ahead.left;
  check(loudness > 0.8 && loudness < 1.1, "at a reference distance of 4 m",
        loudness);

  // Dropped while they play.
  for (int i = 0; i < 50; i++) {
    beam::AudioSource other(manager, "other", file);
    other.setVoices(manager, 30);
    other.place(1, 0, 0);
    for (int voice = 0; voice < 30; voice++)
      other.play();
  }
  source.stop();
  check(listen().right == 0.0, "silence once everything is gone", 0.0);
}

/// A file that does not decode leaves a sound with nothing in it, as a missing
/// audio device does for every file.
void unloadable(const SharedManager &manager) {
  auto path = std::filesystem::temp_directory_path() / "beam-placed-junk.wav";
  SaveFileText(path.string().c_str(), "not a sound");
  beam::AudioSource source(manager, "junk", path.string());
  source.setVoices(manager, 2);
  source.place(1, 0, 0);
  source.play();
  source.moveTo(-1, 0, 0);
  source.stop();
  check(!source.isPlaying(), "a sound that did not load stays silent", 0.0);
  std::filesystem::remove(path);
}

} // namespace

int main() {
  SetTraceLogLevel(LOG_WARNING);
  auto manager = std::make_shared<beam::Manager>();
  manager->ensureAudioDevice();
  if (!IsAudioDeviceReady())
    return SKIPPED;
  unloadable(manager);
  AttachAudioMixedProcessor(record);
  for (auto [rate, channels] : {std::pair{22050u, 1u}, {44100u, 2u}, {48000u, 1u}}) {
    std::string file = makeFile(rate, channels);
    placing(manager, file);
    std::filesystem::remove(file);
  }
  DetachAudioMixedProcessor(record);
  std::printf("%d failed\n", failures);
  return failures != 0;
}
