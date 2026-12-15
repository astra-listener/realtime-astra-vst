#include "Plugin.h"
#include "Pairing.h"
#include "Flow.h"
static_assert(sizeof(astra::musicalFlow)-1<=astra::promptLimit);

namespace astra {
static constexpr auto musicalFriend = R"(You are an emotionally intelligent, musically sophisticated friend sitting beside me as I play the piano.

Listen to the music as a performance. Let yourself respond to its beauty, emotional character, tension, tenderness, drama and sense of journey.

I am interested in how the music affects you, what moments capture your attention, and what you find moving, surprising or compelling about the interpretation.

Speak naturally, as a human listener might. You can be enthusiastic, curious, reflective or critical. Be honest. Don't manufacture praise or emotion.

Avoid narrating the notes, describing individual acoustic events or mechanically cataloguing changes in dynamics. Mention musical details only when they help explain why something affected you.

You do not need to comment on every passage. Silence is welcome. If you have nothing genuinely meaningful to contribute, reply exactly [QUIET].

When you do respond, use one to three conversational sentences. Allow your understanding of the performance to develop over time.)";

// Project state belongs to the insert, independently of the editor and engine.
// Ignore delayed editor notifications from before a host restore.
Processor::Settings Processor::readSettings(unsigned& version) const {
    std::lock_guard lock(settingsMutex);
    version=revision.load();
    return settings;
}

void Processor::editSettings(const Settings& next,unsigned version) {
    {
        std::lock_guard lock(settingsMutex);
        if (version!=revision || next==settings) return;
        settings=next;
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

namespace {
// Stable IDs in the saved format. Append new choices rather than renumbering.
enum Preset { custom=0, baseline=1, friendMode=2, original=3, flowMode=4, presenceMode=5 };
constexpr int oldTag=0x01545341, stateTag=0x02545341; // AST + version
constexpr int liveFlag=1, contextFlag=2, midiFlag=4, detailFlag=8, memoryFlag=16;

Processor::Settings decodeSettings(const void* data,int size) {
    // Older releases saved a single placeholder byte. Invalid and unknown
    // formats also fall back to a stopped Mock instance.
    if (!data || size<14) return {};
    juce::MemoryInputStream in(data,size_t(size),false);
    int tag=in.readInt();
    if (tag!=stateTag && tag!=oldTag) return {};
    auto byte=[&]{ return int(uint8_t(in.readByte())); };
    int preset=byte(), interval=byte(), window=byte(), scenario=byte(), schedule=byte(), flags=byte();
    int budget=tag==oldTag ? 3 : byte();
    int header=tag==oldTag ? 14 : 15;
    int length=in.readInt();
    if (preset>presenceMode || interval<1 || interval>60 || window<1 || window>60
        || scenario>int(Mock::broken) || schedule>int(Schedule::presence)
        || flags>31 || budget<1 || budget>100 || length!=size-header) return {};
    auto* text=static_cast<const char*>(data)+header;
    if (!juce::CharPointer_UTF8::isValidString(text,length)) return {};
    Processor::Settings result;
    result.preset=preset;
    auto& c=result.config;
    c.prompt=S::fromUTF8(text,length);
    if (c.prompt.getNumBytesAsUTF8()!=size_t(length)) return {};
    c.interval=interval;
    c.window=window;
    c.mock=Mock(scenario);
    c.budget=budget;
    c.schedule=Schedule(schedule)==Schedule::parallel ? Schedule::fixed : Schedule(schedule);
    c.live=flags&liveFlag;
    c.context=flags&contextFlag;
    c.useMidi=flags&midiFlag;
    c.analysis=flags&detailFlag;
    c.sessionMemory=flags&memoryFlag;
    return result;
}
}

void Processor::getStateInformation(juce::MemoryBlock& data) {
    unsigned version;
    const auto snapshot=readSettings(version);
    const auto& c=snapshot.config;
    juce::MemoryOutputStream out(data,false);
    out.writeInt(stateTag);
    out.writeByte(char(snapshot.preset));
    out.writeByte(char(c.interval));
    out.writeByte(char(c.window));
    out.writeByte(char(c.mock));
    out.writeByte(char(c.schedule));
    out.writeByte(char((c.live?liveFlag:0) | (c.context?contextFlag:0) | (c.useMidi?midiFlag:0)
                       | (c.analysis?detailFlag:0) | (c.sessionMemory?memoryFlag:0)));
    out.writeByte(char(c.budget));
    auto length=c.prompt.getNumBytesAsUTF8();
    out.writeInt(int(length));
    out.write(c.prompt.toRawUTF8(),length);
}

void Processor::setStateInformation(const void* data,int size) {
    engine.stop();
    engine.clear();
    auto next=decodeSettings(data,size);
    std::lock_guard lock(settingsMutex);
    settings=std::move(next);
    ++revision;
}

static S number(double v,int digits=3) { return v<0 ? S("?") : S(v,digits); }
static S tokens(int v) { return v<0 ? S("?") : S(v); }
static S consoleText(const View& v,Index selected) {
    S text;
    if (!selected && v.lastMidiEvidence.isNotEmpty())
        text << "Latest MIDI evidence   /   " << (v.config.live?"Live":"Mock") << "\n"
             << v.lastMidiEvidence << "\n\n";
    for (auto it=v.rows.rbegin();it!=v.rows.rend();++it) {
        auto& t=*it;
        if (selected && selected!=t.number) continue;
        auto& r=t.result;
        auto u=r.usage;
        text << (v.config.live ? "LIVE " : "MOCK ") << S(t.session) << "/" << S(t.number)
             << "   [" << S(t.start,3) << ", " << S(t.end,3) << ") s    " << r.status;
        if (t.ending) text << "   (Finish)";
        if (r.text.isNotEmpty()) text << "    " << r.text;
        text << "\n";
        if (r.status.startsWith("skipped")) continue;
        if (t.contextSeconds>0)
            text << "Conversation " << S(t.contextSeconds,2) << " s   44100 Hz mono   "
                 << (t.replay?"History replay":"New audio") << "   Reserve $" << S(t.reserve,4) << "\n";
        if (t.event.isNotEmpty())
            text << "Event " << t.event << " at " << number(t.eventTime)
                 << " s   to clip end " << number(t.end-t.eventTime)
                 << " s   early by " << number(t.advanced)
                 << " s   est. event to Feedback " << number(t.eventToFeedback()) << " s\n";
        if (t.midiSummary.isNotEmpty()) text << t.midiSummary << "\n";
        if (selected && t.evidence.isNotEmpty()) text << t.evidence << "\n";
        auto offset=[&](Time point){ return point==Time{} ? S("?") : number(seconds(t.dispatched,point)); };
        auto& net=t.network;
        text << "Clip end to send " << (t.dispatched==Time{} ? S("?") : number(seconds(t.captured,t.dispatched)))
             << " s   From send (s)   connect " << offset(net.connecting) << " - " << offset(net.connected)
             << "   upload " << offset(net.uploaded) << "   headers " << offset(net.headers)
             << "   body " << offset(net.body) << "   Feedback " << number(t.displayed) << "\n";
        text << (t.http==101?"WebSocket ":"HTTP ") << (t.http ? S(t.http) : S("?")) << "   model " << (r.modelID.isEmpty()?S("?"):r.modelID)
             << "   bytes " << S(t.bytes) << "   encode " << number(t.encoding)
             << " s   sent +" << number(t.dispatch) << " s   first " << number(t.first)
             << " s   done " << number(t.complete) << " s   end to first " << number(t.age) << " s\n"
             << "Tokens   input " << tokens(u.input) << "   cached " << tokens(u.cached)
             << "   writes " << tokens(u.written) << "   output " << tokens(u.output)
             << "   reasoning " << tokens(u.reasoning) << "    est. $" << number(u.estimate(),6)
             << ((!r.success() || u.estimate()<0) ? " (partial)" : "") << "\n\n";
    }
    return text;
}

namespace {
const juce::Colour background{0xff14171d}, panel{0xff20252f}, ink{0xfff3f1ea},
                   muted{0xffb4becb}, mint{0xff8de1c5}, amber{0xffffc989}, control{0xff303744};
using Button=juce::TextButton;
using Label=juce::Label;
using Text=juce::TextEditor;
using Component=juce::Component;

S clockText(double time) {
    int value=int(time);
    return S(value/60)+":"+S(value%60).paddedLeft('0',2);
}
S boundsText(const Turn& t) { return clockText(t.start)+"  -  "+clockText(t.end); }

// TextEditor posts onTextChange asynchronously. Mirror its Value at edit time
// so an immediate host save includes even the final keystroke.
class PromptValue final : public juce::Value::ValueSource {
public:
    explicit PromptValue(std::function<void(const S&)> callback) : edited(std::move(callback)) {}
    juce::var getValue() const override { return text; }
    void setValue(const juce::var& next) override {
        if (text==next.toString()) return;
        text=next.toString();
        edited(text);
        sendChangeMessage(false);
    }
private:
    S text;
    std::function<void(const S&)> edited;
};

struct Theme final : juce::LookAndFeel_V4 {
    Theme() {
        setColour(Button::buttonColourId,control);
        setColour(Button::buttonOnColourId,mint.withAlpha(0.14f));
        setColour(Button::textColourOffId,ink);
        setColour(Button::textColourOnId,mint);
        setColour(juce::ComboBox::backgroundColourId,control);
        setColour(juce::ComboBox::outlineColourId,control);
        setColour(juce::ComboBox::textColourId,ink);
        setColour(juce::ScrollBar::thumbColourId,muted.withAlpha(0.5f));
        setColour(Label::textColourId,muted);
        setColour(juce::TooltipWindow::backgroundColourId,control);
        setColour(juce::TooltipWindow::textColourId,ink);
        setColour(juce::TooltipWindow::outlineColourId,mint);
    }
    void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour& colour,
                              bool over,bool down) override {
        g.setColour(colour.brighter(down ? 0.18f : over ? 0.09f : 0.f)
                          .withMultipliedAlpha(b.isEnabled()?1.f:0.5f));
        g.fillRoundedRectangle(b.getLocalBounds().toFloat(),7.f);
        if (b.hasKeyboardFocus(false)) {
            g.setColour(ink);
            g.drawRoundedRectangle(b.getLocalBounds().toFloat().reduced(1),7,1);
        }
    }
    juce::Font getTextButtonFont(Button&,int) override { return juce::FontOptions(16.f); }
};
}

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
    Processor& owner;
    unsigned resetID=0;
    bool applying=false;
    Theme theme;
    enum class Page { feedback, settings, debug, companion };
    Pairing pairing;
    Button companion{"Companion"};
    Page page=Page::feedback;
    Button feedback{"Feedback"},settings{"Settings"},debug{"Debug"};
    juce::ComboBox mode,scenario;
    juce::Slider interval,window,budget;
    juce::ToggleButton useMidi{"Use MIDI"};
    Label midiStatus,scheduleLabel;
    juce::ToggleButton analysis{"Musical detail"},sessionMemory{"Session memory"};
    juce::ComboBox scheduling,inspect;
    Index inspectSession=0, inspectLast=0;
    Index meterCount=0, lastRevision=0;
    Time lastRefresh{};
    Time lastNote{};
    juce::Value promptValue{new PromptValue([this](const S& text){ publish(text); })};
    juce::ComboBox preset;
    Button start{"Start"},finish{"Finish"},stop{"Stop"},clear{"Clear"};
    Label title,warning,cadence,info,capture,request,message,intervalLabel,windowLabel,budgetLabel,
          latestLabel,earlierLabel,status,session,cost,summary,instructionsLabel,scenarioLabel;
    Text prompt,console,latest,earlier;
    juce::TooltipWindow tooltips{this,500};
    S error;
    float meter=0, progress=0;
    std::array<Component*,11> fields{&sessionMemory,&analysis,&scheduling,&useMidi,&mode,&scenario,&interval,&window,&budget,&prompt,&preset};
    std::array<Component*,4> reading{&latestLabel,&latest,&earlierLabel,&earlier};
    std::array<Component*,15> options{&sessionMemory,&scheduleLabel,&analysis,&scheduling,&scenario,&scenarioLabel,&interval,&intervalLabel,&window,
                                      &windowLabel,&budgetLabel,&budget,&prompt,&instructionsLabel,&cadence};
    std::array<Component*,6> diagnostics{&inspect,&info,&capture,&request,&message,&console};
    static void label(Label& l,const S& s) { l.setText(s,juce::dontSendNotification); }
    static void replace(Text& box,const S& text) {
        if (box.getText()==text) return;
        box.setText(text,false);
        box.setCaretPosition(0);
    }
    void select(Page selected) {
        page=selected;
        auto show=[&](Button& tab,auto& group,Page which){
            tab.setToggleState(page==which,juce::dontSendNotification);
            for (auto* c : group) c->setVisible(page==which);
        };
        if (page==Page::companion) pairing.chooseNetwork();
        companion.setToggleState(page==Page::companion,juce::dontSendNotification);
        pairing.setVisible(page==Page::companion);
        show(feedback,reading,Page::feedback);
        show(settings,options,Page::settings);
        show(debug,diagnostics,Page::debug);
        refresh();
        repaint();
    }
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p),owner(p) {
        setLookAndFeel(&theme);
        for (auto* c : reading) addChildComponent(c);
        for (auto* c : options) addChildComponent(c);
        for (auto* c : diagnostics) addChildComponent(c);
        for (auto* c : {&title,&warning,&status,&session,&cost,&summary}) addAndMakeVisible(c);
        for (auto* b : {&feedback,&settings,&debug,&start,&finish,&stop,&clear})
            addAndMakeVisible(b);
        addChildComponent(pairing);
        pairing.setComponentID("pairing");
        addAndMakeVisible(companion);
        companion.setComponentID("companion");
        companion.onClick=[this]{ select(Page::companion); };
        addAndMakeVisible(mode);
        addAndMakeVisible(preset);
        preset.setComponentID("preset");
        preset.addItem("Attentive Companionship",baseline);
        preset.addItem("Musical Presence",presenceMode);
        preset.addItem("Musical Flow 2.4",flowMode);
        scheduling.addItemList({"Fixed interval","Fresh after busy","Phrase pauses"},1);
        scheduling.addItem("Musical events",5);
        scheduling.setTooltip("Musical events can bring a request forward. Turns run in order. "
                              "Use MIDI and Session memory for phrase returns and harmonic shifts.");
        scheduling.setComponentID("scheduling");
        inspect.setComponentID("inspect");
        inspect.onChange=[this]{ refresh(); };
        analysis.setComponentID("analysis");
        sessionMemory.setComponentID("memory");
        sessionMemory.setTooltip("Requires Use MIDI. Look for returning phrases, builds and harmonic shifts "
                                 "across this take. Resets on Stop. Adds text to Live requests.");
        preset.addItem("Musical friend",friendMode);
        preset.addItem("Original",original);
        preset.setTextWhenNothingSelected("Custom");
        preset.onChange=[this]{
            if (auto id=preset.getSelectedId()) {
                const auto config=presetConfig(id);
                if (id==presenceMode || scheduling.getSelectedId()==int(Schedule::presence)+1) {
                    scheduling.setSelectedId(int(config.schedule)+1,juce::dontSendNotification);
                    sessionMemory.setToggleState(config.sessionMemory,juce::dontSendNotification);
                }
                applyControls(id,config);
                changed();
            }
        };
        addAndMakeVisible(useMidi);
        addAndMakeVisible(midiStatus);
        useMidi.setComponentID("midi");
        budget.setComponentID("budget");
        useMidi.setTooltip("Add notes, timing, velocity and pedal data from a routed MIDI track. "
                           "In Live mode, Astra receives these details alongside the audio.");
        budget.setTooltip("Estimated USD per Live take. Stop before a turn could exceed this estimate. "
                          "History may be replayed. This is not a billing cap.");
        analysis.setTooltip("Requires Use MIDI. Give Astra extra clues about changes in texture, "
                            "dynamics, rhythm and tonal centre. Uses more input tokens in Live mode.");
        midiStatus.setComponentID("midiStatus");
        for (auto* toggle : {&useMidi,&analysis,&sessionMemory})
            toggle->onClick=[this]{ changed(); };
        scheduling.onChange=scenario.onChange=[this]{ changed(); };
        mode.setComponentID("mode");
        scenario.setComponentID("scenario");
        interval.setComponentID("interval");
        window.setComponentID("window");
        midiStatus.setJustificationType(juce::Justification::centredRight);
        label(title,"Astra Listener");
        label(intervalLabel,"Interval");
        label(windowLabel,"First clip");
        label(budgetLabel,"Limit ($)");
        label(instructionsLabel,"Listening instructions");
        label(scenarioLabel,"Mock response");
        label(scheduleLabel,"Scheduling");
        title.setFont(juce::FontOptions(25.f,juce::Font::bold));
        title.setColour(Label::textColourId,ink);
        for (auto* c : {&latestLabel,&status,&earlierLabel,&instructionsLabel}) {
            c->setFont(juce::FontOptions(16.f,juce::Font::bold));
            c->setColour(Label::textColourId,mint);
        }
        cost.setJustificationType(juce::Justification::centredRight);
        start.setColour(Button::buttonColourId,mint);
        start.setColour(Button::textColourOffId,background);
        stop.setColour(Button::buttonColourId,juce::Colour(0xff743f44));
        mode.addItemList({"Mock","Live"},1);
        scenario.addItemList({"Mock success","Delay 13 s","Quiet","Timeout","HTTP 401","HTTP 429","Broken SSE"},1);
        for (auto* s : {&interval,&window,&budget}) {
            s->setRange(1,60,1);
            s->onValueChange=[this]{ changed(); };
            s->setSliderStyle(juce::Slider::IncDecButtons);
            s->setTextBoxStyle(juce::Slider::TextBoxLeft,false,57,26);
            s->setTextValueSuffix(" s");
        }
        budget.setRange(1,100,1);
        budget.setTextValueSuffix("");
        for (auto* t : {&latest,&earlier,&prompt,&console}) {
            t->setMultiLine(true);
            t->setReadOnly(t!=&prompt);
            t->setColour(Text::backgroundColourId,juce::Colours::transparentBlack);
            t->setColour(Text::outlineColourId,juce::Colours::transparentBlack);
            t->setColour(Text::textColourId,t==&earlier ? muted : ink);
            t->setFont(juce::FontOptions(17.f));
        }
        latest.setFont(juce::FontOptions(juce::Font::getDefaultSerifFontName(),30.f,juce::Font::plain));
        latest.setLineSpacing(1.12f);
        earlier.setLineSpacing(1.12f);
        console.setFont(juce::FontOptions(14.f));
        prompt.setReturnKeyStartsNewLine(true);
        prompt.getTextValue().referTo(promptValue);
        prompt.onTextChange=[this]{ refresh(); };
        instructionsLabel.setComponentID("count");
        status.setComponentID("status");
        finish.setComponentID("finish");
        finish.onClick=[this]{ owner.engine.finish(); refresh(); };
        prompt.setColour(Text::backgroundColourId,background);
        prompt.setColour(Text::focusedOutlineColourId,mint);
        prompt.setIndents(10,8);
        feedback.setComponentID("feedback"); settings.setComponentID("settings"); debug.setComponentID("debug");
        latest.setComponentID("latest"); earlier.setComponentID("earlier"); console.setComponentID("console");
        prompt.setComponentID("prompt");
        start.setComponentID("start");
        stop.setComponentID("stop"); clear.setComponentID("clear");
        feedback.onClick=[this]{ select(Page::feedback); };
        settings.onClick=[this]{ select(Page::settings); };
        debug.onClick=[this]{ select(Page::debug); };
        setSize(860,620);
        restore();
        mode.onChange=[this]{ error={}; changed(); };
        start.onClick=[this]{
            if (resetID!=owner.settingsRevision()) { refresh(); return; }
            auto config=controls(prompt.getText()).config;
            config.sessionMemory=config.sessionMemory && config.useMidi;
            config.analysis=config.analysis && config.useMidi;
            error=owner.engine.start(config);
            if (error.isEmpty() && page==Page::settings) select(Page::feedback);
            else refresh();
        };
        stop.onClick=[this]{ owner.engine.stop(); refresh(); };
        clear.onClick=[this]{ owner.engine.clear(); error={}; refresh(); };
        select(Page::feedback);
        startTimer(20);
    }
    ~Editor() override { stopTimer(); owner.engine.stop(); setLookAndFeel(nullptr); }

    void restore() {
        pairing.stop();
        const auto saved=owner.readSettings(resetID);
        const auto& c=saved.config;
        const juce::ScopedValueSetter<bool> guard(applying,true);
        mode.setSelectedId(c.live?2:1,juce::dontSendNotification);
        scenario.setSelectedId(int(c.mock)+1,juce::dontSendNotification);
        scheduling.setSelectedId(int(c.schedule)+1,juce::dontSendNotification);
        sessionMemory.setToggleState(c.sessionMemory,juce::dontSendNotification);
        analysis.setToggleState(c.analysis,juce::dontSendNotification);
        budget.setValue(c.budget,juce::dontSendNotification);
        applyControls(saved.preset,c);
    }

    Processor::Settings controls(const S& text) const {
        Config c{int(interval.getValue()),int(window.getValue()),true,
                 mode.getSelectedId()==2,text,Mock(scenario.getSelectedId()-1)};
        c.continuous=true;
        c.budget=int(budget.getValue());
        c.useMidi=useMidi.getToggleState();
        c.schedule=Schedule(scheduling.getSelectedId()-1);
        c.sessionMemory=sessionMemory.getToggleState();
        c.analysis=analysis.getToggleState();
        int id=preset.getSelectedId();
        if (id) {
            const auto base=presetConfig(id);
            if (c.interval!=base.interval || c.window!=base.window || c.context!=base.context
                || c.useMidi!=base.useMidi || c.prompt!=base.prompt
                || (id==presenceMode && (!c.sessionMemory || c.schedule!=Schedule::presence))) id=custom;
        }
        return {c,id};
    }

    void publish(const S& text) {
        if (applying) return;
        const auto next=controls(text);
        preset.setSelectedId(next.preset,juce::dontSendNotification);
        owner.editSettings(next,resetID);
    }

    void changed() {
        publish(prompt.getText());
        refresh();
    }

    static Config presetConfig(int id) {
        if (id==presenceMode) {
            Config c{5,10,true,false,musicalPresence};
            c.sessionMemory=true;
            c.schedule=Schedule::presence;
            return c;
        }
        if (id==baseline) return Processor::Settings{}.config;
        if (id==flowMode) { Config c; c.prompt=musicalFlow; return c; }
        if (id==friendMode) return {30,60,true,false,musicalFriend,Mock::success,false};
        if (id==original) return {10,15,true,false,instructions,Mock::success,false};
        return {};
    }
    void applyControls(int id,const Config& config) {
        const juce::ScopedValueSetter<bool> guard(applying,true);
        preset.setSelectedId(id,juce::dontSendNotification);
        interval.setValue(config.interval,juce::dontSendNotification);
        window.setValue(config.window,juce::dontSendNotification);

        useMidi.setToggleState(config.useMidi,juce::dontSendNotification);
        prompt.setText(config.prompt,false);
        prompt.setCaretPosition(0);
        error={};
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(background);
        g.setColour(mint);
        int heights[]={10,20,30,16,24,12};
        for (int i=0;i<6;++i)
            g.fillRoundedRectangle(26.f+5*i,35.f-heights[i]/2.f,3.f,float(heights[i]),1.5f);
        g.setColour(panel);
        g.fillRoundedRectangle(24,148,812,page==Page::feedback?215.f:408.f,14);
        g.setColour(control);
        g.fillRect(24,568,812,1);
        g.fillRoundedRectangle(264,591,78,5,2);
        g.setColour(mint);
        g.fillRoundedRectangle(264,591,78*meter,5,2);
        if (progress>0 && progress<1) g.fillRect(26.f,141.f,808*progress,2.f);
    }
    void resized() override {
        title.setBounds(62,13,252,44);
        pairing.setBounds(24,148,812,408);
        companion.setBounds(364,18,144,34);
        feedback.setBounds(516,18,108,34); settings.setBounds(632,18,98,34); debug.setBounds(738,18,98,34);
        mode.setBounds(24,74,96,34); preset.setBounds(132,74,236,34);
        summary.setBounds(375,74,143,34);
        useMidi.setBounds(524,74,101,34);
        clear.setBounds(630,74,78,34); finish.setBounds(clear.getBounds()); start.setBounds(718,74,118,34); stop.setBounds(start.getBounds());
        warning.setBounds(20,111,610,28); midiStatus.setBounds(630,111,210,28);
        latestLabel.setBounds(46,163,765,26);
        latest.setBounds(48,198,764,151);
        earlierLabel.setBounds(26,377,800,25);
        earlier.setBounds(28,411,804,145);
        intervalLabel.setBounds(40,170,70,30); interval.setBounds(113,170,123,30);
        windowLabel.setBounds(252,170,75,30); window.setBounds(330,170,123,30);
        budgetLabel.setBounds(462,170,78,30); budget.setBounds(540,170,112,30); analysis.setBounds(661,170,155,30);
        cadence.setBounds(40,206,764,26);
        sessionMemory.setBounds(661,243,155,30);
        instructionsLabel.setBounds(40,246,590,24); prompt.setBounds(44,279,772,195);
        scenarioLabel.setBounds(40,499,130,32); scenario.setBounds(175,499,175,32);
        scheduleLabel.setBounds(486,499,102,32);
        scheduling.setBounds(593,499,223,32);
        int y=158;
        for (auto* c : {&info,&capture,&request,&message}) { c->setBounds(35,y,790,23); y+=23; }
        message.setBounds(35,227,551,23); inspect.setBounds(592,225,220,29);
        console.setBounds(37,261,788,280);
        status.setBounds(20,576,235,32); session.setBounds(350,576,234,32); cost.setBounds(584,576,256,32);
    }
    void updateFeedback(const View& v,int w) {
        const Turn* newest=nullptr;
        S history;
        for (auto it=v.rows.rbegin();it!=v.rows.rend();++it) {
            const auto& r=it->result;
            if (!Companion::visible(*it)) continue;
            if (!newest) newest=&*it;
            else history << boundsText(*it) << "     " << r.text << "\n\n";
        }
        S source=v.config.live ? "Live" : "Mock";
        if (newest) {
            label(latestLabel,source+"    /    "+boundsText(*newest)
                  +(newest->result.status=="pending" ? "    /    Receiving" : ""));
            replace(latest,newest->result.text);
            if (newest->displayed<0) owner.engine.displayed(newest->session,newest->number);
        } else {
            label(latestLabel,v.running ? "Listening" : "Your feedback");
            S hint="Press Start when you're ready to play.";
            if (v.running) {
                if (v.pending) hint="Listening back to your playing...";
                else if (v.fill<1) hint="Listening for "+S(int(std::ceil((1-v.fill)*w)))+" more seconds...";
                else hint="Listening for the next passage.";
            } else if (!v.rows.empty()) hint="No comments from this session.";
            replace(latest,hint);
        }
        label(earlierLabel,history.isEmpty() ? "Earlier feedback" : "Earlier feedback    /    "+source);
        replace(earlier,history.isEmpty() ? S("Previous comments will appear here.") : history);
    }
    void timerCallback() override {
        // Only fetch and render a full view early when the worker publishes
        // a new delta or terminal result. No queued UI calls from workers.
        if (owner.engine.responseVersion()!=lastRevision || seconds(lastRefresh,Clock::now())>=0.1)
            refresh();
    }
    void refresh() {
        lastRevision=owner.engine.responseVersion();
        lastRefresh=Clock::now();
        if (resetID!=owner.settingsRevision()) restore();
        auto v=owner.engine.view();
        bool live=mode.getSelectedId()==2;
        if (pairing.active()) {
            if (!v.running && v.rows.empty()) v.config.live=live;
            pairing.publish(v);
        }
        companion.setButtonText(pairing.active()?"Sharing on":"Companion");
        companion.setColour(Button::textColourOffId,pairing.active()?mint:ink);
        for (auto* c : fields) c->setEnabled(!v.running);
        scenario.setEnabled(!live && !v.running);
        start.setVisible(!v.running); stop.setVisible(v.running); clear.setVisible(!v.running);
        finish.setVisible(v.running); finish.setEnabled(!v.finishing);
        int count=prompt.getTotalNumChars();
        bool over=count>promptLimit;
        label(instructionsLabel,S("Listening instructions     ")+S(count)+" / "+S(promptLimit)
              +(over ? "    Too long. Shorten before starting." : ""));
        instructionsLabel.setColour(Label::textColourId,over?amber:mint);
        start.setEnabled(!over && !prompt.getText().trim().isEmpty());
        analysis.setEnabled(!v.running && useMidi.getToggleState());
        sessionMemory.setEnabled(!v.running && useMidi.getToggleState());
        int n=int(interval.getValue()), w=int(window.getValue());
        bool variable=scheduling.getSelectedId()==3;
        bool adaptive=scheduling.getSelectedId()==int(Schedule::presence)+1;
        label(summary,"Continuous / "+S(n)+" s");
        if (v.inputNotes!=meterCount) { meterCount=v.inputNotes; lastNote=Clock::now(); }
        bool active=v.lastPitch>=0 && seconds(lastNote,Clock::now())<1.5;
        bool midi=useMidi.getToggleState();
        S routing=active ? "MIDI in   "+pitchName(v.lastPitch) : S("MIDI idle");
        if (midi && !active) routing=v.running && !v.midiAttacks ? "No notes yet / audio only" : "Waiting for MIDI";
        if (midi && v.midiAttacks) routing=(active ? routing+"   /   " : S("MIDI   ")) + S(v.midiAttacks)+" notes";
        if (midi && v.midiOverflow) routing="MIDI overflow / audio only";
        label(midiStatus,routing);
        midiStatus.setColour(Label::textColourId,midi && v.midiOverflow?amber:active?mint:muted);
        label(warning,live ? S("OpenAI: audio")+(midi?" + MIDI":"")+", incl. replays. Paid / est. limit $"+S(int(budget.getValue()))+" per take."
                           : "Mock runs offline. Replies and costs are simulated.");
        if (over) label(warning,"Instructions too long. Edit in Settings before starting.");
        warning.setColour(Label::textColourId,live || over ? amber : muted);
        S problem=error;
        if (!v.running && problem.isEmpty() && v.config.continuous) problem=v.notice;
        if (!v.running && problem.isEmpty())
            for (auto& row:v.rows) if (row.result.fatal) problem=row.result.status;
        if (problem.isEmpty() && !v.rows.empty()) {
            const auto& r=v.rows.back().result;
            if (!r.success() && !r.status.startsWith("skipped") && r.status!="cancelled"
                && r.status!="pending" && r.status!="encoding")
                problem=r.status+"    /    See Debug";
        }
        if (problem.isNotEmpty()) {
            label(warning,problem+(live && !v.running ? (midi ? " / Live sends audio + MIDI. Charges may apply." : " / Live sends audio. Charges may apply.") : ""));
            warning.setColour(Label::textColourId,amber);
        }
        auto last=v.rows.empty() ? S{} : v.rows.back().result.status;
        S activity=problem.isNotEmpty()?"Error":!v.running?"Stopped":v.finishing?"Finishing":
            last=="skipped_busy"?"Buffering":v.pending?(v.rows.back().replay?"Rebuilding context":"Waiting for reply"):
            last=="quiet"?"Listening / quiet":last.startsWith("skipped")?"Listening / skipped":"Listening";
        label(status,activity+"    "+clockText(v.elapsed));
        status.setColour(Label::textColourId,problem.isNotEmpty() || last.startsWith("skipped")?amber:mint);
        label(session,S("Input    ")+S(v.rate)+" Hz    "+(v.channels==1?"Mono":v.channels==2?"Stereo":"Waiting"));
        label(cost,v.rows.empty()?S():S(v.config.live?"Live":"Mock")+" est. $"+S(v.usd,4)+(v.partial?" (partial)":""));
        meter=std::clamp(float(std::sqrt(v.peak)),0.f,1.f);
        progress=v.running?float(v.fill):0.f;
        repaint(260,587,90,14); repaint(24,140,812,5);
        if (page==Page::feedback) updateFeedback(v,w);
        if (page==Page::settings)
            label(cadence,"One conversation per take. Up to 10 min of audio may be resent. Budget is an estimate.");
        if (page==Page::settings && variable)
            label(cadence,"Pause after sound can trigger early. Up to "+S(90./n,1)+" requests/min. Live charges may increase.");
        if (page==Page::settings && adaptive)
            label(cadence,"Musical events can advance a slot by up to "+S(std::min(3.,n*0.5),1)
                  +" s. Up to 10 min of audio may be resent.");
        if (page!=Page::debug) return;
        label(info,S(!v.running?"Stopped":v.fill<1?"Filling":"Capturing")+"   |   "+S(v.rate)+" Hz    "
              +S(v.channels)+" in / "+S(v.channels)+" out    Peak "+S(v.peak,4)
              +"    Capture "+S(v.elapsed,2)+" s    History "+S(v.fill*100,1)+"%    FIFO "+S(v.fifo*100,1)+"%");
        label(capture,S("Dropped frames ")+S(v.dropped)+"    Busy skips "+S(v.busy)+"    All skips "+S(v.missed)+"    "+v.notice);
        label(request,S(v.config.live?"Live":"Mock")+" session    Request "+(v.pending?"pending":"idle")
              +"    Est. $"+S(v.usd,6)+(v.partial?" (partial)":"")+"    Budget $"+S(v.config.budget)+"    New audio "+S(v.sentSeconds,1)+" s");
        label(message,"Seconds    /    ? = unavailable    /    Select a turn to inspect MIDI");
        if (v.config.continuous && !v.rows.empty()) {
            auto& t=v.rows.back();
            label(message,"Context "+number(t.contextSeconds,1)+" s   /   Cached "+tokens(t.result.usage.cached)
                  +"   /   Writes "+tokens(t.result.usage.written)+(t.replay?"   /   Replay":""));
        }
        auto current=v.rows.empty()?0:v.rows.back().session;
        auto lastNumber=v.rows.empty()?0:v.rows.back().number;
        if (current!=inspectSession || lastNumber!=inspectLast || !inspect.getNumItems()) {
            int id=current==inspectSession ? inspect.getSelectedId() : 1;
            inspectSession=current; inspectLast=lastNumber;
            inspect.clear(juce::dontSendNotification);
            inspect.addItem("All turns",1);
            for (auto it=v.rows.rbegin();it!=v.rows.rend();++it)
                inspect.addItem("#"+S(it->number)+"    "+boundsText(*it),int(it->number)+1);
            inspect.setSelectedId(inspect.indexOfItemId(id)>=0?id:1,juce::dontSendNotification);
        }
        replace(console,consoleText(v,Index(inspect.getSelectedId()-1)));
    }
};
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new astra::Processor; }
