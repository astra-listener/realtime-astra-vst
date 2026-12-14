#pragma once
#include "Midi.h"

namespace astra {
// Owned by the capture consumer. Times in seconds on the processed-frame clock.
// Read each attack once, irrespective of request overlap or completion order.
class SessionMemory {
public:
    void add(PianoEvent,int rate);
    juce::String describe(uint64_t first,uint64_t end,int rate);
private:
    struct Note { double time; int pitch, velocity; };
    struct Pattern {
        double start, end;
        int pitch;
        std::array<int,6> steps;
        std::array<double,6> rhythm;
    };
    struct Onset {
        Note top{};
        int low=128, count=0, peak=0;
    } onset;
    struct Cue {
        double time=-100;
        juce::String text;
    } reprise, change, arrival;
    std::deque<Note> attacks;
    std::array<std::deque<Note>,3> lines;
    std::deque<Pattern> patterns;
    juce::String colour;
    double colourTime=-100, lastScan=-100, previous=-100, strongestTime=-100;
    int strongest=0;
    void flush();
    void trace(std::deque<Note>&,Note);
    void harmony(double);
    juce::String trajectory(double) const;
};
}
