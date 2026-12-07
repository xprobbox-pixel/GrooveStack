#pragma once
#include "Core.h"
#include <functional>
#include <juce_dsp/juce_dsp.h>
class GrooveStackProcessor final : public juce::AudioProcessor,
                                   private juce::AsyncUpdater,
                                   private juce::Timer
{
  public:
    GrooveStackProcessor();
    ~GrooveStackProcessor() override;
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    bool isBusesLayoutSupported(const BusesLayout &l) const override
    {
        return l.getMainInputChannelSet().isDisabled() &&
               l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override
    {
        return true;
    }
    const juce::String getName() const override
    {
        return "GrooveStack";
    }
    bool acceptsMidi() const override
    {
        return false;
    }
    bool producesMidi() const override
    {
        return false;
    }
    bool isMidiEffect() const override
    {
        return false;
    }
    double getTailLengthSeconds() const override
    {
        return 0;
    }
    int getNumPrograms() override
    {
        return 1;
    }
    int getCurrentProgram() override
    {
        return 0;
    }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override
    {
        return "Groove";
    }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;
    juce::AudioProcessorValueTreeState parameters;
    gs::State state;
    std::vector<std::shared_ptr<const gs::Asset>> assets;
    juce::String status = "Import local packs or press DEMO to audition";
    juce::StringArray exportFiles;
    juce::File exportDirectory = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                     .getChildFile("GrooveStack Exports");
    std::atomic<bool> audition{false}, busy{false};
    std::atomic<double> hostBpm{127}, phase{0};
    std::array<std::atomic<float>, 2> meters{};
    void generate(int lane = -1);
    void edit(std::function<void(gs::State &)>, bool history = true);
    void undo();
    void redo();
    void loadDemo();
    void import(const juce::StringArray &);
    void exportStems(int lane = -1);
    void saveSession(const juce::File &);
    void openSession(const juce::File &);
    void cancelImport()
    {
        cancel = true;
    }

  private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    void rebuild(gs::State, bool, juce::String readyStatus = "Ready / 4/4 source grid");
    void deliver(std::function<void()>);
    void handleAsyncUpdate() override;
    void restore(juce::var);
    struct Slot
    {
        std::atomic<int> usage{0};
        std::unique_ptr<gs::Plan> plan;
    }; // free, worker, pending, audio
    std::array<Slot, 3> slots;
    std::atomic<int> pending{-1};
    int active = -1, previous = -1, transition = 0;
    std::atomic<int> revision{0}, viewBars{4};
    std::atomic<bool> cancel{false};
    std::atomic<double> engineRate{44100};
    juce::ThreadPool workers{1};
    juce::CriticalSection completionLock;
    std::vector<std::function<void()>> completions;
    std::vector<gs::State> past, future;
    std::array<std::atomic<float> *, gs::laneCount> gains{}, pans{}, mutes{}, solos{}, hps{}, lps{};
    std::array<juce::SmoothedValue<float>, gs::laneCount> smoothGains;
    std::array<std::array<float, 2>, gs::laneCount> hpMemory{}, lpMemory{}, inputMemory{};
    std::atomic<float> *master = nullptr;
    std::atomic<float> *mono = nullptr;
    juce::SmoothedValue<float> smoothMaster;
    double localBeat = 0;
    float lastL = 0, lastR = 0;
    double lastBeat = -1;
    juce::MemoryBlock savedState;
    juce::CriticalSection savedLock;
    void updateSavedState();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GrooveStackProcessor)
};
