#include "Midi.h"
#include <bit>
#include <cmath>

namespace astra {
using S=juce::String;
static constexpr const char* names[]{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
S pitchName(int n) { return S(names[n%12])+S(n/12-1); }

void MidiHistory::reset() {
    events.clear();
    channels={};
    incomplete=false;
}
void MidiHistory::append(PianoEvent e) {
    if (events.size()>=32768) incomplete=true;
    if (!incomplete) events.push_back(e);
}
void MidiHistory::trim(uint64_t first) {
    while (!events.empty() && events.front().frame<first) {
        auto e=events.front();
        events.pop_front();
        if (!e.status) { channels={}; continue; }
        auto& c=channels[e.status&15];
        auto& v=c.notes[e.key];
        if ((e.status&240)==0x90 && e.value) v=e.value;
        else if ((e.status&240)!=0xb0) v=c.pedal>=64 ? -std::abs(v) : 0;
        else if (e.key==120) c.notes={};
        else if (e.key==123) {
            for (auto& note : c.notes) note=c.pedal>=64 ? -std::abs(note) : 0;
        } else {
            c.pedal=e.key==64 ? e.value : 0;
            if (c.pedal<64) for (auto& note : c.notes) if (note<0) note=0;
        }
    }
}
MidiWindow MidiHistory::snapshot(uint64_t first) const {
    MidiWindow w;
    w.first=first;
    w.incomplete=incomplete;
    if (incomplete) return w;
    w.events.assign(events.begin(),events.end());
    for (int ch=0;ch<16;++ch) {
        auto& c=channels[ch];
        if (c.pedal) w.carried.push_back({first,uint8_t(0xb0+ch),64,uint8_t(c.pedal)});
        for (int n=0;n<128;++n) {
            auto v=c.notes[n];
            // Internal 0x80 in carried state denotes a pedal-held note.
            if (v) w.carried.push_back({first,uint8_t((v>0?0x90:0x80)+ch),uint8_t(n),uint8_t(std::abs(v))});
        }
    }
    return w;
}

namespace {
bool attack(PianoEvent e) { return (e.status&240)==0x90 && e.value; }
int bit(int pc) { return 1<<(pc%12); }
struct Shape { int root=-1; bool minor=false; };
Shape triad(int mask) {
    for (int root=0;root<12;++root)
        for (int third : {4,3})
            if (mask==(bit(root)|bit(root+third)|bit(root+7))) return {root,third==3};
    return {};
}
S chord(Shape s) { return S(names[s.root])+(s.minor?" minor":" major"); }

// Deliberately conservative. A single triad is chord evidence, not proof
// of a key. Require pitch coverage plus evidence for a specific tonic.
struct Tonality {
    int mask=0, count=0;
    std::array<int,12> hits{};
    std::vector<Shape> chords;
    int first=-1,last=-1;
    void add(int pc) {
        if (!count) first=pc;
        last=pc;
        mask|=bit(pc);
        ++count;
        ++hits[pc];
    }
    S candidate() const {
        if (count<9 || std::popcount(unsigned(mask))<5) return "uncertain";
        int best=0, next=0;
        S result;
        for (int root=0;root<12;++root) for (bool minor : {false,true}) {
            int third=minor?3:4;
            int tonic=bit(root)|bit(root+third)|bit(root+7);
            if ((mask&tonic)!=tonic) continue;
            int scale=tonic|bit(root+2)|bit(root+5)|bit(root+(minor?8:9))|bit(root+(minor?10:11));
            if (minor) scale|=bit(root+11);
            int outside=0;
            for (int i=0;i<12;++i) if (!(bit(i)&scale)) outside+=hits[i];
            if (outside*10>count) continue;
            int arrivals=0, cadences=0;
            Shape previous;
            for (auto c : chords) {
                // A repeated voicing is one harmonic arrival, even in tremolo.
                if (c.root==previous.root && c.minor==previous.minor) continue;
                if (c.root==root && c.minor==minor) {
                    ++arrivals;
                    if (previous.root==(root+7)%12 && !previous.minor) ++cadences;
                }
                previous=c;
            }
            // Broken chords can produce no simultaneous triads at all.
            // Only use boundary pitches when an entire scale is represented.
            bool framed=chords.empty() && first==root && last==root && hits[root]>=3
                && hits[root]==*std::max_element(hits.begin(),hits.end())
                && !outside && std::popcount(unsigned(mask))==7;
            if (!cadences && arrivals<2 && !framed) continue;
            // A V-I shape can also be I-IV in another key. Bound its influence
            // and compare scale fit as a proportion across window lengths.
            int harmonic=3*std::min(arrivals,3)+5*std::min(cadences,2);
            int mismatch=(200*outside+count/2)/count;
            int score=harmonic-mismatch+(framed?5:0);
            if (score>best) { next=best; best=score; result=chord({root,minor}); }
            else next=std::max(next,score);
        }
        return best>=5 && best-next>=3 ? result : S("uncertain");
    }
};

struct Pulse {
    std::vector<uint64_t> onsets;
    void add(uint64_t frame,int rate) {
        if (onsets.empty() || frame-onsets.back()>uint64_t(rate/25)) onsets.push_back(frame);
    }
    int spacing(int rate) const {
        if (onsets.size()<5) return 0;
        std::vector<int> intervals;
        for (size_t i=1;i<onsets.size();++i)
            intervals.push_back(int(std::lround(1000.*(onsets[i]-onsets[i-1])/rate)));
        std::sort(intervals.begin(),intervals.end());
        int median=intervals[intervals.size()/2];
        auto regular=std::count_if(intervals.begin(),intervals.end(),[&](int x){return std::abs(x-median)<=median*0.12;});
        return size_t(regular)*4>=intervals.size()*3 ? median : 0;
    }
};

S describe(PianoEvent e,bool carry) {
    if (!e.status) return "state reset";
    S text;
    if ((e.status&15)!=0) text << "ch" << ((e.status&15)+1) << "/";
    if ((e.status&240)==0xb0) text << "CC" << int(e.key) << "=" << int(e.value);
    else if (carry || attack(e))
        text << (carry && !attack(e)?"sustained ":"") << pitchName(e.key) << ":" << int(e.value);
    else text << "-" << pitchName(e.key);
    return text;
}
}

MidiReport analyseMidi(const MidiWindow& w,int rate) {
    MidiReport report;
    if (w.incomplete) { report.summary="MIDI incomplete - audio only"; return report; }
    Tonality tonal;
    Pulse low,high;
    int mask=0, pedalChanges=0;
    uint64_t group=0;
    S sequence, stack;
    std::vector<int> pitchesInGroup;
    auto flush=[&] {
        if (std::popcount(unsigned(mask))==6) {
            // Require two complete triads in distinct registers. Avoid
            // guessing a polychord from a histogram or successive attacks.
            std::sort(pitchesInGroup.begin(),pitchesInGroup.end());
            int lower=0;
            for (auto pitch : pitchesInGroup) {
                lower|=bit(pitch);
                auto a=triad(lower), b=triad(mask^lower);
                if (a.root>=0 && b.root>=0) {
                    stack=S(double(group-w.first)/rate,2)+"s "+chord(a)+" below "+chord(b);
                    break;
                }
            }
        }
        pitchesInGroup.clear();
        auto shape=triad(mask);
        if (shape.root<0) return;
        tonal.chords.push_back(shape);
        if (tonal.chords.size()<=12)
            sequence << S(double(group-w.first)/rate,2) << "s " << chord(shape) << "  ";
    };
    for (auto e : w.events) {
        if ((e.status&240)==0xb0 && e.key==64) ++pedalChanges;
        if (!attack(e)) continue;
        if (!mask || e.frame-group>uint64_t(rate*0.065)) {
            flush(); mask=0; group=e.frame;
        }
        pitchesInGroup.push_back(e.key);
        mask|=bit(e.key);
        tonal.add(e.key%12);
        (e.key<60?low:high).add(e.frame,rate);
    }
    flush();
    report.attacks=tonal.count;
    bool held=std::any_of(w.carried.begin(),w.carried.end(),[](auto e){return (e.status&240)!=0xb0;});
    if (!tonal.count && !held) {
        report.summary="No MIDI notes - audio only";
        return report;
    }
    S pitches;
    for (int i=0;i<12;++i) if (tonal.hits[i]) pitches << names[i] << "x" << tonal.hits[i] << " ";
    report.key=tonal.candidate();
    report.summary=S(tonal.count)+" attacks   "+S(pedalChanges)+" pedal events   Key estimate: "+report.key;
    S& text=report.evidence;
    text << "MIDI from this window. " << report.summary << ". Pitch counts: " << (pitches.isEmpty()?S("none"):pitches);
    if (stack.isNotEmpty()) text << "\nPossible simultaneous triads within 65 ms: " << stack;
    if (sequence.isNotEmpty()) text << "\nPossible triads from attacks within 65 ms (first 12): " << sequence;
    int l=low.spacing(rate), h=high.spacing(rate);
    if (l || h) {
        text << "\nRegular median onset spacing (registers, not hands):";
        if (l) text << " below C4 " << l << "ms";
        if (h) text << " C4 and up " << h << "ms";
        auto overlap=std::min(low.onsets.empty()?0:low.onsets.back(),high.onsets.empty()?0:high.onsets.back());
        if (l && h && overlap>std::max(low.onsets.front(),high.onsets.front())+uint64_t(rate)
            && std::abs(double(std::max(l,h))/std::min(l,h)-1.5)<0.06)
            text << " (possible 3:2 onset rates)";
    }
    if (!w.carried.empty()) {
        text << "\nAt start (held keys or pedal state):";
        for (size_t i=0;i<std::min<size_t>(w.carried.size(),24);++i) text << " " << describe(w.carried[i],true);
        if (w.carried.size()>24) text << " ...";
    }
    // Bound text cost independently of the number of notes in a long clip.
    if (!w.events.empty()) {
        text << "\n" << (w.events.size()>96?"Last 96 events only":"Events")
             << " (ms from clip start, C4=60, note:velocity, -release, CC64=sustain):";
        for (size_t i=w.events.size()>96?w.events.size()-96:0;i<w.events.size();++i) {
            auto e=w.events[i];
            text << " " << int(std::lround(1000.*(e.frame-w.first)/rate)) << "/" << describe(e,false);
        }
    }
    return report;
}
}

namespace astra {
void TonalMemory::advance(uint64_t frame,int rate) {
    auto length=uint64_t(rate)*6;
    if (frame<span.first+length) return;
    if (frame>confirmed+uint64_t(rate)*36) established.clear();
    auto key=analyseMidi(span,rate).key;
    if (key=="uncertain") key.clear();
    if (key.isNotEmpty() && (key==candidate || key==established)) {
        if (centres.empty() || centres.back()!=key) {
            centres.push_back(key);
            if (centres.size()>4) centres.pop_front();
        }
        established=key;
        confirmed=span.first+length;
    }
    candidate=frame>=span.first+2*length ? S{} : key;
    span={};
    span.first=frame/length*length;
}
void TonalMemory::add(PianoEvent e,int rate) {
    if (!e.status) { *this={}; return; }
    if (!attack(e)) return;
    advance(e.frame,rate);
    if (span.events.size()<4096) span.events.push_back(e);
    else span.incomplete=true;
}
S TonalMemory::describe(uint64_t end,int rate,bool journey) {
    advance(end,rate);
    S text;
    if (journey && centres.size()>1) {
        text << "\nEarlier possible centres in order (historical only)";
        for (auto& centre : centres) text << " / " << centre;
        text << ".";
    }
    if (established.isEmpty()) return text;
    text << "\nEarlier tonal evidence across separate spans: " << established;
    if (candidate!=established) text << " (current centre unconfirmed)";
    text << ". Local chords can differ. MIDI spellings are provisional.";
    // A key signature gives spelling context without respelling every chromatic
    // attack, which would obscure independent harmonic layers.
    struct Signature { const char* major; const char* minor; const char* spelling; };
    static constexpr Signature keys[]{
        {"G","E","F#"}, {"D","B","F# C#"}, {"A","F#","F# C# G#"},
        {"E","C#","F# C# G# D#"}, {"B","G#","F# C# G# D# A#"},
        {"F#","D#","F# C# G# D# A# E#"}, {"F","D","Bb"}, {"Bb","G","Bb Eb"},
        {"Eb","C","Bb Eb Ab"}, {"Ab","F","Bb Eb Ab Db"}, {"Db","Bb","Bb Eb Ab Db Gb"},
        {"Gb","Eb","Bb Eb Ab Db Gb Cb"}
    };
    for (auto key:keys)
        if (established==S(key.major)+" major" || established==S(key.minor)+" minor")
            text << " Likely diatonic spellings: " << key.spelling;
    return text;
}

S describeTexture(const MidiWindow& w,int rate,uint64_t frames) {
    if (frames<2 || w.incomplete) return {};
    struct Part {
        int count=0, lo=127, hi=0, velocity=0, peak=0, releases=0;
        uint64_t duration=0, longest=0;
        Pulse bass;
    } parts[2];
    struct Key { bool on=false, held=false; uint64_t at=0; };
    Key keys[16][128]{};
    bool pedal[16]{};
    int sounding=0;
    auto update=[&](PianoEvent e,bool carried,Part& p){
        if (!e.status) {
            for (auto& channel : keys) for (auto& k : channel) k={};
            std::fill_n(pedal,16,false);
            sounding=0;
            return;
        }
        auto ch=e.status&15;
        auto& k=keys[ch][e.key];
        if ((e.status&240)==0xb0) {
            if (e.key==64 || e.key==121) pedal[ch]=e.key==64 && e.value>=64;
            for (auto& note : keys[ch]) {
                if (e.key==123) note.held=false;
                if (note.on && (e.key==120 || (!note.held && !pedal[ch]))) { note={}; --sounding; }
            }
        } else if (attack(e) || carried) {
            if (!k.on) ++sounding;
            k={true,attack(e),carried ? 0 : e.frame+1};
            if (!carried) {
                ++p.count;
                p.lo=std::min(p.lo,int(e.key)); p.hi=std::max(p.hi,int(e.key));
                p.velocity+=e.value;
                if (e.key<60) p.bass.add(e.frame,rate);
            }
        } else if (k.on && k.held) {
            if (k.at) { ++p.releases; p.duration+=e.frame+1-k.at; }
            k.held=false;
            if (!pedal[ch]) { k={}; --sounding; }
        }
        p.peak=std::max(p.peak,sounding);
    };
    for (auto e : w.carried) update(e,true,parts[0]);
    uint64_t last=w.first, mid=w.first+frames/2, end=w.first+frames;
    auto gap=[&](uint64_t t) {
        if (last<mid) parts[0].longest=std::max(parts[0].longest,std::min(t,mid)-last);
        if (t>=mid) parts[1].longest=std::max(parts[1].longest,t-std::max(last,mid));
        last=t;
    };
    bool crossed=false;
    for (auto e : w.events) {
        if (e.frame>=mid && !crossed) { crossed=true; parts[1].peak=sounding; }
        if (attack(e)) gap(e.frame);
        update(e,false,parts[e.frame>=mid]);
    }
    if (!crossed) parts[1].peak=sounding;
    gap(end);
    S text="\nFirst half then second (attack density is not tempo, bass pulse may be a subdivision):";
    for (auto& p : parts) {
        text << " [" << S(2.*p.count*rate/frames,1) << " attacks/s, peak sounding incl pedal " << p.peak;
        if (p.count) text << ", " << pitchName(p.lo) << "-" << pitchName(p.hi) << ", mean velocity " << p.velocity/p.count;
        if (p.releases) text << ", mean key hold " << int(1000.*p.duration/rate/p.releases) << "ms";
        text << ", longest onset gap " << int(1000.*p.longest/rate) << "ms";
        if (auto spacing=p.bass.spacing(rate)) text << ", bass pulse " << spacing << "ms";
        text << "]";
    }
    return text;
}
}
