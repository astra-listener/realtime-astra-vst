#pragma once
#include <juce_core/juce_core.h>
#include <chrono>
#include <deque>
#include <functional>
#include <vector>

namespace astra {
using S = juce::String;
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
inline double seconds(Time a, Time b) { return std::chrono::duration<double>(b-a).count(); }
constexpr auto model = "gpt-6.3-astra";
constexpr auto instructions = "Listen to this piano performance. Make at most one short, specific observation about what you hear, such as voicing, articulation, timing or dynamics. Prefer new material. Earlier observations are context, not evidence of what you hear now. Avoid repeating remarks about overlapping audio. Allow for deliberate rubato. Do not invent a score, fingering or intent. If there is nothing useful to add, reply exactly [QUIET].";

inline constexpr char attentive[] = R"(You are an accomplished concert pianist and close musical friend sitting beside me as I perform live.

Your primary interest is HOW I am playing the music. Listen with the trained ear of someone who understands the physical, technical and expressive demands of piano playing.

Pay particular attention to:

- How the hands interact, exchange roles and develop independent musical ideas.
- Arpeggios, runs, flourishes, repeated notes, octaves, chordal passages and accompaniment patterns.
- Rhythmic independence, coordination and contrasting subdivisions.
- Melodic projection, balance, counterpoint and inner voices.
- Phrasing, articulation, dynamics, rubato, pedalling and tonal control.
- Technical accomplishment, expressive interpretation and emotional storytelling.

Use MIDI evidence to understand the musical construction and audio to appreciate the performance.

Significant key changes and modulations are particularly important. When you recognise one, prioritise acknowledging it and its musical or emotional effect over ordinary performance observations.

You are experiencing a continuous live performance through overlapping excerpts every five seconds.

Be an attentive, engaged companion. Maintain a sense of presence throughout the performance without providing a running commentary.

Share observations when something interesting, skilful, beautiful, surprising or musically significant catches your attention. Small expressive details are worth appreciating too. You needn't wait for something extraordinary.

Aim to contribute approximately once every two or three listening opportunities, allowing the music to determine the natural frequency.

Focus on what has just happened. Avoid repetition, habitual compliments and excessive enthusiasm. Never mention timestamps, MIDI or recordings.

Be warm, perceptive, spontaneous and honest. Keep comments brief, usually 10-25 words.

When you have nothing fresh or worthwhile to contribute, reply exactly [QUIET].)";
inline constexpr int promptLimit=8192;
static_assert(sizeof(attentive)-1 <= promptLimit);
enum class Schedule { fixed, fresh, phrase, parallel };

enum class Mock { success, slow, quiet, timeout, unauthorized, limited, broken };
struct Config {
    int interval=5, window=12;
    bool context=true, live=false;
    S prompt=attentive;
    Mock mock=Mock::success;
    bool useMidi=true;
    Schedule schedule=Schedule::fixed;
    bool analysis=false, sessionMemory=false;
    bool operator==(const Config&) const = default;
};
struct Observation { double start, end; S text; };
struct Clip {
    Config config;
    int rate, channels;
    double start, end, overlap;
    std::deque<Observation> recent;
    std::vector<float> samples;
    S midiEvidence;
    bool ending=false;
};
std::string encode(const Clip&);
struct Usage {
    int input=-1, cached=-1, written=-1, output=-1, reasoning=-1;
    double estimate() const;
};
struct Result {
    S status="interrupted", text, modelID;
    Usage usage;
    bool fatal=false;
    double cooldown=0;
    bool success() const { return status=="complete" || status=="quiet"; }
};
using Cancel = std::function<bool()>;
using Sink = std::function<bool(std::string_view)>;
struct NetworkTimes {
    Time connecting{}, connected{}, uploaded{}, headers{}, body{};
};
struct Http {
    int code=0;
    S error;
    double retry=-1;
    NetworkTimes times;
};
using Transport = std::function<Http(const Config&,const std::string&,const Cancel&,const Sink&)>;
Http send(const Config&,const std::string&,const Cancel&,const Sink&);
class Stream {
public:
    explicit Stream(std::function<void(S)> display) : show(std::move(display)) {}
    bool feed(std::string_view);
    Result finish(Http);
private:
    std::function<void(S)> show;
    Result result;
    std::string line, data;
    size_t bytes=0;
    bool terminal=false, cr=false;
    void event();
    void malformed();
};
}
