// Tonewerx: a virtual MIDI output that every DAW on the Mac sees as a MIDI input.
//
// Many hosts ignore MIDI coming out of an audio effect (Logic, Pro Tools, Live for effects on audio
// tracks). So a plugin that makes MIDI also publishes it here: one CoreMIDI source per process,
// shared by every instance. Each instance owns a lock-free feed that only its audio thread writes;
// a small thread empties the feeds into the port about once a millisecond.
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include <array>

namespace ppj {

/** Three-byte MIDI messages from one audio thread to the port thread. Never blocks, never allocates. */
class MidiFeed {
 public:
  /** Audio thread. Drops the message if the queue is full. */
  void push(const uint8_t* b) {
    int s1, n1, s2, n2;
    fifo_.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 + n2 < 1) return;
    std::copy(b, b + 3, data_[static_cast<size_t>(n1 > 0 ? s1 : s2)].begin());
    fifo_.finishedWrite(1);
  }

  template <class F>
  void drain(F&& f) {
    int s1, n1, s2, n2;
    fifo_.prepareToRead(fifo_.getNumReady(), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) f(data_[static_cast<size_t>(s1 + i)].data());
    for (int i = 0; i < n2; ++i) f(data_[static_cast<size_t>(s2 + i)].data());
    fifo_.finishedRead(n1 + n2);
  }

 private:
  static constexpr int kSize = 4096;
  juce::AbstractFifo fifo_{kSize};
  std::array<std::array<uint8_t, 3>, kSize> data_{};
};

class VirtualMidiPort : private juce::Thread {
 public:
  static constexpr const char* kName = "Tonewerx Voice";

  VirtualMidiPort() : juce::Thread("Tonewerx MIDI port") {
#if JUCE_MAC || JUCE_LINUX
    out_ = juce::MidiOutput::createNewDevice(kName);
#endif
    if (out_ != nullptr) startThread(juce::Thread::Priority::high);
  }

  ~VirtualMidiPort() override { stopThread(1000); }

  bool isOpen() const { return out_ != nullptr; }

  void add(MidiFeed* f) {
    const juce::ScopedLock l(lock_);
    feeds_.addIfNotAlreadyThere(f);
  }
  void remove(MidiFeed* f) {
    const juce::ScopedLock l(lock_);
    flush(*f);
    feeds_.removeAllInstancesOf(f);
  }

  /** Message thread, with no audio running: send what a feed holds now (note-offs at shutdown). */
  void flush(MidiFeed& f) {
    const juce::ScopedLock l(lock_);
    f.drain([this](const uint8_t* b) { send(b); });
  }

 private:
  void send(const uint8_t* b) {
    if (out_ != nullptr) out_->sendMessageNow(juce::MidiMessage(b[0], b[1], b[2]));
  }

  void run() override {
    while (!threadShouldExit()) {
      {
        const juce::ScopedLock l(lock_);
        for (auto* f : feeds_) f->drain([this](const uint8_t* b) { send(b); });
      }
      wait(1);
    }
  }

  std::unique_ptr<juce::MidiOutput> out_;
  juce::CriticalSection lock_;
  juce::Array<MidiFeed*> feeds_;
};

}  // namespace ppj
