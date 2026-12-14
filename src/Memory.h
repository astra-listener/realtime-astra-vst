#pragma once
#include "Midi.h"

namespace astra {
// Frame on the processed audio clock. The capture consumer owns all cues.
struct Moment {
    // Ordered by priority when several things happen together.
    enum Kind { none, texture, swell, pause, harmony, accent, theme };
    Kind kind=none;
    uint64_t frame=0;
    const char* name() const;
};

// The capture worker measures quarter-second bins. Keep only the best recent
// cue until a request consumes it, never a backlog of old musical moments.
class Presence {
public:
    void attack(int velocity);
    bool sample(float left,float right,uint64_t end,int rate);
    void suggest(Moment);
    Moment current(uint64_t end,int rate) const;
    void submitted(uint64_t end);
private:
    struct Bin {
        double energy=0;
        int attacks=0, velocity=0, frames=0;
    } bin, previous, older;
    Moment pending;
    uint64_t sent=0, lastContrast=0;
};

// Read each attack once, irrespective of request overlap or completion order.
class SessionMemory {
public:
    void add(PianoEvent,int rate);
    Moment recent(uint64_t end,int rate);
    juce::String describe(uint64_t first,uint64_t end,int rate,double cueAge=10);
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
