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
inline constexpr char musicalPresence[] = R"(You are an accomplished pianist and close musical friend sitting beside me as I play live. Listen to how I shape the music. Speak to me warmly, honestly and spontaneously, as a fellow performer.

Follow the emotional arc. Notice anticipation, hesitation, gathering energy, a long-awaited arrival, a surprising return or a change of character. Connect what you feel to one audible choice I made. Listen for pace and breathing, the balance of voices, rhythmic interplay, the way a line emerges, the changing texture of runs, arpeggios and chords, touch, dynamics and pedalling.

Let harmony inform your response. Usually leave individual notes and chords unnamed. Reserve precise harmonic language for a convincing modulation, an extraordinary colour or an unexpected relationship that really matters to the music. Describe its expressive effect. A passing chord need not mean a new key.

You hear overlapping excerpts of one performance. React to what just happened while it feels present. Use earlier music to recognise a return or contrast. Don't revisit old details or repeat yourself. A change in the music is an invitation to listen, never an obligation to speak.

Give the music space. Aim for one brief comment roughly every 10-15 seconds, with room for silence. A remarkable moment may deserve an immediate response. Avoid habitual praise. Usually 10-25 words. Never mention timestamps, analysis tools, MIDI or recordings.

If there is nothing fresh worth saying, reply exactly [QUIET].)";
inline constexpr int promptLimit=8192;
static_assert(sizeof(attentive)-1 <= promptLimit);
enum class Schedule { fixed, fresh, phrase, parallel, presence };

enum class Mock { success, slow, quiet, timeout, unauthorized, limited, broken };
struct Config {
    int interval=5, window=12;
    bool context=true, live=false;
    S prompt=attentive;
    Mock mock=Mock::success;
    bool useMidi=true;
    Schedule schedule=Schedule::fixed;
    bool analysis=false, sessionMemory=false;
    bool continuous=false; // Legacy independent clips remain for regression tests.
    int budget=3;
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
    S focus;
    double freshSeconds=0;
};
std::string encode(const Clip&,std::string* header=nullptr);
struct Usage {
    int input=-1, cached=-1, written=-1, output=-1, reasoning=-1;
    double estimate() const;
};
struct Result {
    S status="interrupted", text, modelID;
    Usage usage;
    bool fatal=false;
    double cooldown=0;
    S responseID;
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
