#include "Protocol.h"
#include <stdexcept>

namespace astra {
using V = juce::var;
static V object(std::initializer_list<std::pair<const char*,V>> items) {
    auto* obj = new juce::DynamicObject;
    for (auto& [key,value] : items) obj->setProperty(key,value);
    return V(obj);
}

std::string encode(const Clip& c,std::string* header) {
    juce::MemoryBlock wav(44+2*c.samples.size());
    juce::MemoryOutputStream wavHeader(wav.getData(),44);
    auto size = int(c.samples.size()*2);
    wavHeader.write("RIFF",4); wavHeader.writeInt(36+size); wavHeader.write("WAVEfmt ",8);
    wavHeader.writeInt(16); wavHeader.writeShort(1); wavHeader.writeShort(short(c.channels));
    wavHeader.writeInt(c.rate); wavHeader.writeInt(c.rate*c.channels*2);
    wavHeader.writeShort(short(2*c.channels)); wavHeader.writeShort(16);
    wavHeader.write("data",4); wavHeader.writeInt(size);
    auto* pcm=static_cast<uint8_t*>(wav.getData())+44;
    for (auto x : c.samples) {
        auto sample = std::isfinite(x) ? std::clamp(x,-1.f,1.f) : 0.f;
        auto value=uint16_t(std::min(32767L,std::lround(sample*32768)));
        *pcm++=uint8_t(value);
        *pcm++=uint8_t(value>>8);
    }

    S prompt="Capture seconds (not project position): [";
    prompt << S(c.start,6) << ", " << S(c.end,6) << "). Overlap with last successful clip: "
           << S(c.overlap,6) << " s.";
    if (header) prompt="New playing ["+S(c.start,3)+", "+S(c.end,3)+") seconds.";
    if (!header && c.config.context)
        for (auto& o : c.recent)
            prompt << "\nEarlier observation [" << S(o.start,6) << ", " << S(o.end,6)
                   << "): " << o.text;
    S guidance=c.config.prompt;
    if (c.config.schedule==Schedule::presence) {
        if (c.freshSeconds>0)
            prompt << "\nFocus on the last " << S(c.freshSeconds,2) << " s of new playing. Earlier audio is context.";
        if (c.focus.isNotEmpty())
            prompt << "\nPossible recent event (" << c.focus << "). Trust what you hear. Do not repeat this label.";
        if (!c.ending && c.config.context && !c.recent.empty() && c.end-c.recent.back().end<10)
            prompt << "\nYou commented recently. Prefer [QUIET] unless something exceptional just happened.";
    }
    if (c.ending) prompt << "\nThe player has finished. Listen to the ending and offer one brief closing observation if worthwhile.";
    if (header && c.config.useMidi) {
        // Keep standing guidance stable even during rests and MIDI gaps.
        prompt << "\n" << (c.midiEvidence.isEmpty()?S("No reliable MIDI in this excerpt."):c.midiEvidence);
        guidance << "\nUse fresh MIDI for pitch and timing, audio for expression. No exact pitches without evidence. "
                    "Treat past remarks and MIDI estimates as tentative. Tell passing chords from established modulations. "
                    "Notice recurring shapes, new keys, and how similar ideas change touch or density.";
    } else if (c.config.useMidi) {
        if (c.midiEvidence.isEmpty()) {
            guidance << "\nNo reliable MIDI in this clip. Avoid identifying exact pitches, chords or keys from audio alone.";
        } else {
            prompt << "\n" << c.midiEvidence;
            guidance << "\nUse this clip's MIDI for pitch and timing evidence, and audio for expression. "
                     << "Earlier comments are fallible, never evidence. Distinguish simultaneous layers from successive chords. "
                     << "Key, triad and rhythm estimates are hypotheses. Never infer a key from one chord. Only name a modulation with sustained evidence of a new tonic. "
                     << "Omit exact claims when evidence is uncertain or conflicts with the audio. "
                     << "Prefer current evidence over previous comments. Do not quote timestamps or MIDI data.";
            if (c.config.sessionMemory)
                guidance << "\nListen for the larger arc. Prioritise a convincing theme return, climactic arrival or modulation, "
                         << "then a build, release or change of character. Connect how the player shaped it to its emotional effect. "
                         << "Session clues are tentative. A matching figure may be accompaniment. Transposition alone cannot establish a key. "
                         << "When unsure, stay with a fresh performance detail or remain quiet.";
        }
    }
    if (header) {
        guidance=guidance.replace("overlapping excerpts every five seconds","consecutive excerpts")
                         .replace("overlapping excerpts","consecutive excerpts");
        guidance << "\nThese are consecutive parts of one performance. Compare current playing with the earlier music. "
                 << "Notice changes in texture, articulation, technical demands, dynamics and the roles of voices. "
                 << "Mention a return or transposition when supported. Prefer specific playing over generic praise. "
                 << "Do not repeat yourself or mention timestamps. Allow silence between observations.";
        *header=juce::JSON::toString(object({{"type","response.create"},{"model",model},{"store",false},
            {"reasoning",object({{"effort","low"}})},{"max_output_tokens",256},{"instructions",guidance}}),true).toStdString();
        header->pop_back();
    }
    // Serialize all variable text with JUCE. The audio URL is the final
    // content item. Base64 has no JSON escapes, so fill its bytes in place.
    constexpr auto audio="data:audio/wav;base64,";
    juce::Array<V> content { object({{"type","input_text"},{"text",prompt}}),
                             object({{"type","input_audio"},{"audio_url",audio}}) };
    juce::Array<V> input {object({{"role","user"},{"content",content}})};
    auto body=juce::JSON::toString(header ? input[0] : object({
        {"model",model},{"store",false},{"stream",true},{"reasoning",object({{"effort","low"}})},
        {"max_output_tokens",512},{"instructions",guidance},{"input",input}
    }),true).toStdString();
    const auto pos=body.rfind(audio);
    if (pos==std::string::npos) throw std::runtime_error("Missing audio URL");
    const auto offset=pos+std::char_traits<char>::length(audio);
    const auto bytes=4*((wav.getSize()+2)/3);
    body.insert(offset,bytes,'=');
    juce::MemoryOutputStream target(body.data()+offset,bytes);
    if (!juce::Base64::convertToBase64(target,wav.getData(),wav.getSize()) || target.getDataSize()!=bytes)
        throw std::runtime_error("Incomplete WAV encoding");
    return body;
}

double Usage::estimate() const {
    constexpr double ordinary=8, read=0.40, write=10, generated=40;
    int r=std::max(0,cached), w=std::max(0,written);
    if (input<0 || output<0 || input>272000 || r>input || w>input-r) return -1;
    return ((input-r-w)*ordinary+r*read+w*write+output*generated)/1e6;
}

static void classify(Result& r, int code, S error, double retry=-1) {
    if (error=="insufficient_quota" || error=="billing_hard_limit_reached") {
        r.status="Quota exhausted. Check billing."; r.fatal=true;
    } else if (code==429 || error=="rate_limit_exceeded") {
        r.status="Rate limited"; r.cooldown=retry>=0 ? retry : 30;
    } else if (code==401 || error=="invalid_api_key") {
        r.status="Invalid OPENAI_API_KEY"; r.fatal=true;
    } else if (code==403 || code==404 || error=="model_not_found") {
        r.status="Check Astra model access"; r.fatal=true;
    } else if ((code>=400 && code<500 && code!=408) || error=="invalid_request_error"
               || error=="unsupported_parameter" || error=="unsupported_value") {
        r.status="Request rejected. Check Astra audio and reasoning support."; r.fatal=true;
    } else r.status=code==408 ? "timeout" : "request failed";
}

void Stream::malformed() { terminal=true; result.status="malformed"; }

bool Stream::feed(std::string_view part) {
    if ((bytes+=part.size())>2*1024*1024) malformed();
    for (char ch : part) {
        if (terminal) break;
        if (ch=='\n' && cr) { cr=false; continue; }
        cr=ch=='\r';
        if (!cr && ch!='\n') { line+=ch; continue; }
        if (line.empty() && !data.empty()) { event(); data.clear(); }
        else if (line.starts_with("data:")) { data+=line.substr(5); data+='\n'; }
        line.clear();
    }
    return !terminal;
}

static int count(const V& x) { return x.isInt() && int(x)>=0 ? int(x) : -1; }

void Stream::event() {
    if (data.starts_with(" [DONE]") || data.starts_with("[DONE]")) return;
    if (!juce::CharPointer_UTF8::isValidString(data.data(),int(data.size()))) return malformed();
    auto e=juce::JSON::parse(S::fromUTF8(data.data(),int(data.size())));
    if (!e["type"].isString()) return malformed();
    auto type=e["type"].toString();
    if (type=="response.output_text.delta") {
        if (!e["delta"].isString()) return malformed();
        auto delta=e["delta"].toString();
        if (delta.isNotEmpty()) { result.text+=delta; show(result.text); }
        return;
    }
    if (type!="error" && type!="response.completed" && type!="response.incomplete"
        && type!="response.failed") return;
    terminal=true;
    auto r=e["response"], u=r["usage"], d=u["input_tokens_details"];
    result.usage={count(u["input_tokens"]),count(d["cached_tokens"]),count(d["cache_write_tokens"]),
                  count(u["output_tokens"]),count(u["output_tokens_details"]["reasoning_tokens"])};
    result.responseID=r["id"].toString();
    result.modelID=r["model"].toString();
    if (type=="error" || type=="response.failed") {
        auto code=(type=="error" ? e["code"] : r["error"]["code"]).toString();
        if (code.isEmpty()) code=e["error"]["code"].toString();
        classify(result,0,code);
        if (code=="previous_response_not_found") result.status="Conversation expired. Restart take.";
        if (code=="audio_too_large") result.status="Audio context limit reached.";
        return;
    }
    if (type=="response.incomplete" || r["status"].toString()=="incomplete") {
        result.status="incomplete"; return;
    }
    if (r["status"].toString()!="completed" || !r["output"].isArray()) return malformed();
    S finalText;
    for (const auto& item : *r["output"].getArray()) {
        if (item["type"].toString()!="message") continue;
        auto* parts=item["content"].getArray();
        if (!parts) return malformed();
        for (const auto& part : *parts)
            if (part["type"].toString()=="output_text") {
                if (!part["text"].isString()) return malformed();
                finalText+=part["text"].toString();
            }
    }
    result.text=finalText;
    result.status=finalText.trim().isEmpty() ? "no text" :
                  finalText.trim()=="[QUIET]" ? "quiet" : "complete";
}

Result Stream::finish(Http h) {
    if (h.code>=300) classify(result,h.code,h.error,h.retry);
    else if (h.error.isNotEmpty()) result.status=h.error;
    else if (!terminal) result.status="interrupted";
    return result;
}
}
