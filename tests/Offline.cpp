#include "Plugin.h"
#include "Pairing.h"
#include <iostream>

using namespace astra;
using namespace std::chrono_literals;
#define CHECK(test) do { if (!(test)) throw std::runtime_error("line "+std::to_string(__LINE__)+": " #test); } while(false)

template<class Predicate>
void waitFor(Predicate done) {
    auto until=Clock::now()+10s;
    while (!done()) {
        CHECK(Clock::now()<until);
        std::this_thread::sleep_for(2ms);
    }
}
static int sample(int i,int ch) { return ((i*31+ch*3001)%65536)-32768; }
struct Rig {
    Processor p;
    Engine& e=p.engine;
    int rate, channels, index=0;
    juce::MidiBuffer midi;
    Rig(int r,int c,Transport transport=astra::send) : p(std::move(transport)),rate(r),channels(c) {
        p.setPlayConfigDetails(c,c,r,1024);
        p.prepareToPlay(r,1024);
        CHECK(p.getLatencySamples()==0 && !p.supportsDoublePrecisionProcessing());
        CHECK(p.getTotalNumInputChannels()==c);
    }
    void block(int n,bool bypass=false) {
        juce::AudioBuffer<float> b(channels,n);
        for (int c=0;c<channels;++c)
            for (int i=0;i<n;++i) b.setSample(c,i,sample(index+i,c)/32768.f);
        if (bypass) p.processBlockBypassed(b,midi);
        else p.processBlock(b,midi);
        for (int c=0;c<channels;++c)
            for (int i=0;i<n;++i) CHECK(b.getSample(c,i)==sample(index+i,c)/32768.f);
        index+=n;
    }
    void feed(int frames) {
        int sizes[]={17,513,1024,1,191,256};
        int k=0;
        while (frames>0) {
            auto n=std::min(frames,sizes[k++%6]);
            block(n); frames-=n;
            if (k%32==0 && e.view().fifo>0.5) drained();
        }
        drained();
    }
    void drained() { waitFor([&]{ return e.view().fifo==0; }); }
    View done(size_t n) {
        waitFor([&]{ auto v=e.view(); return v.rows.size()>=n && !v.pending; });
        auto v=e.view();
        CHECK(v.rows.size()==n);
        return v;
    }
};

static void passthrough() {
    for (int rate : {44100,48000}) for (int channels : {1,2}) {
        Rig r(rate,channels);
        r.block(0); r.feed(rate);
        CHECK(!r.e.view().running && r.e.view().elapsed==0);
        Config c{1,1}; c.mock=Mock::slow;
        CHECK(r.e.start(c).isEmpty());
        r.block(0); r.block(97,true); r.feed(rate+91);
        waitFor([&]{ auto v=r.e.view(); return !v.rows.empty() && v.rows.back().dispatch>=0; });
        r.feed(rate);
        CHECK(r.e.view().busy==1 && r.e.view().dropped==0);
        r.e.stop();
        CHECK(r.e.view().rows.front().result.status=="cancelled");
        CHECK(r.e.start({}).isEmpty());
        r.p.setNonRealtime(true); r.block(511);
        CHECK(!r.e.view().running && r.e.view().rows.empty());
        r.p.setNonRealtime(false); r.block(1);
        CHECK(r.e.start({}).isEmpty());
        r.p.prepareToPlay(rate,512);
        CHECK(!r.e.view().running);
    }
}

static void windows(int rate,int channels) {
    std::vector<S> prompts;
    int calls=0;
    Rig r(rate,channels,[&](const Config& c,const std::string& body,const Cancel& stop,const Sink& sink) {
        auto request=juce::JSON::parse(S::fromUTF8(body.data(),int(body.size())));
        CHECK(request["model"].toString()==model && !bool(request["store"]) && bool(request["stream"]));
        CHECK(request["reasoning"]["effort"].toString()=="low" && int(request["max_output_tokens"])==512);
        auto content=request["input"][0]["content"];
        CHECK(content.size()==2 && content[1]["type"].toString()=="input_audio");
        prompts.push_back(content[0]["text"].toString());
        auto url=content[1]["audio_url"].toString();
        CHECK(url.startsWith("data:audio/wav;base64,"));
        juce::MemoryOutputStream wav;
        CHECK(juce::Base64::convertFromBase64(wav,url.substring(22)));
        juce::MemoryInputStream in(wav.getData(),wav.getDataSize(),false);
        auto bytes=rate*15*channels*2;
        CHECK(in.readInt()==0x46464952 && in.readInt()==bytes+36 && in.readInt()==0x45564157);
        CHECK(in.readInt()==0x20746d66 && in.readInt()==16 && in.readShort()==1);
        CHECK(in.readShort()==channels && in.readInt()==rate && in.readInt()==rate*channels*2);
        CHECK(in.readShort()==channels*2 && in.readShort()==16);
        CHECK(in.readInt()==0x61746164 && in.readInt()==bytes);
        for (int i=0;i<15*rate;++i)
            for (int ch=0;ch<channels;++ch) CHECK(in.readShort()==sample(calls*10*rate+i,ch));
        CHECK(in.isExhausted());
        ++calls;
        return astra::send(c,body,stop,sink);
    });
    CHECK(r.e.start({10,15}).isEmpty());
    r.feed(rate*15-1);
    CHECK(r.e.view().rows.empty());
    for (int k=0;k<3;++k) {
        r.feed(k==0?502:10*rate-(k==2?501:0));
        auto v=r.done(k+1);
        auto t=v.rows.back();
        CHECK(t.start==10*k && t.end==10*k+15 && t.result.status=="complete");
        CHECK(t.first>=0 && t.age>=t.first && t.complete>=t.first && t.bytes>0);
        CHECK(v.dropped==0 && calls==k+1 && std::abs(v.usd-0.016*calls)<1e-8);
        if (k) CHECK(prompts.back().contains("5.000000 s") && prompts.back().contains("Simulated observation"));
    }
    CHECK(r.index==rate*35);
}

static void spacing() {
    for (int w : {5,3}) {
        Rig r(44100,1);
        CHECK(r.e.start({0,w}).isNotEmpty());
        CHECK(r.e.start({5,w,false}).isEmpty());
        r.feed(44100*w); r.done(1);
        r.feed(44100*5);
        auto v=r.done(2);
        CHECK(v.rows.back().start-v.rows.front().end==5-w);
    }
}
static void pressure() {
    std::atomic<bool> release=false;
    std::atomic<int> calls=0;
    Rig r(48000,2,[&](auto& c,auto& body,auto& cancel,auto& sink){
        ++calls;
        while (!release && !cancel()) std::this_thread::sleep_for(1ms);
        return astra::send(c,body,cancel,sink);
    });
    CHECK(r.e.start({10,15}).isEmpty());
    r.feed(15*48000);
    waitFor([&]{ return calls==1; });
    r.feed(13*48000);
    CHECK(r.e.view().rows.back().result.status=="skipped_busy" && calls==1);
    release=true;
    r.done(2);
    r.feed(7*48000);
    auto v=r.done(3);
    CHECK(calls==2 && v.busy==1 && v.rows.back().start==20 && v.rows.back().end==35);
    r.e.stop();
    CHECK(r.e.start({1,3}).isEmpty());
    r.block(48000*3); r.drained();
    CHECK(r.e.view().dropped==48000 && r.e.view().fill==0 && r.e.view().missed==1);
    r.feed(3*48000-1);
    CHECK(r.e.view().missed==3 && calls==2);
    r.feed(1); v=r.done(4);
    CHECK(v.rows.back().start==3 && v.rows.back().end==6 && calls==3);
}

static void responses() {
    auto parse=[](std::string data,Http http=Http{200}){
        Stream s([](S){});
        for (char byte : data) s.feed({&byte,1});
        return s.finish(http);
    };
    std::string delta="data: {\"type\":\"response.output_text.delta\",\"delta\":\"Hi\"}\r\n\r\n";
    std::string terminal=R"(data: {"type":"response.completed","response":{"status":"completed","output":[{"type":"message","content":[{"type":"output_text","text":"Hi"}]}]}})";
    auto result=parse(delta+terminal+"\n\n");
    CHECK(result.text=="Hi" && result.success() && result.usage.estimate()<0);
    CHECK(parse(delta).status=="interrupted");
    CHECK(parse("data: {\"type\":\"response.incomplete\"}\n\n").status=="incomplete");
    CHECK(parse("data: {\"type\":\"response.failed\"}\n\n").status=="request failed");
    CHECK(parse("data: {\"type\":\"response.completed\",\"response\":{\"status\":\"completed\",\"output\":[]}}\n\n").status=="no text");
    CHECK(parse("",{429,{},7}).cooldown==7 && parse("",{429}).cooldown==30);
    CHECK(parse("",{429,"insufficient_quota"}).fatal && !parse("",{503}).fatal);
    CHECK(parse("",{400}).fatal && parse("",{404}).fatal);
    for (auto mock : {Mock::quiet,Mock::timeout,Mock::unauthorized,Mock::limited,Mock::broken}) {
        Rig r(44100,1);
        Config c{1,1}; c.mock=mock;
        CHECK(r.e.start(c).isEmpty());
        r.feed(44100);
        auto v=r.done(1);
        auto status=v.rows.back().result.status;
        if (mock==Mock::quiet) CHECK(status=="quiet");
        if (mock==Mock::timeout) CHECK(status=="timeout" && v.running);
        if (mock==Mock::unauthorized) CHECK(!v.running && v.partial);
        if (mock==Mock::broken) CHECK(status=="malformed");
        if (mock==Mock::limited) {
            r.feed(44100); CHECK(r.done(2).rows.back().result.status=="skipped_cooldown");
        }
    }
    Usage u{1000,0,0,200,80};
    CHECK(u.estimate()==0.016);
    u.cached=100; u.written=200;
    CHECK(std::abs(u.estimate()-0.01564)<1e-10);
    CHECK(Usage{}.estimate()<0);
}

static void context() {
    for (bool enabled : {true,false}) {
        int call=0;
        Rig r(44100,1,[&](auto&,const std::string& body,auto&,auto& sink){
            auto json=juce::JSON::parse(S(body));
            auto prompt=json["input"][0]["content"][0]["text"].toString();
            CHECK(!prompt.contains("[QUIET]"));
            CHECK(prompt.contains("Earlier observation")== (enabled && call>0));
            if (enabled && call==5) {
                CHECK(!prompt.contains("obs0") && prompt.contains("obs1") && prompt.contains("obs4"));
                CHECK(!prompt.contains("EXCESS"));
            }
            auto value=call==2 ? std::string("[QUIET]") : "obs"+std::to_string(call)+std::string(496,'a')+"EXCESS";
            ++call;
            sink("data: {\"type\":\"response.completed\",\"response\":{\"status\":\"completed\",\"output\":[{\"type\":\"message\",\"content\":[{\"type\":\"output_text\",\"text\":\""+value+"\"}]}]}}\n\n");
            return Http{200};
        });
        CHECK(r.e.start({1,1,enabled}).isEmpty());
        for (int i=1;i<=6;++i) {
            r.feed(44100);
            auto v=r.done(i);
            CHECK(v.rows.back().result.success() && v.partial && v.usd==0);
        }
    }
}
#if JUCE_WINDOWS
static void editorViews() {
    int calls=0;
    Rig r(44100,2,[&](auto&,auto&,auto&,auto& sink) {
        const char* comments[]={"The melody comes back so tentatively, almost as if you're remembering it.",
            "Those big chords sound almost pleading, especially the second time around.",
            "I thought those chords were going to carry you into something quite grand, and then the whole thing just melted away. There's such a lonely sweetness to those last few notes.",
            "[QUIET]"};
        std::string text=comments[calls++];
        sink("data: {\"type\":\"response.completed\",\"response\":{\"status\":\"completed\",\"output\":[{\"type\":\"message\",\"content\":[{\"type\":\"output_text\",\"text\":\""+text+"\"}]}]}}\n\n");
        return Http{200};
    });
    std::unique_ptr<juce::AudioProcessorEditor> editor(r.p.createEditor());
    auto click=[&](const char* id) {
        auto* b=dynamic_cast<juce::TextButton*>(editor->findChildWithID(id));
        CHECK(b && b->isVisible() && b->isEnabled());
        b->onClick();
    };
    auto field=[&](const char* id) {
        auto* t=dynamic_cast<juce::TextEditor*>(editor->findChildWithID(id));
        CHECK(t);
        return t;
    };
    auto snapshot=[&](const char* name) {
        if (!juce::SystemStats::getEnvironmentVariable("ASTRA_TEST_SNAPSHOTS",{}).isEmpty()) {
            auto image=editor->createComponentSnapshot(editor->getLocalBounds());
            juce::MemoryOutputStream stream;
            CHECK(juce::PNGImageFormat().writeImageToStream(image,stream));
            CHECK(juce::File::getCurrentWorkingDirectory().getChildFile(S(name)+".png")
                .replaceWithData(stream.getData(),stream.getDataSize()));
        }
    };
    CHECK(field("latest")->isVisible() && !field("console")->isVisible());
    snapshot("initial");
    click("companion");
    auto* pairing=editor->findChildWithID("pairing");
    CHECK(pairing && pairing->isVisible());
    auto* network=dynamic_cast<juce::ComboBox*>(pairing->findChildWithID("network"));
    auto* share=dynamic_cast<juce::TextButton*>(pairing->findChildWithID("share"));
    CHECK(network && share);
    snapshot("companion");
    network->setSelectedItemIndex(network->getNumItems()-1,juce::sendNotificationSync);
    CHECK(network->getText()=="127.0.0.1");
    share->onClick();
    CHECK(!network->isEnabled() && !r.e.view().running);
    snapshot("pairing");
    click("feedback");
    CHECK(!pairing->isVisible());
    click("companion");
    CHECK(!network->isEnabled());
    share->onClick();
    CHECK(network->isEnabled());
    click("feedback");
    auto* midi=dynamic_cast<juce::ToggleButton*>(editor->findChildWithID("midi"));
    CHECK(midi && midi->getToggleState());
    CHECK(field("prompt")->getText()==attentive);
    click("settings");
    CHECK(field("prompt")->isVisible() && !field("latest")->isVisible());
    juce::TooltipWindow* tips=nullptr;
    for (auto* child : editor->getChildren())
        if (auto* window=dynamic_cast<juce::TooltipWindow*>(child)) tips=window;
    CHECK(tips && !tips->isVisible());
    auto checkTip=[&](const char* id,const char* detail) {
        auto* toggle=dynamic_cast<juce::ToggleButton*>(editor->findChildWithID(id));
        CHECK(toggle && toggle->isVisible() && toggle->getTooltip().contains(detail));
        tips->displayTip(toggle->localPointToGlobal(toggle->getLocalBounds().getCentre()),toggle->getTooltip());
        CHECK(tips->isVisible() && editor->getLocalBounds().contains(tips->getBounds()));
        snapshot(id);
        tips->hideTip();
    };
    checkTip("midi","routed MIDI track");
    CHECK(dynamic_cast<juce::ToggleButton*>(editor->findChildWithID("analysis"))->getToggleState());
    checkTip("analysis","Requires Use MIDI");
    checkTip("memory","Requires Use MIDI");
    auto* memory=dynamic_cast<juce::ToggleButton*>(editor->findChildWithID("memory"));
    CHECK(memory->getToggleState() && memory->isEnabled());
    midi->setToggleState(false,juce::sendNotificationSync);
    CHECK(!memory->isEnabled());
    auto* preset=dynamic_cast<juce::ComboBox*>(editor->findChildWithID("preset"));
    CHECK(preset);
    preset->setSelectedId(1,juce::sendNotificationSync);
    CHECK(memory->isEnabled() && midi->getToggleState());
    snapshot("settings");
    preset->setSelectedId(5,juce::sendNotificationSync);
    CHECK(memory->getToggleState() && field("prompt")->getText()==musicalPresence);
    snapshot("presence");
    juce::MemoryBlock presenceState;
    r.p.getStateInformation(presenceState);
    Processor recalled;
    recalled.setStateInformation(presenceState.getData(),int(presenceState.getSize()));
    unsigned version;
    auto prefs=recalled.readSettings(version);
    CHECK(prefs.preset==5 && prefs.config.schedule==Schedule::presence && prefs.config.sessionMemory);
    CHECK(prefs.config.interval==5 && prefs.config.window==10 && prefs.config.prompt==musicalPresence);
    preset->setSelectedId(1,juce::sendNotificationSync);
    CHECK(memory->getToggleState() && field("prompt")->getText()==attentive);
    memory->setToggleState(true,juce::sendNotificationSync);
    click("start");
    CHECK(field("latest")->isVisible());
    CHECK(r.e.view().config.useMidi && r.e.view().config.continuous && !midi->isEnabled());
    CHECK(r.e.view().config.sessionMemory && !memory->isEnabled());
    for (int i=1;i<=4;++i) {
        for (int pitch : {62,66,69}) r.midi.addEvent(juce::MidiMessage::noteOn(1,pitch,juce::uint8(90)),0);
        r.feed(44100*(i==1 ? 12 : 5));
        r.done(i);
    }
    click("debug");
    CHECK(!field("latest")->isVisible() && field("console")->isVisible());
    CHECK(field("console")->getText().contains("[QUIET]"));
    CHECK(field("console")->getText().contains("D major"));
    snapshot("debug");
    auto* inspect=dynamic_cast<juce::ComboBox*>(editor->findChildWithID("inspect"));
    CHECK(inspect && inspect->getNumItems()==5);
    inspect->setSelectedId(2,juce::sendNotificationSync);
    CHECK(field("console")->getText().contains("D4:90"));
    CHECK(!field("console")->getText().contains("[QUIET]"));
    click("feedback");
    CHECK(r.e.view().running && !field("console")->isVisible());
    CHECK(field("latest")->getText().contains("lonely sweetness"));
    auto history=field("earlier")->getText();
    CHECK(history.indexOf("pleading")>=0 && history.indexOf("pleading")<history.indexOf("tentatively"));
    CHECK(!history.contains("HTTP") && !history.contains("[QUIET]"));
    snapshot("feedback");
    click("stop");
    CHECK(field("latest")->getText().contains("lonely sweetness"));
    click("clear");
    CHECK(!field("latest")->getText().contains("lonely sweetness"));
    // Save the last keystroke before any timer or posted text notifications.
    auto combo=[&](const char* id) { return dynamic_cast<juce::ComboBox*>(editor->findChildWithID(id)); };
    auto slider=[&](const char* id) { return dynamic_cast<juce::Slider*>(editor->findChildWithID(id)); };
    auto toggle=[&](const char* id) { return dynamic_cast<juce::ToggleButton*>(editor->findChildWithID(id)); };
    click("settings");
    slider("interval")->setValue(9,juce::sendNotificationSync);
    slider("window")->setValue(24,juce::sendNotificationSync);
    slider("budget")->setValue(7,juce::sendNotificationSync);
    toggle("analysis")->setToggleState(true,juce::sendNotificationSync);
    combo("scenario")->setSelectedId(3,juce::sendNotificationSync);
    combo("scheduling")->setSelectedId(2,juce::sendNotificationSync);
    combo("mode")->setSelectedId(2,juce::sendNotificationSync);
    const auto edited=S::fromUTF8("Custom\nB\xe2\x99\xad & C#");
    field("prompt")->selectAll();
    field("prompt")->insertTextAtCaret(edited);
    juce::MemoryBlock saved;
    r.p.getStateInformation(saved);
    editor.reset();
    juce::MemoryBlock closed;
    r.p.getStateInformation(closed);
    CHECK(closed==saved);
    Processor restored;
    restored.setStateInformation(saved.getData(),int(saved.getSize()));
    editor.reset(restored.createEditor());
    click("settings");
    CHECK(field("prompt")->getText()==edited && combo("preset")->getSelectedId()==0);
    CHECK(slider("interval")->getValue()==9 && slider("window")->getValue()==24);
    CHECK(combo("mode")->getSelectedId()==2 && combo("scenario")->getSelectedId()==3);
    CHECK(combo("scheduling")->getSelectedId()==2 && slider("budget")->getValue()==7);
    CHECK(toggle("midi")->getToggleState() && toggle("memory")->getToggleState()
          && toggle("analysis")->getToggleState() && !restored.engine.view().running);
    char legacy=1;
    restored.setStateInformation(&legacy,1);
    click("settings");
    CHECK(combo("mode")->getSelectedId()==1 && combo("preset")->getSelectedId()==1);
    CHECK(field("prompt")->getText()==attentive && toggle("memory")->getToggleState());
    restored.setStateInformation(saved.getData(),int(saved.getSize()));
    click("settings");
    CHECK(field("prompt")->getText()==edited && !restored.engine.view().running);
    editor.reset();
}
#endif

static void projectState() {
    Processor p,other;
    Processor::Settings defaults,custom;
    unsigned revision;
    CHECK(p.readSettings(revision)==defaults);
    custom.preset=0;
    auto& c=custom.config;
    c.interval=60;
    c.window=1;
    c.live=true;
    c.schedule=Schedule::presence;
    c.budget=7;
    c.mock=Mock::broken;
    c.context=false;
    c.useMidi=false;
    c.analysis=c.sessionMemory=true;
    c.prompt=S::fromUTF8("B\xe2\x99\xad\n& <quiet> \"phrase\" ")+S::repeatedString("x",promptLimit);
    p.editSettings(custom,revision);
    juce::MemoryBlock bytes;
    p.getStateInformation(bytes);
    CHECK(bytes.getSize()==15+c.prompt.getNumBytesAsUTF8());
    CHECK(other.readSettings(revision)==defaults);
    const auto stale=revision;
    auto restore=[&](const juce::MemoryBlock& data) {
        other.setStateInformation(data.getData(),int(data.getSize()));
        CHECK(!other.engine.view().running && other.engine.view().rows.empty());
        return other.readSettings(revision);
    };
    CHECK(restore(bytes)==custom);
    auto legacy=bytes;
    auto* raw=static_cast<unsigned char*>(legacy.getData());
    raw[3]=1; raw[8]=unsigned(Schedule::parallel);
    legacy.removeSection(10,1);
    auto migrated=restore(legacy);
    CHECK(migrated.config.budget==3 && migrated.config.continuous && migrated.config.prompt==c.prompt
          && migrated.config.schedule==Schedule::fixed);
    auto invalidText=bytes;
    static_cast<char*>(invalidText.getData())[15]=char(0xff);
    CHECK(restore(invalidText)==defaults);
    CHECK(restore(bytes)==custom);
    other.editSettings(defaults,stale);
    CHECK(other.readSettings(revision)==custom);
    juce::MemoryBlock again;
    other.getStateInformation(again);
    CHECK(again==bytes);
    char old=1;
    CHECK(restore(juce::MemoryBlock(&old,1))==defaults);
    CHECK(restore({})==defaults);
    for (size_t index : {0,4,5,6,7,8,9,10}) {
        auto broken=bytes;
        static_cast<char*>(broken.getData())[index]=char(0xff);
        CHECK(restore(broken)==defaults);
    }
    bytes.setSize(bytes.getSize()-1);
    CHECK(restore(bytes)==defaults);
    c.prompt.clear();
    p.readSettings(revision);
    p.editSettings(custom,revision);
    p.getStateInformation(bytes);
    CHECK(bytes.getSize()==15 && restore(bytes)==custom);
}

static void lifecycle() {
    std::atomic<bool> returning=false;
    Rig r(48000,2,[&](auto&,auto&,auto& cancel,auto& sink){
        while (!cancel()) std::this_thread::sleep_for(1ms);
        sink("data: {\"type\":\"response.output_text.delta\",\"delta\":\"stale\"}\n\n");
        returning=true;
        return Http{401};
    });
   #if JUCE_WINDOWS
    std::unique_ptr<juce::AudioProcessorEditor> editor(r.p.createEditor());
    auto click=[&](const char* id) {
        auto* b=dynamic_cast<juce::TextButton*>(editor->findChildWithID(id));
        CHECK(b && b->isEnabled() && b->isVisible());
        b->onClick();
    };
    auto selectPreset=[&](int id) {
        auto* box=dynamic_cast<juce::ComboBox*>(editor->findChildWithID("preset"));
        CHECK(box && box->isEnabled() && box->isVisible());
        box->setSelectedId(id,juce::sendNotificationSync);
    };
    selectPreset(4);
    click("settings");
    auto* prompt=dynamic_cast<juce::TextEditor*>(editor->findChildWithID("prompt"));
    CHECK(prompt && prompt->getText().contains("density") && prompt->getText().endsWith("[QUIET]."));
    prompt->selectAll();
    prompt->insertTextAtCaret(S::repeatedString("x",promptLimit)+"\nend");
    click("settings");
    CHECK(prompt->getText().endsWith("end") && !editor->findChildWithID("start")->isEnabled());
    selectPreset(2);
    CHECK(!r.e.view().running);
    click("start");
    auto preset=r.e.view();
    CHECK(preset.running && !preset.config.live && preset.config.context);
    CHECK(preset.config.window==60 && preset.config.interval==30);
    CHECK(preset.config.prompt.contains("musically sophisticated friend"));
    CHECK(!editor->findChildWithID("preset")->isEnabled());
    editor.reset();
    editor.reset(r.p.createEditor());
    auto* box=dynamic_cast<juce::ComboBox*>(editor->findChildWithID("preset"));
    CHECK(box && box->getSelectedId()==2 && !r.e.view().running);
    selectPreset(3);
    selectPreset(1);
    click("start");
    auto baseline=r.e.view().config;
    CHECK(baseline.useMidi && baseline.context && !baseline.live && baseline.prompt==attentive);
    CHECK(baseline.window==12 && baseline.interval==5);
    click("stop");
    selectPreset(3);
    click("start");
    auto restored=r.e.view().config;
    CHECK(restored.window==15 && restored.interval==10 && restored.prompt==instructions);
    r.e.stop();
    Config live; live.live=true;
    if (juce::SystemStats::getEnvironmentVariable("OPENAI_API_KEY",{}).isEmpty())
        CHECK(r.e.start(live).contains("OPENAI_API_KEY"));
   #endif
    CHECK(!r.e.view().running);
    CHECK(r.e.start({1,1}).isEmpty());
    r.block(96000);
    waitFor([&]{ auto v=r.e.view(); return v.rows.size()==2 && v.rows.back().dispatch>=0; });
    auto v=r.e.view();
    CHECK(v.rows.front().result.status=="skipped_late" && v.rows.back().start==1);
   #if JUCE_WINDOWS
    editor.reset();
    editor.reset(r.p.createEditor());
   #else
    r.e.stop();
   #endif
    CHECK(!r.e.view().running && r.e.view().partial);
    CHECK(r.e.start({}).isEmpty());
    waitFor([&]{ return returning.load(); });
    r.feed(48000);
    v=r.e.view();
    CHECK(v.running && v.rows.empty() && !v.partial && v.elapsed==1);
    juce::MemoryBlock bytes;
    r.p.getStateInformation(bytes);
    CHECK(bytes.getSize()>1 && r.e.view().running);
    r.p.setStateInformation(bytes.getData(),int(bytes.getSize()));
    CHECK(!r.e.view().running && r.e.view().rows.empty());
}

static void repeatedChords() {
    // Synthetic reconstruction: match the reported pitch counts, first 12
    // chords and A-to-octave ending. Middle voicings/timing aren't in the log.
    MidiWindow w;
    uint64_t frame=0;
    auto group=[&](std::initializer_list<int> notes) {
        for (int n : notes) w.events.push_back({frame,0x91,uint8_t(n),80});
        frame+=18000;
    };
    auto progression=[&](std::string sequence) {
        for (char c : sequence) {
            if (c=='D') group({62,66,69});
            if (c=='G') group({67,71,74});
            if (c=='A') group({69,73,76});
        }
    };
    progression("DGAGDDGGAAGD");
    for (int i=0;i<10;++i) progression("DG");
    group({81});
    progression("AAAAAAAAAGGGAAGGGGGAA");
    group({74,86});
    for (int i=0;i<15;++i) group({86});
    group({88}); group({88});
    auto report=analyseMidi(w,48000);
    CHECK(report.attacks==179);
    CHECK(report.evidence.contains("C#x16 Dx54 Ex18 F#x14 Gx23 Ax31 Bx23"));
    CHECK(report.summary.contains("Key estimate: D major"));
    for (int shift=1;shift<12;++shift) {
        for (auto& e : w.events) ++e.key;
        auto tonic=pitchName(62+shift).dropLastCharacters(1);
        CHECK(analyseMidi(w,48000).summary.contains("Key estimate: "+tonic+" major"));
    }
    // Actual G major includes C natural and a D-to-G resolution.
    w.events.clear(); frame=0;
    progression("G"); group({60,64,67}); progression("DG");
    CHECK(analyseMidi(w,48000).summary.contains("Key estimate: G major"));
}

static void musicalEvidence() {
    MidiWindow notes;
    auto add=[&](uint64_t t,std::initializer_list<int> pitches) {
        for (int pitch : pitches) notes.events.push_back({t,0x90,uint8_t(pitch),80});
    };
    add(0,{62,66,69});
    auto d=analyseMidi(notes,48000);
    CHECK(d.attacks==3 && d.evidence.contains("D major") && d.summary.contains("uncertain"));
    add(12000,{55,59,62}); add(24000,{57,61,64}); add(36000,{62,66,69});
    d=analyseMidi(notes,48000);
    CHECK(d.summary.contains("Key estimate: D major") && !d.evidence.contains("F minor"));
    CHECK(d.evidence.contains("F#4:80") && d.evidence.contains("C#4:80"));
    notes.events.clear();
    for (int pitch : {50,57,62,66,67,71,74,76,73,69,62}) add(notes.events.size()*6000,{pitch});
    CHECK(analyseMidi(notes,48000).summary.contains("Key estimate: D major"));
    notes.events.clear();
    add(0,{53,56,60}); add(12000,{58,61,65}); add(24000,{60,64,67}); add(36000,{53,56,60});
    CHECK(analyseMidi(notes,48000).summary.contains("Key estimate: F minor"));
    notes.events.clear();
    for (int i=0;i<20;++i) {
        if (i%3==0) add(i*4800,{48});
        if (i%2==0) add(i*4800,{72});
    }
    auto pulse=analyseMidi(notes,48000);
    CHECK(pulse.summary.contains("uncertain"));
    CHECK(pulse.evidence.contains("possible 3:2") && pulse.evidence.contains("below C4 300ms"));
    MidiHistory h;
    for (int i=0;i<150;++i) h.append({uint64_t(i),0x90,60,60});
    auto bounded=analyseMidi(h.snapshot(0),44100);
    CHECK(bounded.attacks==150 && bounded.evidence.contains("Last 96 events only"));
    for (int i=150;i<33000;++i) h.append({uint64_t(i),0x90,60,60});
    CHECK(analyseMidi(h.snapshot(0),44100).evidence.isEmpty());
}

static void midiWindows() {
    using M=juce::MidiMessage;
    std::vector<S> prompts, instructionsSent;
    Rig r(48000,2,[&](const Config& c,const std::string& body,const Cancel& cancel,const Sink& sink){
        auto json=juce::JSON::parse(S(body));
        prompts.push_back(json["input"][0]["content"][0]["text"].toString());
        instructionsSent.push_back(json["instructions"].toString());
        return astra::send(c,body,cancel,sink);
    });
    CHECK(r.p.acceptsMidi() && !r.p.producesMidi());
    auto note=[&](int n,int frame){ r.midi.addEvent(M::noteOn(1,n,juce::uint8(92)),frame); };
    auto pedal=[&](int value,int frame){ r.midi.addEvent(M::controllerEvent(1,64,value),frame); };
    note(80,0); r.block(16);
    CHECK(r.e.view().lastPitch==80 && r.midi.isEmpty());
    Config c{1,2}; c.useMidi=true;
    CHECK(r.e.start(c).isEmpty());
    note(62,0); note(66,0); note(69,0); pedal(100,48);
    r.midi.addEvent(M::noteOff(1,62),96);
    r.midi.addEvent(M::noteOn(1,66,juce::uint8(0)),144);
    r.midi.addEvent(M::controllerEvent(1,1,32),200);
    r.block(512); r.feed(48000-512);
    note(71,0); r.block(256); r.feed(48000-304);
    note(73,0); note(76,48); pedal(0,96); r.block(128);
    auto a=r.done(1);
    CHECK(a.midiAttacks==6 && !a.midiOverflow);
    CHECK(a.rows[0].midiSummary.contains("5 attacks"));
    CHECK(prompts[0].contains("0/D4:92") && prompts[0].contains("1/CC64=100"));
    CHECK(prompts[0].contains("2/-D4") && prompts[0].contains("3/-F#4"));
    CHECK(prompts[0].contains("1999/C#5:92") && !prompts[0].contains("E5:92"));
    CHECK(!prompts[0].contains("CC1=") && !prompts[0].contains("Ab5:92"));
    CHECK(instructionsSent[0].contains("Never infer a key"));
    r.feed(48000-80); auto b=r.done(2);
    CHECK(b.rows.back().midiSummary.contains("3 attacks"));
    CHECK(prompts[1].contains("sustained D4:92") && prompts[1].contains("sustained F#4:92"));
    CHECK(prompts[1].contains("0/B4:92") && prompts[1].contains("1000/E5:92"));
    CHECK(prompts[1].contains("1001/CC64=0") && !prompts[1].contains("0/D4:92"));
    r.feed(48000); r.done(3);
    CHECK(prompts[2].contains("sustained D4") && prompts[2].contains("0/E5:92"));
    CHECK(prompts[2].contains("1/CC64=0"));
    r.feed(48000); r.done(4);
    CHECK(!prompts[3].contains("sustained D4") && prompts[3].contains("E5:92"));
    note(99,0); r.block(64,true);
    r.feed(48000); r.done(5);
    CHECK(!prompts[4].contains("Eb7:92"));
    r.feed(48000); r.done(6);
    r.feed(48000); r.done(7);
    CHECK(!prompts[6].contains("E5:92"));
    r.e.stop();
    CHECK(r.e.start(c).isEmpty());
    r.feed(96000); auto silent=r.done(1);
    CHECK(silent.lastMidiEvidence.isEmpty() && silent.rows[0].midiSummary.contains("audio only"));
    CHECK(instructionsSent.back().contains("No reliable MIDI"));
    r.e.stop();
    CHECK(r.e.start({1,1,true,false,instructions,Mock::success,false}).isEmpty());
    note(76,0); r.feed(48000); auto off=r.done(1);
    CHECK(off.midiAttacks==0 && !prompts.back().contains("MIDI") && instructionsSent.back()==instructions);
    r.e.stop();
    CHECK(r.e.start(c).isEmpty());
    for (int i=0;i<8200;++i) note(60,0);
    r.block(16); r.feed(96000-16);
    auto overflow=r.done(1);
    CHECK(overflow.midiOverflow && overflow.lastMidiEvidence.isEmpty() && overflow.dropped==0);
}

static void encodingEdges() {
    Config config;
    config.useMidi=false;
    config.prompt="Quoting \"data:audio/wav;base64,\"\n"+S::charToString(0x266f);
    Clip clip{config,48000,1,0,12,0,{{0,1,config.prompt}},{}};
    clip.samples={-1.2f,-1.f,-0.5f/32768,0.5f/32768,1.f,2.f,
                  std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()};
    for (int i=0;i<3;++i) {
        auto json=juce::JSON::parse(S(encode(clip)));
        CHECK(json["instructions"].toString()==config.prompt);
        auto content=json["input"][0]["content"];
        CHECK(content[0]["text"].toString().contains(config.prompt));
        auto url=content[1]["audio_url"].toString();
        CHECK(url.startsWith("data:audio/wav;base64,"));
        juce::MemoryOutputStream wav;
        CHECK(juce::Base64::convertFromBase64(wav,url.substring(22)));
        CHECK(wav.getDataSize()==44+2*clip.samples.size());
        juce::MemoryInputStream in(wav.getData(),wav.getDataSize(),false);
        in.setPosition(44);
        for (int expected : {-32768,-32768,-1,1,32767,32767,0,0}) CHECK(in.readShort()==expected);
        clip.samples.push_back(0);
    }
}

static void benchmark() {
    // No device, host, key or network. Same interleaved input for each run.
    Config config;
    Clip clip{config,44100,2,5,17,7,{{0,12,"A gentle lift."}},{}};
    for (int i=0;i<clip.rate*config.window;++i)
        for (int ch=0;ch<2;++ch) clip.samples.push_back(sample(i,ch)/32768.f);
    MidiWindow midi;
    for (unsigned i=0;i<96;++i) midi.events.push_back({i*5512,0x90,uint8_t(60+i%12),80});
    clip.midiEvidence=analyseMidi(midi,clip.rate).evidence;
    auto reference=encode(clip);
    std::vector<double> times;
    for (int i=0;i<11;++i) {
        auto begin=Clock::now();
        auto body=encode(clip);
        times.push_back(1000*seconds(begin,Clock::now()));
        CHECK(body==reference);
    }
    std::sort(times.begin(),times.end());
    std::cout<<"12 s stereo 44100 Hz, "<<reference.size()<<" bytes, hash "
             <<S(reference).hashCode64()
             <<", median of 11 encodes "<<times[5]<<" ms\n";
}

static void endingAndPrompts() {
    S captured;
    Rig r(8000,1,[&](auto& c,auto& body,auto& cancel,auto& sink){
        captured=S(body);
        auto h=astra::send(c,body,cancel,sink);
        h.times.uploaded=Clock::now();
        return h;
    });
    Config c;
    c.prompt=S::repeatedString("x",promptLimit-8)+"\n[QUIET]";
    CHECK(c.prompt.length()==promptLimit);
    c.prompt+="!";
    CHECK(r.e.start(c).isNotEmpty());
    c.prompt=c.prompt.dropLastCharacters(1);
    CHECK(r.e.start(c).isEmpty());
    r.feed(4000);
    r.e.finish(); r.e.finish();
    waitFor([&]{ return !r.e.view().running; });
    auto v=r.done(1);
    auto& t=v.rows.front();
    CHECK(t.ending && t.start==0 && t.end==0.5 && t.network.uploaded>=t.dispatched);
    auto json=juce::JSON::parse(captured);
    CHECK(json["instructions"].toString().startsWith(c.prompt));
    CHECK(json["input"][0]["content"][0]["text"].toString().contains("player has finished"));
    CHECK(r.e.start({1,1}).isEmpty());
    r.feed(8000); r.done(1);
    r.e.finish();
    waitFor([&]{ return !r.e.view().running; });
    CHECK(!r.done(1).rows[0].ending);
    CHECK(r.e.start({1,1}).isEmpty());
    r.e.finish();
    waitFor([&]{ return !r.e.view().running; });
    CHECK(r.e.view().rows.empty());
    Rig slow(8000,1);
    c.mock=Mock::slow;
    CHECK(slow.e.start(c).isEmpty());
    slow.feed(8000);
    slow.e.finish();
    waitFor([&]{return slow.e.view().pending;});
    slow.e.stop();
    CHECK(!slow.e.view().running && slow.e.view().rows.back().result.status=="cancelled");
}

static void timingModes() {
    for (auto mode : {Schedule::fixed,Schedule::fresh,Schedule::parallel}) {
        std::atomic<int> calls=0;
        std::atomic<bool> release=false;
        Rig r(8000,1,[&](auto& c,auto& body,auto& cancel,auto& sink){
            int index=++calls;
            if (index==1) while (!release && !cancel()) std::this_thread::sleep_for(1ms);
            if (index==3 && mode==Schedule::parallel) {
                auto prompt=juce::JSON::parse(S(body))["input"][0]["content"][0]["text"].toString();
                CHECK(prompt.indexOf("[0.000000")>=0 && prompt.indexOf("[0.000000")<prompt.indexOf("[1.000000"));
            }
            return astra::send(c,body,cancel,sink);
        });
        Config c{1,1}; c.schedule=mode;
        CHECK(r.e.start(c).isEmpty());
        r.feed(8000); waitFor([&]{return calls==1;});
        r.feed(8000);
        if (mode==Schedule::parallel) {
            waitFor([&]{return r.e.view().rows.back().result.success();});
            CHECK(r.e.view().pending && calls==2);
        } else CHECK(r.e.view().busy==1);
        if (mode==Schedule::fixed) {
            r.e.finish();
            CHECK(r.e.view().finishing);
        }
        release=true;
        if (mode==Schedule::fixed) {
            waitFor([&]{return !r.e.view().running;});
            CHECK(r.done(3).rows.back().ending && calls==2);
        } else {
            r.done(2);
            // A fresh request can use the first callback after release. Publish
            // all 800 frames together so the expected boundary is deterministic.
            if (mode==Schedule::fresh) { r.block(800); r.drained(); }
            else r.feed(8000);
            auto v=r.done(3);
            CHECK(v.rows.back().result.success());
            CHECK(v.rows.back().end==(mode==Schedule::fresh ? 2.1 : 3.0));
            CHECK(calls==(mode==Schedule::fresh ? 2 : 3));
        }
    }
    Rig r(8000,1);
    Config c{3,1}; c.schedule=Schedule::phrase;
    CHECK(r.e.start(c).isEmpty());
    r.feed(8000); r.done(1);
    r.feed(12000);
    std::vector<float> silence(4000);
    const float* input=silence.data();
    r.e.process(&input,4000,false,false);
    CHECK(r.done(2).rows.back().end==3);
    r.e.process(&input,4000,false,false); r.drained();
    CHECK(r.e.view().rows.size()==2);
}

static void performance() {
    MidiWindow w;
    for (int n : {57,61,64,67,70,75,79}) w.events.push_back({0,0x90,uint8_t(n),90});
    CHECK(analyseMidi(w,1000).evidence.contains("A major below Eb major"));
    for (auto& e:w.events) if (e.key>=67) e.frame=250;
    CHECK(!analyseMidi(w,1000).evidence.contains("simultaneous"));
    w={};
    for (unsigned i=0;i<6000;i+=250) {
        if (i%500==0) w.events.push_back({i,0x90,48,90});
        if (i>=3000) w.events.push_back({i,0x90,72,90});
    }
    auto text=describeTexture(w,1000,6000);
    CHECK(text.contains("2.0 attacks/s") && text.contains("6.0 attacks/s"));
    CHECK(text.indexOf("bass pulse 500ms")!=text.lastIndexOf("bass pulse 500ms"));
    TonalMemory m;
    auto span=[&](unsigned first,int n) {
        unsigned t=first;
        for (auto offset:{0,5,7,0}) {
            for (auto i:{0,4,7}) m.add({t,0x90,uint8_t(n+offset+i),80},1000);
            t+=1200;
        }
        return m.describe(first+6000,1000);
    };
    CHECK(span(0,60).isEmpty() && m.describe(7000,1000).isEmpty());
    CHECK(span(6000,60).contains("C major"));
    CHECK(span(12000,56).contains("C major"));
    CHECK(span(18000,58).contains("C major"));
    CHECK(span(24000,58).contains("Bb major"));
    CHECK(m.describe(30000,1000).contains("Bb Eb"));
    CHECK(m.describe(30000,1000,true).contains("C major / Bb major"));
    CHECK(m.describe(72000,1000).isEmpty());
    w.events={{0,0xb0,64,127},{100,0x90,60,70},{200,0x80,60,0},{300,0x90,64,60},
              {400,0x80,64,0},{750,0xb0,64,0}};
    text=describeTexture(w,1000,1000);
    CHECK(text.contains("incl pedal 2") && text.contains("key hold 100ms"));
    Rig r(8000,1);
    Config c{1,1}; c.analysis=true;
    CHECK(r.e.start(c).isEmpty());
    r.midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(90)),0);
    r.feed(8000); r.done(1);
    r.feed(8000);
    auto history=r.done(2);
    CHECK(history.rows.front().evidence.contains("First half then second"));
    CHECK(history.rows.front().evidence!=history.rows.back().evidence);
    r.e.stop(); r.e.clear();
    CHECK(r.e.view().rows.empty());
}

static void sessionMemory() {
    SessionMemory m;
    auto note=[&](int ms,int key,int velocity=90) {
        m.add({uint64_t(ms),0x90,uint8_t(key),uint8_t(velocity)},1000);
    };
    // Synthetic melody, revoiced over new accompaniment in another register.
    auto phrase=[&](int start,int shift,bool altered=false) {
        int pitches[]={72,76,79,77,81,74,76};
        int times[]={0,400,650,1000,1600,2000,2400};
        for (int i=0;i<7;++i) {
            int t=start+(altered ? 400*i : shift ? times[i]*12/10+i%2*22 : times[i]);
            note(t,shift ? 43+i : 36,62);
            note(t+12,pitches[i]+shift,103);
            if (shift) note(t+140,51+i,55);
        }
    };
    phrase(0,0);
    CHECK(!m.describe(0,3000,1000).contains("phrase return"));
    CHECK(!m.describe(0,5000,1000).contains("phrase return"));
    for (int t=4000;t<74000;t+=250) {
        note(t,36+t%5,60);
        note(t+15,60+(t/250)%8,68);
    }
    phrase(75000,19);
    CHECK(m.recent(80000,1000).kind==Moment::theme);
    auto text=m.describe(68000,80000,1000);
    CHECK(text.contains("phrase return") && text.contains("19 semitones") && text.contains("75.0s earlier"));
    CHECK(!text.contains("G major") && !m.describe(73000,85000,1000).contains("phrase return"));
    m={};
    phrase(0,0);
    phrase(75000,7);
    CHECK(m.describe(68000,80000,1000).contains("7 semitones"));
    m={};
    phrase(0,0);
    phrase(75000,7,true);
    CHECK(!m.describe(68000,80000,1000).contains("phrase return"));
    m={};
    phrase(0,0);
    m.add({5000,0,0,0},1000);
    phrase(75000,7);
    CHECK(!m.describe(68000,80000,1000).contains("phrase return"));
    m={};
    for (int t=0;t<60000;t+=3000) phrase(t,0);
    CHECK(!m.describe(48000,60000,1000).contains("phrase return"));
    m={};
    for (int t : {0,75000})
        for (int i=0;i<8;++i) note(t+300*i,60+i);
    CHECK(!m.describe(68000,80000,1000).contains("phrase return"));

    // Broken triads with intervening passing tones, no cadence required.
    m={};
    int opening[][2]={{8835,49},{8841,104},{8980,44},{8980,85},{9108,80},{9253,103},{9253,37},
        {9375,85},{9468,44},{9526,79},{9660,101},{9671,49},{9764,80},{9880,53},{9903,77},
        {10043,99},{10054,56},{10182,80},{10252,53},{10310,73},{10461,97},{10484,49},
        {10600,80},{10664,37},{10704,73},{10873,96},{10890,40},{11018,76},{11093,48},
        {11140,72},{11267,95},{11285,52},{11366,76},{11476,55},{11517,71},{11656,96},
        {11674,60},{11767,76},{11848,55},{11894,72}};
    for (auto& pair : opening) note(pair[0],pair[1]);
    CHECK(m.recent(12000,1000).kind==Moment::harmony);
    text=m.describe(0,12000,1000);
    CHECK(text.contains("C# major to C major") && text.contains("unconfirmed"));
    m={};
    for (int t=0;t<30000;t+=250) note(t,55+t%7,42+t/500);
    CHECK(m.describe(18000,30000,1000).contains("Last 30s"));
    m={};
    for (int t=0;t<5700;t+=200) note(t,60,45+t/100);
    for (int key : {36,96,52,88,84,91,43}) note(6000,key,115);
    text=m.describe(0,6300,1000);
    CHECK(text.contains("Broad accent") && text.contains("Last 6s"));
    CHECK(!m.describe(0,6800,1000).contains("Broad accent"));
    CHECK(m.describe(48000,60000,1000).isEmpty());

    // Verify the actual request and Debug snapshot, independent of Musical detail.
    S sent;
    Rig r(8000,1,[&](const Config& c,const std::string& body,const Cancel& cancel,const Sink& sink) {
        sent=S(body);
        return astra::send(c,body,cancel,sink);
    });
    Config c{1,1};
    CHECK(!c.sessionMemory);
    for (int mode : {0,1,2}) {
        c.useMidi=mode!=2;
        c.sessionMemory=mode!=0;
        CHECK(r.e.start(c).isEmpty());
        auto put=[&](int key) { r.midi.addEvent(juce::MidiMessage::noteOn(1,key,juce::uint8(105)),0); };
        put(60); r.feed(4000);
        for (int key : {36,60,64,67}) put(key);
        r.feed(4000);
        auto v=r.done(1);
        CHECK(v.rows.front().evidence.contains("Broad accent")==(mode==1));
        CHECK(sent.contains("Broad accent")==(mode==1));
        CHECK(sent.contains("larger arc")==(mode==1));
        r.e.stop();
    }
}

static void musicalEvents() {
    Presence detector;
    auto bin=[&](int start,float level,int notes=0,int velocity=80) {
        for (int i=0;i<notes;++i) detector.attack(velocity);
        for (int i=1;i<=250;++i) detector.sample(level,level,start+i,1000);
        return detector.current(start+250,1000);
    };
    CHECK(bin(0,0.1f,2).kind==Moment::none);
    CHECK(bin(250,0.1f,2).kind==Moment::none);
    CHECK(bin(500,0.4f,2).kind==Moment::swell);
    CHECK(detector.current(3001,1000).kind==Moment::none);
    detector={};
    bin(0,0.1f,1); bin(250,0.1f,1);
    CHECK(bin(500,0.1f,6).kind==Moment::texture);
    detector.suggest({Moment::theme,610});
    detector.suggest({Moment::harmony,650});
    CHECK(detector.current(750,1000).kind==Moment::theme);
    detector.submitted(750);
    detector.suggest({Moment::theme,610});
    CHECK(detector.current(1000,1000).kind==Moment::none);

    // A pause at 11 seconds borrows the 15-second slot. The original grid
    // resumes at 20 seconds, including when the first reply is still pending.
    for (bool hold : {false,true}) {
        std::atomic<bool> release=false;
        std::atomic<int> calls=0;
        S second;
        Rig r(8000,1,[&](auto& config,auto& body,auto& cancel,auto& sink){
            int index=++calls;
            if (index==1 && hold) while (!release && !cancel()) std::this_thread::sleep_for(1ms);
            if (index==2) second=S(body);
            return astra::send(config,body,cancel,sink);
        });
        Config c{5,10,true,false,musicalPresence};
        c.useMidi=false;
        c.schedule=Schedule::presence;
        CHECK(r.e.start(c).isEmpty());
        r.feed(80000);
        waitFor([&]{return calls==1;});
        if (!hold) r.done(1);
        r.feed(8000);
        std::vector<float> silent(2000);
        const float* input=silent.data();
        auto silence=[&](int quarters){
            for (int i=0;i<quarters;++i) {
                r.e.process(&input,2000,false,false);
                r.drained();
            }
        };
        silence(5);
        CHECK(r.e.view().rows.size()==1);
        silence(1);
        waitFor([&]{auto v=r.e.view();return v.rows.size()==2 && v.rows.back().result.success();});
        CHECK(calls==2 && r.e.view().pending==hold);
        release=true;
        auto v=r.done(2);
        auto t=v.rows.back();
        CHECK(t.event=="sound falling away" && t.eventTime==11 && t.advanced==2.5);
        CHECK(t.start==2.5 && t.end==12.5 && t.eventToFeedback()<0);
        CHECK(second.contains("Possible recent event") && second.contains("last 2.50 s"));
        CHECK(second.contains("You commented recently")==!hold);
        r.e.displayed(t.session,t.number);
        CHECK(r.e.view().rows.back().eventToFeedback()>=1.5);
        silence(10);
        CHECK(r.e.view().rows.size()==2 && calls==2);
        silence(20);
        auto next=r.done(3).rows.back();
        CHECK(next.end==20 && next.advanced==0 && next.event.isEmpty() && calls==3);
    }

    // A musical event cannot bypass transport cooldown or the worker limit.
    for (bool limited : {false,true}) {
        std::atomic<int> calls=0;
        Rig r(8000,1,[&](auto& config,auto& body,auto& cancel,auto& sink){
            ++calls;
            if (!limited) while (!cancel()) std::this_thread::sleep_for(1ms);
            return astra::send(config,body,cancel,sink);
        });
        Config c{2,2};
        c.useMidi=false;
        c.schedule=Schedule::presence;
        if (limited) c.mock=Mock::limited;
        CHECK(r.e.start(c).isEmpty());
        r.feed(16000);
        if (limited) CHECK(r.done(1).rows.back().result.cooldown>0);
        else waitFor([&]{return calls==1;});
        std::vector<float> silence(8000);
        const float* input=silence.data();
        r.e.process(&input,8000,false,false);
        r.drained();
        if (limited) CHECK(r.e.view().rows.size()==1);
        else waitFor([&]{return calls==2;});
        r.feed(8000);
        CHECK(r.e.view().rows.back().result.status==(limited?"skipped_cooldown":"pending"));
        r.feed(16000);
        CHECK(r.e.view().rows.back().result.status==(limited?"skipped_cooldown":"skipped_busy"));
        CHECK(calls==(limited?1:2));
        r.e.stop();
    }

    // MIDI-only accent against unchanged audio. Confirm that an existing
    // schedule with identical inputs never pulls a request forward.
    for (auto schedule : {Schedule::presence,Schedule::fixed}) {
        Rig r(8000,1);
        Config c{5,10};
        c.schedule=schedule;
        c.sessionMemory=true;
        CHECK(r.e.start(c).isEmpty());
        r.feed(80000); r.done(1);
        r.midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(80)),0);
        r.feed(16000);
        for (int n : {36,60,64,67,72})
            r.midi.addEvent(juce::MidiMessage::noteOn(1,n,juce::uint8(110)),0);
        r.feed(4000);
        if (schedule==Schedule::fixed) {
            CHECK(r.e.view().rows.size()==1);
            r.feed(20000);
        }
        auto t=r.done(2).rows.back();
        CHECK(t.end==(schedule==Schedule::fixed ? 15 : 12.5));
        CHECK(t.event.isNotEmpty()==(schedule==Schedule::presence));
        if (schedule==Schedule::presence) CHECK(t.event=="broad accent" && t.eventTime==12);
    }
}

static void companionChecks() {
    View v;
    v.config.prompt="private instructions";
    v.lastMidiEvidence="private notes";
    for (int i=1;i<=9;++i) {
        auto& t=v.rows.emplace_back();
        t.session=1;
        t.number=i;
        t.result.status="complete";
        t.result.text="Observation "+S(i);
        t.evidence="private pitch";
    }
    auto& last=v.rows.back();
    last.result.status="pending";
    last.result.text="[QUI";
    auto payload=Companion::snapshot(v);
    CHECK(payload.find("private")==std::string::npos);
    auto entries=juce::JSON::parse(S(payload))["comments"];
    CHECK(entries.size()==6 && entries[0]["text"].toString()=="Observation 8");
    last.result.text="First few words...";
    CHECK(juce::JSON::parse(S(Companion::snapshot(v)))["comments"][0]["streaming"]);
    last.result.status="cancelled";
    CHECK(Companion::snapshot(v)==payload);

    Companion server;
    CHECK(!server.active() && server.start("0.0.0.0").isNotEmpty());
    CHECK(server.start("127.0.0.1").isEmpty());
    auto link=server.url();
    auto port=link.fromLastOccurrenceOf(":",false,false).getIntValue();
    auto key=link.fromLastOccurrenceOf("#",false,false);
    CHECK(key.length()==32 && key.containsOnly("0123456789abcdef"));
    auto request=[&](juce::StreamingSocket& socket,const S& path) {
        CHECK(socket.connect("127.0.0.1",port,1000));
        auto get="GET "+path+" HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
        CHECK(socket.write(get.toRawUTF8(),int(get.getNumBytesAsUTF8()))>0);
        char buffer[4096];
        S data;
        while (!data.contains("404 Not Found") && !data.contains("Observation 8")) {
            CHECK(socket.waitUntilReady(true,2000)==1);
            auto n=socket.read(buffer,sizeof(buffer),false);
            CHECK(n>0);
            data<<S::fromUTF8(buffer,n);
        }
        return data;
    };
    server.publish(v);
    juce::StreamingSocket invalid,valid;
    CHECK(request(invalid,"/events/missing").contains("404 Not Found"));
    CHECK(request(valid,"/events/"+key).contains("text/event-stream"));
    CHECK(server.viewers()==1);
    server.stop();
    CHECK(server.url().isEmpty() && !server.active() && server.viewers()==0);
    CHECK(server.start("127.0.0.1").isEmpty());
    CHECK(server.url().fromLastOccurrenceOf("#",false,false)!=key);
}

// Browser integration fixture. Uses the real processor, scheduler and response
// parser with scripted transport. Only binds loopback, never submits audio.
static void companionFixture() {
    int calls=0;
    Rig r(8000,1,[&](auto&,auto&,auto&,auto& sink){
        const char* replies[]={
            "The bass holds steady while the melody seems to catch its breath.",
            "That little pause makes the return feel almost inevitable.",
            "You let those chords melt away. There's such a lonely sweetness to the last few notes.",
            "[QUIET]"};
        std::string text=replies[calls++%4];
        sink("data: {\"type\":\"response.completed\",\"response\":{\"status\":\"completed\",\"output\":[{\"type\":\"message\",\"content\":[{\"type\":\"output_text\",\"text\":\""+text+"\"}]}]}}\n\n");
        return Http{200};
    });
    Companion server;
    CHECK(server.start("127.0.0.1").isEmpty());
    juce::MemoryOutputStream png;
    CHECK(juce::PNGImageFormat().writeImageToStream(pairingImage(server.url()),png));
    std::cout<<server.url()<<" "<<juce::Base64::toBase64(png.getData(),png.getDataSize())<<std::endl;
    for (std::string action; std::getline(std::cin,action);) {
        if (action=="start") {
            CHECK(r.e.start({5,10}).isEmpty());
            calls=0;
        } else if (action=="next") {
            int expected=calls+1;
            r.feed(8000*(expected==1?10:5));
            r.done(size_t(expected));
        } else if (action=="stop") r.e.stop();
        else if (action=="clear") r.e.clear();
        else if (action=="end") break;
        auto v=r.e.view();
        if (action=="partial") {
            auto& t=v.rows.emplace_back();
            t.number=99;
            t.result.status="pending";
            t.result.text="The rising phrase";
        }
        server.publish(v);
        std::cout<<"ok"<<std::endl;
    }
}

static void continuousChecks() {
    // A slow first turn must not cause a fork, duplicate audio or lose MIDI.
    std::atomic<bool> hold=true;
    std::vector<S> parents, bodies;
    std::vector<int> lengths;
    Rig r(48000,2,[&](auto&,const std::string& body,const Cancel& cancelled,const Sink& sink) {
        auto v=juce::JSON::parse(S(body));
        CHECK(v["type"].toString()=="response.create" && v["stream"].isVoid() && !bool(v["store"]));
        CHECK(v["input"].size()==1);
        auto content=v["input"][0]["content"];
        auto url=content[1]["audio_url"].toString();
        juce::MemoryOutputStream wav;
        CHECK(juce::Base64::convertFromBase64(wav,url.substring(22)));
        juce::MemoryInputStream in(wav.getData(),wav.getDataSize(),false);
        CHECK(in.setPosition(22) && in.readShort()==1 && in.readInt()==44100);
        CHECK(in.setPosition(34) && in.readShort()==16);
        lengths.push_back(int(wav.getDataSize()-44)/2);
        bodies.push_back(content[0]["text"].toString());
        parents.push_back(v["previous_response_id"].toString());
        while(hold && !cancelled()) std::this_thread::sleep_for(1ms);
        std::string id="resp_"+std::to_string(lengths.size());
        sink("data: {\"type\":\"response.completed\",\"response\":{\"id\":\""+id+"\",\"status\":\"completed\",\"output\":[{\"type\":\"message\",\"content\":[{\"type\":\"output_text\",\"text\":\"[QUIET]\"}]}]}}\n\n");
        return Http{101};
    });
    Config c{1,2};
    c.continuous=c.analysis=true;
    c.schedule=Schedule::fresh;
    auto invalid=c;
    invalid.budget=0;
    CHECK(r.e.start(invalid).isNotEmpty());
    CHECK(r.e.start(c).isEmpty());
    r.feed(2*r.rate);
    CHECK(r.e.view().pending);
    r.midi.addEvent(juce::MidiMessage::noteOn(1,62,juce::uint8(85)),0);
    r.feed(r.rate+r.rate/2);
    CHECK(r.e.view().busy==1);
    hold=false;
    auto v=r.done(3);
    CHECK(v.rows.back().result.status=="quiet" && v.rows.back().start==2 && v.rows.back().end==3.5);
    CHECK(bodies[1].contains("D4") && bodies[1].contains("First half"));
    r.feed(r.rate/2); r.e.finish();
    waitFor([&]{return !r.e.view().running;});
    CHECK(r.done(4).rows.back().ending);
    CHECK(r.e.start(c).isEmpty());
    r.feed(2*r.rate); r.done(1); r.e.stop();
    CHECK(lengths==std::vector<int>({88200,66150,22050,88200}));
    CHECK(parents==std::vector<S>({"","resp_1","resp_2",""}));
    CHECK(!bodies.back().contains("D4"));

    // Rebuild an actual ten-minute history with bounded memory and real WAVs.
    Conversation chat;
    for(int i=0;i<121;i++) {
        Clip clip{c,44100,1,5.*i,5.*(i+1),0,{},std::vector<float>(5*44100,.25f)};
        clip.midiEvidence="evidence-"+S(i)+"!";
        auto f=chat.prepare(clip);
        CHECK(f.start==5*i && f.replay==(i==120));
        CHECK(!f.fits(.999,1) && f.fits(0,3));
        if(i==120) {
            CHECK(f.origin==60 && f.end-f.origin==545);
            CHECK(f.body.find("previous_response_id")==std::string::npos);
            CHECK(f.body.find("evidence-11!")==std::string::npos);
            CHECK(f.body.find("evidence-12!")<f.body.find("evidence-120!"));
            CHECK(f.body.find("quiet marker")!=std::string::npos);
            size_t count=0;
            for(size_t pos=0;(pos=f.body.find("data:audio/wav;",pos))!=std::string::npos;pos++) ++count;
            CHECK(count==109);
        }
        Result reply;
        reply.text=i==12?"quiet marker":"[QUIET]";
        reply.responseID="resp_"+S(i);
        reply.usage={1000,100,200,50,0};
        chat.commit(std::move(f),reply);
    }
    // Near anti-phase stereo falls back to a single channel.
    Conversation anti;
    Clip clip{c,44100,2,0,1./44100,0,{}, {.8f,-.8f}};
    anti.prepare(clip);
    CHECK(clip.samples.size()==1 && clip.samples[0]>.7f);
    Rig failed(44100,1);
    c.mock=Mock::timeout;
    CHECK(failed.e.start(c).isEmpty());
    failed.feed(2*failed.rate);
    auto f=failed.done(1);
    CHECK(!f.running && f.rows.front().result.fatal && f.partial);
}

static void liveChain() {
    // Explicit CLI only. No host input, microphone, files or user performance.
    Processor p;
    constexpr int rate=44100;
    p.prepareToPlay(rate,512);
    Config c{3,3,true,true,"Listen to these synthetic clips. For the first two clips reply exactly [QUIET]. On the third describe only whether the opening rose or fell. Under ten words."};
    c.continuous=true; c.useMidi=false;
    CHECK(p.engine.start(c).isEmpty());
    for (int i=0;i<3;++i) {
        for (int offset=0;offset<3*rate;) {
            int n=std::min(512,3*rate-offset);
            juce::AudioBuffer<float> b(2,n);
            for(int k=0;k<n;k++) {
                auto t=(offset+k)/double(rate);
                double hz=i==0 ? 220*(1+int(t)) : 220;
                float sample=float(.2*std::sin(6.283185307179586*hz*t));
                b.setSample(0,k,sample); b.setSample(1,k,sample);
            }
            juce::MidiBuffer empty;
            p.processBlock(b,empty);
            offset+=n;
            if (p.engine.view().fifo>.5) waitFor([&]{return p.engine.view().fifo==0;});
        }
        auto until=Clock::now()+100s;
        View v;
        do {
            std::this_thread::sleep_for(20ms);
            v=p.engine.view();
        } while(v.running && (v.rows.size()<=size_t(i) || v.pending) && Clock::now()<until);
        CHECK(v.rows.size()==size_t(i+1));
        auto& t=v.rows.back();
        std::cout<<"Synthetic "<<i+1<<" code "<<t.http<<" status "<<t.result.status<<" first "<<t.first
                 <<" input "<<t.result.usage.input<<" cached "<<t.result.usage.cached<<" total USD "<<v.usd
                 <<" "<<t.result.text.substring(0,100)<<std::endl;
        CHECK(t.result.success() && !v.partial && v.usd<.06);
        CHECK(i==2 || t.result.status=="quiet");
    }
    p.engine.stop();
}

int main(int argc,char** argv) {
    try {
        if (argc==2 && S(argv[1])=="--benchmark") { benchmark(); return 0; }
        juce::ScopedJuceInitialiser_GUI init;
        if (argc==2 && S(argv[1])=="--companion") { companionFixture(); return 0; }
        if (argc==2 && S(argv[1])=="--live-synthetic") { liveChain(); return 0; }
        continuousChecks(); std::cout<<"Continuous pass"<<std::endl;
        companionChecks();
       #if JUCE_WINDOWS
        editorViews();
       #endif
        musicalEvents(); sessionMemory();
        endingAndPrompts(); timingModes(); performance();
        encodingEdges();
        repeatedChords(); musicalEvidence(); midiWindows(); std::cout<<"MIDI pass\n";
        projectState(); lifecycle();
        passthrough(); std::cout<<"A2 pass\n";
        windows(44100,1); windows(48000,2); std::cout<<"A3 pass\n";
        spacing(); std::cout<<"A4 pass\n";
        pressure(); std::cout<<"A5 pass\n";
        responses(); context(); std::cout<<"A6/A7 pass\n";
    } catch (const std::exception& e) { std::cerr<<e.what()<<std::endl; return 1; }
}
