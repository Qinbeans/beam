#include "audio/placed_voice.h"

#include <array>
#include <mutex>
#include <utility>

namespace beam {

namespace {

// raylib runs, attaches and detaches processors under one lock. An entry is
// written only while its processor is not attached, so that lock covers it.
std::array<Binaural *, PlacedVoice::LIMIT> slots{};

// Which slots are taken. For the threads that make and drop voices, the audio
// thread does not look at it.
std::array<bool, PlacedVoice::LIMIT> taken{};
std::mutex takenLock;

template <size_t SLOT> void processSlot(void *frames, unsigned int count) {
  // Always stereo floats: raylib converts sounds to that when it loads them.
  slots[SLOT]->process(static_cast<float *>(frames), count);
}

template <size_t... SLOT>
constexpr std::array<AudioCallback, sizeof...(SLOT)>
makeProcessors(std::index_sequence<SLOT...>) {
  return {processSlot<SLOT>...};
}
constexpr auto processors =
    makeProcessors(std::make_index_sequence<PlacedVoice::LIMIT>());

size_t takeSlot() {
  std::lock_guard<std::mutex> guard(takenLock);
  for (size_t i = 0; i < PlacedVoice::LIMIT; i++) {
    if (!taken[i]) {
      taken[i] = true;
      return i;
    }
  }
  TraceLog(LOG_WARNING, "AUDIO: too many placed voices, playing plain stereo");
  return PlacedVoice::LIMIT;
}

} // namespace

PlacedVoice::PlacedVoice(Sound sound)
    : sound(sound), binaural(static_cast<float>(sound.stream.sampleRate)),
      slot(takeSlot()) {
  if (slot == LIMIT)
    return;
  slots[slot] = &binaural;
  AttachAudioStreamProcessor(sound.stream, processors[slot]);
}

PlacedVoice::~PlacedVoice() {
  if (slot == LIMIT)
    return;
  // Without a device there is no lock to detach under, and nobody to call the
  // processor either.
  if (IsAudioDeviceReady())
    DetachAudioStreamProcessor(sound.stream, processors[slot]);
  std::lock_guard<std::mutex> guard(takenLock);
  taken[slot] = false;
}

void PlacedVoice::start(const Placement &placement) {
  binaural.place(placement);
  binaural.restart();
}

void PlacedVoice::move(const Placement &placement) { binaural.place(placement); }

} // namespace beam
