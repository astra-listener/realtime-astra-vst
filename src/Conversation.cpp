#include "Conversation.h"
#include <numbers>
#include <stdexcept>

namespace astra {
namespace {
// Work on the analysis copy. Use absolute output sample indices to avoid
// accumulating fractional-frame drift across adaptive clip boundaries.
void mono(Clip& clip) {
    const int n=int(clip.samples.size()/clip.channels);
    auto& x=clip.samples;
    if (clip.channels==2) {
        double energy=0,mix=0;
        for(int i=0;i<n;++i) {
            double a=x[2*i],b=x[2*i+1];
            energy+=a*a+b*b;
            mix+=(a+b)*(a+b);
        }
        bool cancelled=energy>0 && mix<.02*energy;
        for(int i=0;i<n;++i) x[i]=cancelled ? x[2*i] : .5f*(x[2*i]+x[2*i+1]);
        x.resize(n);
        clip.channels=1;
    }
    constexpr int target=44100;
    if (clip.rate==target || n==0) return;
    const auto a=std::llround(clip.start*target), b=std::llround(clip.end*target);
    std::vector<float> y(size_t(b-a));
    const double ratio=double(clip.rate)/target;
    // Polyphase windowed sinc, low-pass before decimation.
    constexpr int phases=256;
    const int radius=int(std::ceil(12*std::max(1.,ratio)));
    const double cutoff=std::min(1.,1./ratio);
    std::vector<float> table(phases*radius*2);
    for(int p=0;p<phases;++p) {
        double total=0;
        auto* row=table.data()+p*radius*2;
        for(int j=0;j<2*radius;++j) {
            double d=(j-radius+1-double(p)/phases)*std::numbers::pi;
            total+=row[j]=float((d==0?cutoff:std::sin(d*cutoff)/d)*(.5+.5*std::cos(d/radius)));
        }
        for(int j=0;j<2*radius;++j) row[j]/=float(total);
    }
    auto origin=std::llround(clip.start*clip.rate);
    for(auto k=a;k<b;++k) {
        double at=k*ratio-origin;
        int pos=int(std::floor(at));
        auto* row=table.data()+std::clamp(int((at-pos)*phases),0,phases-1)*2*radius;
        float sum=0;
        for(int j=0;j<2*radius;++j) sum+=row[j]*x[std::clamp(pos-radius+1+j,0,n-1)];
        y[size_t(k-a)]=sum;
    }
    x.swap(y);
    clip.rate=target;
}
}

Conversation::Request Conversation::prepare(Clip& clip) {
    if (std::abs(cursor-clip.start)>1e-6 || clip.end<=clip.start || clip.end-clip.start>120)
        throw std::runtime_error("audio discontinuity");
    mono(clip);
    Request req;
    req.start=clip.start; req.end=clip.end;
    req.origin=turns.empty()?clip.start:turns.front().start;
    req.replay=clip.end-req.origin>600;
    if (req.replay) {
        auto cutoff=std::max(req.origin+60,clip.end-600);
        req.origin=clip.start;
        for (auto& entry:turns)
            if (entry.start>=cutoff) { req.origin=entry.start; break; }
    }
    // Keep the stable instructions on every request. Earlier audio, evidence
    // and assistant replies live in the parent, including quiet responses.
    std::string header;
    req.item=encode(clip,&header);
    req.body=std::move(header);
    if (!req.replay && parent.isNotEmpty())
        req.body+=",\"previous_response_id\":"+juce::JSON::toString(parent,true).toStdString();
    req.body+=",\"input\":[";
    if (req.replay) {
        size_t bytes=req.body.size()+req.item.size()+2;
        for (auto& e:turns) if (e.start>=req.origin)
            bytes+=e.input.size()+e.reply.size()+48;
        req.body.reserve(bytes);
        for (auto& e:turns) if (e.start>=req.origin) {
            req.body+=e.input;
            req.body+=",{\"role\":\"assistant\",\"content\":";
            req.body+=e.reply;
            req.body+="},";
        }
    }
    req.body+=req.item;
    req.body+="]}";
    // Conservative estimate at the 30-minute cache-write rate. Reserve for
    // the entire prior billable context, new text, audio and output ceiling.
    auto fresh=std::ceil(20*(clip.end-clip.start))+clip.midiEvidence.getNumBytesAsUTF8()
              +clip.config.prompt.getNumBytesAsUTF8()+1200;
    req.reserve=(tokens+fresh)*.000010+256*.000040;
    return req;
}

void Conversation::commit(Request&& req,const Result& result) {
    while (!turns.empty() && turns.front().start<req.origin) turns.pop_front();
    turns.push_back({req.start,std::move(req.item),juce::JSON::toString(result.text,true).toStdString()});
    cursor=req.end;
    parent=result.responseID;
    tokens=std::max(0,result.usage.input)+std::max(0,result.usage.output);
}
}
