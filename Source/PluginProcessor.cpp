#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Tempo.h"

using APVTS = juce::AudioProcessorValueTreeState;

MaudlinProcessor::MaudlinProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MaudlinState", createLayout())
{
    pVolume   = apvts.getRawParameterValue (ParamIDs::volume);
    pFeed     = apvts.getRawParameterValue (ParamIDs::feed);
    pTone     = apvts.getRawParameterValue (ParamIDs::tone);
    pMix      = apvts.getRawParameterValue (ParamIDs::mix);
    pTime     = apvts.getRawParameterValue (ParamIDs::time);
    pMod      = apvts.getRawParameterValue (ParamIDs::mod);
    pComp     = apvts.getRawParameterValue (ParamIDs::comp);
    pSync     = apvts.getRawParameterValue (ParamIDs::sync);
    pDivision = apvts.getRawParameterValue (ParamIDs::division);
    pStereo   = apvts.getRawParameterValue (ParamIDs::stereo);
}

APVTS::ParameterLayout MaudlinProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout layout;

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::volume, 1 }, "Volume", NormalisableRange<float> (0.0f, 1.0f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            const auto g = maudlin::Engine::volumeGain (v);
            return g <= 0.0 ? String ("-inf dB") : String (Decibels::gainToDecibels (g), 1) + " dB";
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::feed, 1 }, "Feed", NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::tone, 1 }, "Tone", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            if (std::abs (v) < 0.01f) return String ("Centre");
            return String (v < 0 ? "Bass " : "Treble ") + String (roundToInt (std::abs (v) * 100.0f)) + " %";
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));

    NormalisableRange<float> timeRange (50.0f, 500.0f);
    timeRange.setSkewForCentre (160.0f);
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::time, 1 }, "Time", timeRange, 250.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (
            [] (float v, int) { return String (v, 1) + " ms"; })));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::mod, 1 }, "Modulation", StringArray { "Off", "Light", "Heavy" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::comp, 1 }, "Compression", StringArray { "Light", "Heavy" }, 0));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { ParamIDs::sync, 1 }, "Tempo Sync", false));

    StringArray divisions;
    for (const auto& d : maudlin::kDivisions)
        divisions.add (d.name);
    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::division, 1 }, "Sync Division", divisions, maudlin::kDefaultDivision));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::stereo, 1 }, "Stereo Mode", StringArray { "Linked", "Wide", "Ping-Pong" }, 0));

    return layout;
}

bool MaudlinProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    // Mono->mono, mono->stereo, stereo->stereo.
    return in.size() <= out.size();
}

void MaudlinProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void MaudlinProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
    {
        if (numIn == 1)
            buffer.copyFrom (ch, 0, buffer, 0, 0, n); // mono in, stereo out
        else
            buffer.clear (ch, 0, n);
    }

    maudlin::Params p;
    p.volume = pVolume->load();
    p.feed = pFeed->load();
    p.tone = pTone->load();
    p.mix = pMix->load();
    p.mod = (maudlin::ModDepth) juce::jlimit (0, 2, (int) pMod->load());
    p.heavyComp = pComp->load() > 0.5f;
    p.stereo = (maudlin::StereoMode) juce::jlimit (0, 2, (int) pStereo->load());

    if (pSync->load() > 0.5f)
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    if (*bpm > 1.0)
                        lastBpm = *bpm;

        const int div = juce::jlimit (0, maudlin::kNumDivisions - 1, (int) pDivision->load());
        p.timeMs = maudlin::syncedDelayMs (lastBpm, maudlin::kDivisions[div].beats);
    }
    else
    {
        p.timeMs = pTime->load();
    }

    float* left = buffer.getWritePointer (0);
    float* right = numOut > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (left, right, n, p);

    currentDelayMs.store ((float) p.timeMs);
    currentClockHz.store ((float) engine.getClockHz (0));
}

void MaudlinProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MaudlinProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MaudlinProcessor::createEditor()
{
    return new MaudlinEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MaudlinProcessor();
}
