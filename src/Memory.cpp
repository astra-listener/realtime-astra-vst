#include "Memory.h"
#include <bit>
#include <cmath>

namespace astra {
using S=juce::String;

const char* Moment::name() const {
    switch (kind) {
        case texture: return "change in activity";
        case swell: return "surge in intensity";
        case pause: return "sound falling away";
        case harmony: return "shift in harmonic colour";
        case accent: return "broad accent";
        case theme: return "possible phrase return";
        default: return "";
    }
}

void Presence::attack(int velocity) {
    ++bin.attacks;
    bin.velocity+=velocity;
}

void Presence::suggest(Moment cue) {
    if (cue.kind!=Moment::none && cue.frame>=sent &&
        (cue.kind>pending.kind || (cue.kind==pending.kind && cue.frame>pending.frame)))
        pending=cue;
}

Moment Presence::current(uint64_t end,int rate) const {
    return pending.frame<=end && end-pending.frame<=uint64_t(rate)*5/2 ? pending : Moment{};
}

void Presence::submitted(uint64_t end) {
    sent=end;
    pending={};
}

bool Presence::sample(float left,float right,uint64_t end,int rate) {
    double level=std::max(std::abs(left),std::abs(right));
    bin.energy+=level*level;
    if (++bin.frames<std::max(1,rate/4)) return false;
    pending=current(end,rate);
    bin.energy/=bin.frames;
    if (older.frames && (!lastContrast || end-lastContrast>=uint64_t(rate)*2)) {
        // Require preceding activity to avoid triggering on first sound.
        auto before=(older.energy+previous.energy)/2;
        int count=older.attacks+previous.attacks;
        Moment::Kind kind=Moment::none;
        if (older.energy>0.0001 && previous.energy>0.0001 && bin.energy<0.000009)
            kind=Moment::pause;
        else if ((before>0.00001 && bin.energy>before*6 && bin.energy>0.0004)
              || (count>=4 && bin.attacks>=3 &&
                  bin.velocity/bin.attacks>=(older.velocity+previous.velocity)/count+24))
            kind=Moment::swell;
        else if ((count>=2 && bin.attacks>=5 && bin.attacks*2>=count*3)
              || (count>=10 && bin.attacks<=1))
            kind=Moment::texture;
        if (kind!=Moment::none) {
            // Incoming frames are zero-based. Use the first frame of the
            // changed bin as the approximate onset.
            suggest({kind,end-bin.frames});
            lastContrast=end;
        }
    }
    older=previous;
    previous=bin;
    bin={};
    return true;
}

Moment SessionMemory::recent(uint64_t end,int rate) {
    double now=double(end)/rate;
    if (onset.count && now-onset.top.time>0.055) flush();
    // A broken chord may settle just before a rest. Check its trailing
    // window even if the next attack has not yet arrived.
    if (!attacks.empty() && now-attacks.back().time<0.25) harmony(now);
    for (auto [cue,kind] : {std::pair{&reprise,Moment::theme}, {&arrival,Moment::accent}, {&change,Moment::harmony}})
        if (cue->text.isNotEmpty() && now-cue->time<=2.5)
            return {kind,uint64_t(std::llround(cue->time*rate))};
    return {};
}

void SessionMemory::add(PianoEvent e,int rate) {
    if (!e.status) { *this={}; return; }
    if ((e.status&240)!=0x90 || !e.value) return;
    Note n{double(e.frame)/rate,e.key,e.value};
    if (onset.count && n.time-onset.top.time>0.055) flush();
    if (!onset.count) onset.top=n;
    else if (n.pitch>onset.top.pitch) onset.top={onset.top.time,n.pitch,n.velocity};
    onset.low=std::min(onset.low,n.pitch);
    onset.peak=std::max(onset.peak,n.velocity);
    ++onset.count;
    attacks.push_back(n);
    while (attacks.size()>4096 || attacks.front().time<n.time-30) attacks.pop_front();
}

void SessionMemory::flush() {
    auto n=onset.top;
    // Try the complete upper contour, a projected line amidst softer figures,
    // and the upper register alone. None of these identifies a physical hand.
    trace(lines[0],n);
    if (n.velocity>=85) trace(lines[1],n);
    if (n.pitch>=60) trace(lines[2],n);
    if (n.time-lastScan>=0.18) {
        harmony(n.time);
        lastScan=n.time;
    }
    double gap=n.time-previous;
    int width=n.pitch-onset.low;
    if (onset.count>=4 && width>=24 && onset.peak>=95) {
        int weight=onset.peak+std::min(8,onset.count)*4+std::min(width,60)/2;
        bool record=strongest && weight>=strongest+10;
        bool pause=gap>=0.32 && gap<=2.5;
        if (record || (pause && n.time-arrival.time>5)) {
            S text="Broad accent from "+pitchName(onset.low)+" to "+pitchName(n.pitch);
            if (pause) text << " after " << S(gap,2) << "s between attacks";
            if (record) text << ", stronger combined velocity/width/size than earlier broad accents";
            arrival={n.time,text};
        }
        if (weight>strongest) {
            strongest=weight;
            strongestTime=n.time;
        }
    }
    previous=n.time;
    onset={};
}

void SessionMemory::trace(std::deque<Note>& line,Note n) {
    if (!line.empty() && n.time-line.back().time>2.5) line.clear();
    line.push_back(n);
    if (line.size()>7) line.pop_front();
    if (line.size()!=7 || n.time-line.front().time<1.2) return;
    Pattern p{line.front().time,n.time,line.front().pitch,{},{}};
    unsigned classes=0;
    bool rising=false,falling=false;
    for (size_t i=0;i<7;++i) {
        classes|=1u<<(line[i].pitch%12);
        if (!i) continue;
        int step=line[i].pitch-line[i-1].pitch;
        if (std::abs(step)>16) return;
        rising|=step>0;
        falling|=step<0;
        p.steps[i-1]=step;
        p.rhythm[i-1]=(line[i].time-line[i-1].time)/(p.end-p.start);
    }
    if (!rising || !falling || std::popcount(classes)<4) return;
    // Total absolute difference between the six normalised durations.
    // This admits rubato while rejecting the test phrase flattened to equal notes.
    constexpr double rhythmTolerance=0.15;
    // The same seven notes can appear in all three projections.
    for (auto it=patterns.rbegin();it!=patterns.rend() && it->end==p.end;++it)
        if (it->start==p.start && it->steps==p.steps && it->rhythm==p.rhythm) return;
    for (auto it=patterns.rbegin();it!=patterns.rend();++it) {
        if (it->steps!=p.steps) continue;
        double error=0;
        for (size_t i=0;i<6;++i) error+=std::abs(p.rhythm[i]-it->rhythm[i]);
        if (error>rhythmTolerance) continue;
        // The nearest match must be well separated. A looping figure is
        // not a return merely because its first occurrence is now distant.
        if (p.start-it->end>=15 && p.end-reprise.time>=12) {
            S text="Possible phrase return. Seven upper notes match intervals and relative rhythm from ";
            text << S(p.start-it->start,1) << "s earlier, starting " << pitchName(it->pitch)
                 << " then " << pitchName(p.pitch) << " (" << (p.pitch-it->pitch) << " semitones).";
            if (std::abs(it->start-strongestTime)<3) text << " Earlier phrase near a broad accent.";
            reprise={p.end,text};
        }
        break;
    }
    if (patterns.size()==4096) patterns.pop_front();
    patterns.push_back(p);
}

// A local triadic emphasis can move before a key has been established.
// Require coverage in a short passage, including a low root, and reject ties.
void SessionMemory::harmony(double now) {
    std::array<int,12> hits{};
    int count=0,low=128;
    double first=now;
    for (auto it=attacks.rbegin();it!=attacks.rend() && it->time>=now-1.2;++it) {
        ++hits[it->pitch%12];
        low=std::min(low,it->pitch);
        ++count;
        first=it->time;
    }
    if (count<6 || now-first<0.65) return;
    S found;
    for (int root=0;root<12;++root) for (int third : {3,4}) {
        int a=hits[root],b=hits[(root+third)%12],c=hits[(root+7)%12];
        if (a<2 || !b || !c || (a+b+c)*5<count*4) continue;
        bool bass=false;
        for (auto it=attacks.rbegin();it!=attacks.rend() && it->time>=now-1.2;++it)
            if (it->pitch<=low+12 && it->pitch%12==root) { bass=true; break; }
        if (!bass) continue;
        if (found.isNotEmpty()) return;
        found=pitchName(60+root).dropLastCharacters(1)+(third==4?" major":" minor");
    }
    if (found.isEmpty()) return;
    if (found!=colour && now-colourTime<=8 && colour.isNotEmpty())
        change={now,"Local triad emphasis moved from "+colour+" to "+found+". Key change unconfirmed."};
    colour=found;
    colourTime=now;
}

S SessionMemory::trajectory(double end) const {
    struct Part { int count=0,sum=0; };
    for (int length : {30,12,6}) {
        Part parts[3]{};
        for (auto it=attacks.rbegin();it!=attacks.rend() && it->time>=end-length;++it) {
            auto& part=parts[std::clamp(int((it->time-end+length)*3/length),0,2)];
            ++part.count;
            part.sum+=it->velocity;
        }
        auto [a,b,c]=parts;
        if (a.count<3 || b.count<3 || c.count<3) continue;
        int x=a.sum/a.count,y=b.sum/b.count,z=c.sum/c.count;
        bool dynamics=(y-x>=5 && z-y>=5) || (x-y>=5 && y-z>=5);
        bool density=(b.count>a.count && c.count>b.count && c.count>=2*a.count)
                  || (b.count<a.count && c.count<b.count && a.count>=2*c.count);
        if (!dynamics && !density) continue;
        S text;
        text << "Last " << length << "s in thirds, mean attack velocity " << x << "/" << y << "/" << z
             << ", attack counts " << a.count << "/" << b.count << "/" << c.count << ".";
        return text;
    }
    return {};
}

S SessionMemory::describe(uint64_t first,uint64_t end,int rate,double cueAge) {
    double now=double(end)/rate;
    if (onset.count && now-onset.top.time>0.055) flush();
    if (!attacks.empty() && now-attacks.back().time<0.25) harmony(now);
    S text;
    for (auto* cue : {&reprise,&arrival,&change}) {
        if (cue->time>=double(first)/rate && now-cue->time<=cueAge && cue->text.isNotEmpty())
            text << " " << cue->text;
        cue->text.clear();
    }
    auto arc=trajectory(now);
    if (arc.isNotEmpty()) text << " " << arc;
    return text.isEmpty() ? S{} : "\nSession memory (tentative)."+text;
}
}
