#pragma once
#include "Conversation.h"
#include "Memory.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <mutex>
#include <optional>
#include <condition_variable>
#include <thread>

namespace astra {
using Index = uint64_t;
struct Turn {
    Index session=0, number=0;
    double start=0, end=0;
    size_t bytes=0;
    int http=0;
    double encoding=-1, dispatch=-1, first=-1, complete=-1, age=-1;
    Result result;
    S midiSummary, evidence;
    Time captured{}, dispatched{};
    NetworkTimes network;
    double displayed=-1;
    bool ending=false,replay=false;
    double contextSeconds=0,reserve=0;
    S event;
    double eventTime=-1, advanced=0;
    double eventToFeedback() const {
        if (eventTime<0 || displayed<0 || dispatched==Time{}) return -1;
        return end-eventTime+seconds(captured,dispatched)+displayed;
    }
};
struct View {
    Config config;
    int rate=0, channels=0;
    bool running=false, finishing=false, pending=false, partial=false;
    double peak=0, fill=0, fifo=0, elapsed=0, usd=0, sentSeconds=0;
    Index dropped=0, busy=0, missed=0;
    S notice, lastMidiEvidence;
    Index midiAttacks=0, inputNotes=0;
    int lastPitch=-1;
    bool midiOverflow=false;
    std::deque<Turn> rows;
};
class Engine {
public:
    explicit Engine(Transport=send);
    ~Engine();
    void prepare(int rate,int channels);
    void process(const float* const*,int frames,bool offline,bool bypass,const juce::MidiBuffer* midi=nullptr) noexcept;
    S start(Config);
    void stop();
    void finish();
    void displayed(Index session,Index number);
    void clear();
    View view();
    Index responseVersion() const noexcept { return revision.load(std::memory_order_relaxed); }
private:
    struct Frame { Index session, pos; Time stamp; float left,right; };
    struct Job { Clip clip; Index session,number; Time end; MidiWindow midi; S musicalContext; std::shared_ptr<Conversation> thread; };
    std::shared_ptr<Conversation> conversation;
    std::deque<std::shared_ptr<Conversation>> retired;
    // Only the producer updates position. Host suspends callbacks during prepare.
    std::vector<Frame> fifo;
    int channelCount=0;
    bool wasBypassed=false;
    Index producer=0, position=0, lost=0;
    std::atomic<Index> write{0}, read{0}, armed{0}, drops{0}, latest{0};
    std::atomic<Index> publication{0}, publishedSession{0};
    struct Packet { Index session; PianoEvent event; };
    std::vector<Packet> midiFifo;
    std::atomic<Index> midiRead{0}, midiWrite{0}, midiSession{0}, overflowSession{0}, noteMeter{0};
    MidiHistory midiHistory;
    TonalMemory memory;
    std::optional<SessionMemory> structure;
    Presence presence;
    std::atomic<Index> frozen{0};
    Time lastFrame{};
    Index lastSubmitted=0, lastSound=0;
    bool deferred=false;
    void captureMidi(const juce::MidiBuffer&,Index id,Index count,Index& cursor) noexcept;
    std::atomic<float> peak{0};
    std::atomic<bool> offlineMode{false};

    std::mutex mutex;
    View state;
    Index generation=0, expected=0, deadline=0, turns=0, horizon=0;
    std::vector<float> history;
    size_t head=0, filled=0;
    Time started{}, available{}, cooldown{};
    double lastEnd=0;
    std::deque<Observation> recent;
    std::condition_variable jobReady;
    std::deque<Job> jobs;
    size_t busy=0, pending=0;
    Transport transport;
    std::atomic<Index> revision{0};
    std::atomic<bool> quitting{false};
    std::thread consumer, requester, second;
    void reset();
    void cancel();
    void drain();
    void gap(Index);
    void schedule(Time,bool ending=false,Index advance=0);
    void closeCapture();
    void requests();
    void run(Job&);
    Turn* find(const Job&);
};
}
