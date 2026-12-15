#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

namespace astra {
class Processor final : public juce::AudioProcessor {
public:
    explicit Processor(Transport transport=send)
        : AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true)
                                          .withOutput("Output",juce::AudioChannelSet::stereo(),true)),
          engine(std::move(transport)) {}
    Engine engine;
    struct Settings {
        Config config=[] {
            Config c;
            c.continuous=c.analysis=c.sessionMemory=true;
            c.schedule=Schedule::presence;
            return c;
        }();
        int preset=1;
        bool operator==(const Settings&) const = default;
    };
    Settings readSettings(unsigned& revision) const;
    void editSettings(const Settings&,unsigned revision);
    unsigned settingsRevision() const { return revision.load(); }
    const S getName() const override { return "Astra Listener"; }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        auto in=l.getMainInputChannelSet();
        return (in==juce::AudioChannelSet::mono() || in==juce::AudioChannelSet::stereo())
            && in==l.getMainOutputChannelSet();
    }
    void prepareToPlay(double rate,int) override { engine.prepare(int(rate),getTotalNumInputChannels()); }
    void releaseResources() override { engine.stop(); }
    void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer& events) override {
        engine.process(b.getArrayOfReadPointers(),b.getNumSamples(),isNonRealtime(),false,&events);
        events.clear();
    }
    void processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer& events) override {
        engine.process(b.getArrayOfReadPointers(),b.getNumSamples(),isNonRealtime(),true);
        events.clear();
    }
    void setNonRealtime(bool offline) noexcept override {
        AudioProcessor::setNonRealtime(offline);
        if (offline) engine.process(nullptr,0,true,false);
    }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const S getProgramName(int) override { return {}; }
    void changeProgramName(int,const S&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
private:
    mutable std::mutex settingsMutex;
    Settings settings;
    std::atomic<unsigned> revision{0};
};
}
