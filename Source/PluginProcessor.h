#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/MaudlinEngine.h"
#include "dsp/CvJack.h"

namespace ParamIDs
{
    inline constexpr auto volume   = "volume";
    inline constexpr auto feed     = "feed";
    inline constexpr auto tone     = "tone";
    inline constexpr auto mix      = "mix";
    inline constexpr auto time     = "time";
    inline constexpr auto mod      = "mod";
    inline constexpr auto comp     = "comp";
    inline constexpr auto sync     = "sync";
    inline constexpr auto division = "division";
    inline constexpr auto stereo   = "stereo";
    inline constexpr auto cv       = "cv";
    inline constexpr auto cvSource = "cvsource";
    inline constexpr const char* dip[6] = { "dip1", "dip2", "dip3", "dip4", "dip5", "dip6" };
}

class MaudlinProcessor final : public juce::AudioProcessor
{
public:
    MaudlinProcessor();
    ~MaudlinProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    // For the editor's readout.
    std::atomic<float> currentDelayMs { 250.0f };
    std::atomic<float> currentClockHz { 8192.0f };
    std::atomic<int> jackMode { 0 };          // maudlin::JackMode
    std::atomic<bool> jackBusConnected { false };
    std::atomic<float> currentCv { 0.0f };

private:
    maudlin::Engine engine;

    std::atomic<float>* pVolume = nullptr;
    std::atomic<float>* pFeed = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pTime = nullptr;
    std::atomic<float>* pMod = nullptr;
    std::atomic<float>* pComp = nullptr;
    std::atomic<float>* pSync = nullptr;
    std::atomic<float>* pDivision = nullptr;
    std::atomic<float>* pStereo = nullptr;
    std::atomic<float>* pCv = nullptr;
    std::atomic<float>* pCvSource = nullptr;
    std::atomic<float>* pDip[6] {};

    juce::AudioBuffer<float> returnScratch;
    double cvEnvelope = 0.0, cvEnvRelease = 0.0, cvEnvAttack = 0.0;

    double lastBpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MaudlinProcessor)
};
