#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <deque>
#include <vector>

namespace astra {
// Absolute positions use the same processed-frame clock as the audio FIFO.
struct PianoEvent {
    uint64_t frame;
    uint8_t status, key, value;
};
struct MidiWindow {
    uint64_t first=0;
    std::vector<PianoEvent> carried, events;
    bool incomplete=false;
};
struct MidiReport {
    juce::String summary, evidence, key;
    int attacks=0;
};
class MidiHistory {
public:
    void reset();
    void append(PianoEvent);
    void trim(uint64_t first);
    MidiWindow snapshot(uint64_t first) const;
private:
    // Positive velocity = key down, negative = released with pedal down.
    struct Channel { std::array<int,128> notes{}; int pedal=0; };
    std::array<Channel,16> channels{};
    std::deque<PianoEvent> events;
    bool incomplete=false;
};
juce::String pitchName(int midiNote);
MidiReport analyseMidi(const MidiWindow&,int rate);

// Independent six-second spans prevent overlapping requests from counting
// the same cadence as repeated evidence for a new tonic.
class TonalMemory {
public:
    void add(PianoEvent,int rate);
    juce::String describe(uint64_t end,int rate,bool journey=false);
private:
    MidiWindow span;
    juce::String established, candidate;
    std::deque<juce::String> centres;
    uint64_t confirmed=0;
    void advance(uint64_t,int);
};
juce::String describeTexture(const MidiWindow&,int rate,uint64_t frames);
}
