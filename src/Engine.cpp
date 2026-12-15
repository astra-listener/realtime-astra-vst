#include "Engine.h"

namespace astra {
using namespace std::chrono_literals;
static_assert(std::atomic<Index>::is_always_lock_free && std::atomic<float>::is_always_lock_free
              && std::atomic<bool>::is_always_lock_free);

Engine::Engine(Transport t) : transport(std::move(t)), consumer([this]{ drain(); }),
    requester([this]{ requests(); }), second([this]{ requests(); }) {}
Engine::~Engine() {
    armed=0;
    {
        std::lock_guard lock(mutex);
        quitting=true;
    }
    jobReady.notify_all();
    consumer.join();
    requester.join();
    second.join();
}

void Engine::prepare(int rate,int channels) {
    stop();
    std::lock_guard lock(mutex);
    state.rate=rate;
    state.channels=channelCount=channels;
    fifo.resize(size_t(rate)*2);
    midiFifo.resize(8192);
    midiRead=midiWrite.load();
    noteMeter=0;
    read=write.load();
    peak=0;
    offlineMode=false;
}

void Engine::captureMidi(const juce::MidiBuffer& events,Index id,Index count,Index& cursor) noexcept {
    auto limit=midiRead.load(std::memory_order_acquire)+midiFifo.size();
    const bool active=id && midiSession.load()==id;
    for (auto meta : events) {
        // Read short messages in place. Never construct a variable-sized SysEx message.
        if (meta.numBytes!=3 || meta.samplePosition<0) continue;
        auto* bytes=meta.data;
        auto kind=bytes[0]&0xf0;
        if (bytes[1]>127 || bytes[2]>127) continue;
        if (kind==0x90 && bytes[2])
            noteMeter.store(((noteMeter.load()>>8)+1)*256+bytes[1]);
        if (!active || Index(meta.samplePosition)>=count) continue;
        if (kind!=0x80 && kind!=0x90 && !(kind==0xb0 && (bytes[1]==64 || bytes[1]==120
            || bytes[1]==121 || bytes[1]==123))) continue;
        if (cursor==limit) { overflowSession=id; break; }
        midiFifo[cursor++%midiFifo.size()]={id,{position+Index(meta.samplePosition),bytes[0],bytes[1],bytes[2]}};
    }
}

void Engine::process(const float* const* input,int n,bool offline,bool bypass,const juce::MidiBuffer* midi) noexcept {
    offlineMode.store(offline,std::memory_order_relaxed);
    if (offline) { armed.store(0); return; }
    if (bypass) { wasBypassed=true; return; }
    if (n<=0 || fifo.empty()) return;
    auto id=armed.load();
    if (id && frozen==id) return;
    if (producer!=id) { producer=id; position=lost=0; }
    auto w=write.load(std::memory_order_relaxed);
    auto room=fifo.size()-(w-read.load(std::memory_order_acquire));
    auto count=id ? std::min(Index(n),room) : 0;
    auto mw=midiWrite.load(std::memory_order_relaxed);
    // A key or pedal may have been released while capture was bypassed.
    if (wasBypassed && count && position && midiSession.load()==id) {
        if (mw-midiRead.load()<midiFifo.size())
            midiFifo[mw++%midiFifo.size()]={id,{position,0,0,0}};
        else overflowSession=id;
    }
    wasBypassed=false;
    if (midi && !midi->isEmpty()) captureMidi(*midi,id,count,mw);
    auto now=Clock::now();
    float level=0;
    for (int i=0;i<n;++i) {
        float l=input[0][i], r=channelCount==2 ? input[1][i] : l;
        level=std::max({level,std::abs(l),std::abs(r)});
        if (Index(i)<count)
            fifo[(w+i)%fifo.size()]={id,position+i,now,l,r};
    }
    peak.store(level,std::memory_order_relaxed);
    if (id) {
        position+=n;
        lost+=n-count;
        // Publish the FIFO cursor and the capture clock as one coherent snapshot.
        // The consumer can defer a racing read. The producer never retries.
        ++publication;
        publishedSession=id;
        midiWrite=mw;
        drops=lost;
        latest.store(position);
        write.store(w+count,std::memory_order_release);
        ++publication;
    }
}

void Engine::reset() {
    auto rate=state.rate, channels=state.channels;
    state={};
    state.rate=rate; state.channels=channels;
    recent.clear(); history.clear();
    midiHistory.reset();
    midiRead=midiWrite.load();
    lastEnd=0; available=cooldown={};
    expected=turns=head=filled=0;
    horizon=lastSubmitted=lastSound=pending=0;
    frozen=0; deferred=false; lastFrame={}; memory={}; structure={}; presence={};
    read=write.load();
}
S Engine::start(Config config) {
    std::lock_guard lock(mutex);
    if (armed) return "Already running";
    if (state.rate<=0 || offlineMode) return "Waiting for real-time audio";
    if (config.interval<1 || config.interval>60 || config.window<1 || config.window>60
        || config.prompt.length()>promptLimit || config.prompt.trim().isEmpty()) return "Check interval, window and instructions";
    if (config.live) config.continuous=true;
    if (config.continuous && (config.budget<1 || config.budget>100))
        return "Check the estimated session budget";
    if (config.live) {
       #if JUCE_WINDOWS
        if (juce::SystemStats::getEnvironmentVariable("OPENAI_API_KEY",{}).trim().isEmpty())
            return "Live requires OPENAI_API_KEY. Restart Cubase with the key set.";
       #else
        return "Live requires Windows";
       #endif
    }
    reset();
    config.sessionMemory=config.sessionMemory && config.useMidi;
    if (config.sessionMemory) structure.emplace();
    state.config=config;
    deadline=Index(config.window)*state.rate;
    if (config.continuous) {
        conversation=std::make_shared<Conversation>();
        if (config.live) conversation->wire=openSocket();
        history.reserve(deadline*state.channels);
    } else history.resize(deadline*state.channels);
    started=Clock::now();
    ++generation;
    midiSession=config.useMidi ? generation : 0;
    armed=generation;
    return {};
}
void Engine::finish() {
    std::lock_guard lock(mutex);
    if (!armed || state.finishing) return;
    frozen=generation;
    state.finishing=true;
}
void Engine::displayed(Index session,Index number) {
    std::lock_guard lock(mutex);
    for (auto& t : state.rows)
        if (t.session==session && t.number==number && t.displayed<0 && t.dispatched!=Time{})
            t.displayed=seconds(t.dispatched,Clock::now());
}
void Engine::cancel() {
    if (!armed && conversation) {
        retired.push_back(std::move(conversation));
        jobReady.notify_one();
        history.clear();
    }
    if (!armed && structure) {
        structure.reset();
        memory={};
    }
    state.finishing=false;
    if (!state.pending) return;
    for (auto& t : state.rows)
        if (t.result.status=="encoding" || t.result.status=="pending") {
            t.result.status="cancelled";
            if (t.dispatch>=0) state.partial=true;
        }
    state.pending=false; pending=0;
}
void Engine::stop() {
    armed=0;
    std::lock_guard lock(mutex);
    cancel();
}
void Engine::clear() {
    std::lock_guard lock(mutex);
    if (!armed) reset();
}
View Engine::view() {
    std::lock_guard lock(mutex);
    state.running=armed!=0;
    if (!state.running) cancel();
    state.peak=peak.load();
    auto meter=noteMeter.load();
    state.inputNotes=meter>>8;
    state.lastPitch=meter ? int(meter&127) : -1;
    state.fifo=fifo.empty()?0:double(write.load()-read.load())/fifo.size();
    state.fill=state.config.continuous ? std::min(1.,state.elapsed/state.config.window)
        : history.empty()?0:double(filled)/history.size();
    return state;
}

void Engine::gap(Index next) {
    if (state.config.continuous) {
        state.notice="Audio gap. Restart the take.";
        armed=0;
        cancel();
        return;
    }
    midiHistory.reset();
    presence={};
    if (structure) structure.emplace();
    head=filled=0; memory={}; deferred=false; lastSound=0;
    state.notice="Gap at "+S(double(expected)/state.rate,6)+" s. Refill from "+S(double(next)/state.rate,6)+" s";
    while (deadline<=next) {
        schedule({});
        deadline+=Index(state.config.interval)*state.rate;
    }
    expected=next;
}

void Engine::drain() {
    while (!quitting) {
        std::this_thread::sleep_for(2ms);
        std::lock_guard lock(mutex);
        auto version=publication.load();
        auto id=publishedSession.load(), end=latest.load(), dropped=drops.load();
        auto cursor=read.load(), limit=write.load(std::memory_order_acquire);
        auto mc=midiRead.load(), ml=midiWrite.load();
        if ((version&1) || publication.load()!=version) continue;
        if (!armed || id!=generation) {
            read=limit; midiRead=ml; cancel();
            if (armed && frozen==generation) armed=0;
            continue;
        }
        horizon=end;
        if (overflowSession==generation && !state.midiOverflow) {
            state.midiOverflow=true;
            presence={};
        }
        const auto window=Index(state.config.window)*state.rate;
        state.elapsed=double(end)/state.rate;
        state.dropped=dropped;
        const auto stride=Index(state.config.interval)*state.rate;
        const bool continuous=state.config.continuous;
        const bool adaptive=state.config.schedule==Schedule::presence;
        const auto advanceLimit=std::min(stride/2,Index(state.rate)*3);
        while (cursor<limit && armed) {
            const auto& f=fifo[cursor++%fifo.size()];
            if (f.session!=generation) continue;
            if (f.pos!=expected) {
                gap(f.pos);
                if (!armed) break;
            }
            while (mc<ml) {
                const auto& packet=midiFifo[mc%midiFifo.size()];
                if (packet.session!=generation) { ++mc; continue; }
                auto e=packet.event;
                if (e.frame>f.pos) break;
                ++mc;
                if (e.frame!=f.pos) continue;
                midiHistory.append(e);
                if (state.config.analysis || state.config.sessionMemory) memory.add(e,state.rate);
                if (structure && !state.midiOverflow) structure->add(e,state.rate);
                if (!e.status) presence={};
                if ((e.status&240)==0x90 && e.value) {
                    ++state.midiAttacks;
                    if (adaptive && !state.midiOverflow) presence.attack(e.value);
                }
            }
            if (continuous) {
                if (expected-lastSubmitted>=Index(state.rate)*120) {
                    state.notice="Audio backlog exceeded two minutes. Take stopped.";
                    armed=0; cancel(); break;
                }
                history.push_back(f.left);
                if (state.channels==2) history.push_back(f.right);
                filled=history.size();
            } else {
                history[head++]=f.left;
                if (state.channels==2) history[head++]=f.right;
                if (head==history.size()) head=0;
                filled=std::min(history.size(),filled+state.channels);
            }
            expected=f.pos+1;
            lastFrame=f.stamp;
            if (state.config.schedule==Schedule::phrase && std::max(std::abs(f.left),std::abs(f.right))>0.003f)
                lastSound=expected;
            if (adaptive && presence.sample(f.left,f.right,expected,state.rate)) {
                if (structure && !state.midiOverflow)
                    presence.suggest(structure->recent(expected,state.rate));
                // Spend the upcoming grid slot early, then resume the original
                // grid. Never queue a second job for that same slot.
                auto cue=presence.current(expected,state.rate);
                if (cue.kind!=Moment::none && expected<deadline && deadline-expected<=advanceLimit
                    && expected>=cue.frame+Index(state.rate)/2 && expected-cue.frame<=window
                    && (continuous ? expected>=window : filled==history.size()) && !state.finishing && busy<(continuous?1:2) && f.stamp>=cooldown
                    && horizon<deadline) {
                    auto grid=deadline;
                    deadline=expected;
                    schedule(f.stamp,false,grid-expected);
                    deadline=grid+stride;
                }
            }
            if (expected==deadline) {
                if (!state.finishing) schedule(filled==history.size() ? f.stamp : Time{});
                deadline+=stride;
            }
        }
        if (armed && expected<end) gap(end);
        if (state.config.useMidi && expected>=window) midiHistory.trim(continuous?lastSubmitted:expected-window);
        if (armed && state.finishing) closeCapture();
        else if (armed && (continuous ? expected>=window : filled==history.size()) && !busy && Clock::now()>=cooldown) {
            // Re-anchor to the latest available audio, never replay a missed clip.
            bool pause=state.config.schedule==Schedule::phrase && lastSound>lastSubmitted
                && expected-lastSound>=Index(state.rate)/2 && expected-lastSubmitted>=stride*2/3;
            if ((deferred || pause) && expected>lastSubmitted && (continuous || lastFrame>=available)) {
                deadline=expected;
                schedule(lastFrame);
                deadline+=stride;
            }
        }
        midiRead.store(mc,std::memory_order_release);
        read.store(cursor,std::memory_order_release);
    }
}

void Engine::closeCapture() {
    // The input has been frozen. Wait for previous replies even if the host
    // stops delivering buffers. Never resend the same window or bypass cooldown.
    if (busy) return;
    if (filled && expected>lastSubmitted && Clock::now()>=cooldown) {
        deadline=expected;
        schedule(lastFrame,true);
        if (state.pending) return;
    }
    if (Clock::now()<cooldown) state.notice="Finish skipped during cooldown";
    armed=0;
    state.finishing=false;
}

void Engine::schedule(Time stamp,bool ending,Index advance) {
    if (state.rows.size()==200) {
        auto old=std::find_if(state.rows.begin(),state.rows.end(),[](const Turn& t){
            return t.result.status!="pending" && t.result.status!="encoding";
        });
        state.rows.erase(old);
    }
    auto& t=state.rows.emplace_back();
    t.session=generation; t.number=++turns;
    t.captured=stamp;
    t.ending=ending;
    bool continuous=state.config.continuous;
    auto first=continuous ? lastSubmitted : ending ? deadline-filled/state.channels : deadline-Index(state.config.window)*state.rate;
    t.end=double(deadline)/state.rate; t.start=double(first)/state.rate;
    bool adaptive=state.config.schedule==Schedule::presence;
    bool parallel=!continuous && (state.config.schedule==Schedule::parallel || adaptive);
    deferred=false;
    auto& status=t.result.status;
    if (stamp==Time{}) status="skipped_gap";
    else if (!ending && (busy>=(parallel?2u:1u) || (!parallel && !continuous && stamp<available))) {
        status="skipped_busy"; ++state.busy;
        deferred=(continuous && adaptive) || state.config.schedule==Schedule::fresh || state.config.schedule==Schedule::phrase;
    }
    else if (!ending && stamp<cooldown) status="skipped_cooldown";
    else if (deadline+Index(state.config.interval)*state.rate<=horizon) status="skipped_late";
    else {
        Clip clip{state.config,state.rate,state.channels,t.start,t.end,std::max(0.,lastEnd-t.start),recent,{}};
        clip.ending=ending;
        if (continuous) {
            // Hand off every frame exactly once. The worker encodes it while
            // the consumer starts gathering the following turn.
            clip.samples.swap(history);
            filled=0;
        } else {
            clip.samples.reserve(filled);
            if (filled==history.size()) clip.samples.insert(clip.samples.end(),history.begin()+head,history.end());
            clip.samples.insert(clip.samples.end(),history.begin(),history.begin()+head);
        }
        MidiWindow midi;
        if (state.config.useMidi) {
            midiHistory.trim(first);
            midi=midiHistory.snapshot(first);
            state.midiOverflow|=midi.incomplete;
            midi.incomplete=state.midiOverflow;
        }
        if (adaptive) {
            clip.freshSeconds=double(deadline-std::max(first,lastSubmitted))/state.rate;
            auto cue=presence.current(deadline,state.rate);
            if (cue.kind!=Moment::none && cue.frame>=first && !midi.incomplete) {
                t.event=cue.name();
                t.eventTime=double(cue.frame)/state.rate;
                clip.focus=t.event+", "+S(t.end-t.eventTime,2)+" s before clip end";
            }
            t.advanced=double(advance)/state.rate;
            presence.submitted(deadline);
        }
        S context;
        if (!midi.incomplete && (state.config.analysis || state.config.sessionMemory))
            context=memory.describe(deadline,state.rate,state.config.sessionMemory);
        if (!midi.incomplete && structure)
            context << structure->describe(first,deadline,state.rate,adaptive?2.5:10.0);
        jobs.push_back({std::move(clip),generation,t.number,stamp,std::move(midi),std::move(context),conversation});
        lastSubmitted=deadline;
        ++busy; ++pending;
        state.pending=true;
        status="encoding";
        jobReady.notify_one();
        return;
    }
    ++state.missed;
}

Turn* Engine::find(const Job& j) {
    if (armed!=j.session) return nullptr;
    for (auto& row : state.rows) if (row.number==j.number) return &row;
    return nullptr;
}
void Engine::requests() {
    while (!quitting) {
        std::unique_lock lock(mutex);
        jobReady.wait(lock,[this]{ return quitting || !jobs.empty() || !retired.empty(); });
        if (quitting) return;
        if (!retired.empty()) {
            auto idle=std::move(retired.front()); retired.pop_front();
            lock.unlock();
            continue;
        }
        auto work=std::move(jobs.front());
        jobs.pop_front();
        lock.unlock();
        try { run(work); }
        catch (...) {
            std::lock_guard guard(mutex);
            if (auto* t=find(work)) {
                t->result.status="worker error"; state.partial=true;
                if (work.thread) { armed=0; cancel(); }
            }
        }
        lock.lock();
        --busy;
        if (work.session==generation) {
            if (pending) --pending;
            state.pending=pending!=0;
            available=Clock::now();
        }
        lock.unlock();
    }
}
void Engine::run(Job& j) {
    auto cancelled=[&]{ return armed!=j.session; };
    if (cancelled()) return;
    auto begin=Clock::now();
    if (j.clip.config.useMidi) {
        auto report=analyseMidi(j.midi,j.clip.rate);
        if (report.evidence.isNotEmpty()) {
            report.evidence << j.musicalContext;
            if (j.clip.config.analysis)
                report.evidence << describeTexture(j.midi,j.clip.rate,j.clip.samples.size()/j.clip.channels);
        }
        j.clip.midiEvidence=report.evidence;
        std::lock_guard lock(mutex);
        auto* row=find(j);
        if (!row) return;
        row->midiSummary=report.summary;
        row->evidence=report.evidence;
        for (auto it=state.rows.rbegin();it!=state.rows.rend();++it)
            if (it->midiSummary.isNotEmpty()) { state.lastMidiEvidence=it->evidence; break; }
    }
    Conversation::Request frame;
    if (j.thread) frame=j.thread->prepare(j.clip);
    auto body=j.thread ? std::move(frame.body) : encode(j.clip);
    Time dispatch;
    {
        std::lock_guard lock(mutex);
        auto* t=find(j);
        if (!t) return;
        if (j.thread) {
            t->contextSeconds=j.clip.end-frame.origin;
            t->replay=frame.replay;
            t->reserve=frame.reserve;
            if (j.clip.config.live && !frame.fits(state.usd,j.clip.config.budget)) {
                t->result.status="Next turn may exceed budget. Take stopped.";
                t->result.fatal=true;
                armed=0; cancel(); return;
            }
        }
        dispatch=Clock::now();
        t->encoding=seconds(begin,dispatch);
        t->bytes=body.size();
        t->dispatched=dispatch;
        t->dispatch=seconds(started,dispatch);
        t->result.status="pending";
        state.sentSeconds+=j.clip.end-j.clip.start;
    }
    Stream stream([&](S text){
        auto now=Clock::now();
        std::lock_guard lock(mutex);
        if (auto* t=find(j)) {
            if (t->first<0) { t->first=seconds(dispatch,now); t->age=seconds(j.end,now); }
            t->result.text=text;
            ++revision;
        }
    });
    // A replay starts a new lineage. Renew the socket too, keeping each
    // connection comfortably inside the provider's lifetime limit.
    if (j.thread && frame.replay && j.clip.config.live) j.thread->wire=openSocket();
    auto& wire=j.thread && j.thread->wire ? j.thread->wire : transport;
    auto h=wire(j.clip.config,body,cancelled,[&](auto chunk){ return !cancelled() && stream.feed(chunk); });
    auto end=Clock::now();
    auto result=stream.finish(h);
    if (j.thread && !cancelled()) {
        if (!j.clip.config.live && result.responseID.isEmpty()) result.responseID="mock-"+S(j.number);
        if (result.success() && result.responseID.isNotEmpty()) j.thread->commit(std::move(frame),result);
        else if (result.success()) result.status="Missing conversation ID";
        if (!result.success() || (j.clip.config.live && result.usage.estimate()<0)) {
            result.fatal=true;
            if (result.success()) result.status="Unknown cost. Take stopped.";
        }
        result.responseID.clear();
    }
    std::lock_guard lock(mutex);
    auto* t=find(j);
    if (!t) return;
    t->complete=seconds(dispatch,end);
    if (t->first<0 && result.success()) {
        t->first=t->complete;
        t->age=seconds(j.end,end);
    }
    t->network=h.times;
    t->http=h.code;
    t->result=result;
    ++revision;
    auto estimate=result.usage.estimate();
    if (estimate>=0) state.usd+=estimate;
    if (!result.success() || estimate<0) state.partial=true;
    if (result.success()) {
        lastEnd=std::max(lastEnd,j.clip.end);
        if (result.status=="complete" && j.clip.config.context) {
            auto pos=std::find_if(recent.begin(),recent.end(),[&](auto& o){return o.end>j.clip.end;});
            recent.insert(pos,Observation{j.clip.start,j.clip.end,result.text.substring(0,500)});
            if (recent.size()>3) recent.pop_front();
        }
    }
    if (result.cooldown>0) cooldown=std::max(cooldown,end+std::chrono::milliseconds(int64_t(result.cooldown*1000)));
    if (result.fatal) {
        state.notice=result.status;
        armed=0;
        cancel();
    }
}
}
