#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Tempo.h"

using APVTS = juce::AudioProcessorValueTreeState;

MaudlinProcessor::MaudlinProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          // The pedal's TRS CV jack: CV on the tip in external-control mode,
                          // effect-loop return in effect-loop mode.
                          .withInput ("CV / FX Return", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("FX Send", juce::AudioChannelSet::stereo(), false)),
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
    pCv       = apvts.getRawParameterValue (ParamIDs::cv);
    pCvSource = apvts.getRawParameterValue (ParamIDs::cvSource);
    for (int i = 0; i < 6; ++i)
        pDip[i] = apvts.getRawParameterValue (ParamIDs::dip[i]);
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

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::cv, 1 }, "CV / Expression", NormalisableRange<float> (0.0f, 1.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return String (v * 5.0f, 2) + " V"; })));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::cvSource, 1 }, "CV Source",
        StringArray { "Expression", "Sidechain CV", "Sidechain Envelope" }, 0));

    for (int i = 0; i < 6; ++i)
        layout.add (std::make_unique<AudioParameterBool> (
            ParameterID { ParamIDs::dip[i], 1 }, "DIP Switch " + String (i + 1), maudlin::kDefaultDips[i]));

    return layout;
}

bool MaudlinProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    auto monoOrStereo = [] (const juce::AudioChannelSet& s)
    { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };

    if (! monoOrStereo (out) || ! monoOrStereo (in))
        return false;
    // Mono->mono, mono->stereo, stereo->stereo.
    if (in.size() > out.size())
        return false;

    // Optional jack buses: disabled, mono or stereo.
    if (layouts.inputBuses.size() > 1)
        if (const auto& set = layouts.inputBuses.getReference (1); ! set.isDisabled() && ! monoOrStereo (set))
            return false;
    if (layouts.outputBuses.size() > 1)
        if (const auto& set = layouts.outputBuses.getReference (1); ! set.isDisabled() && ! monoOrStereo (set))
            return false;

    return true;
}

void MaudlinProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    returnScratch.setSize (2, juce::jmax (1, samplesPerBlock));
    cvEnvelope = 0.0;
    cvEnvAttack = std::exp (-1.0 / (0.005 * sampleRate));
    cvEnvRelease = std::exp (-1.0 / (0.150 * sampleRate));
}

void MaudlinProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const int numIn = mainIn.getNumChannels();
    const int numOut = mainOut.getNumChannels();

    for (int ch = numIn; ch < numOut; ++ch)
    {
        if (numIn == 1)
            mainOut.copyFrom (ch, 0, mainOut, 0, 0, n); // mono in, stereo out
        else
            mainOut.clear (ch, 0, n);
    }

    // CV jack / DIP switches.
    bool dips[6];
    for (int i = 0; i < 6; ++i)
        dips[i] = pDip[i]->load() > 0.5f;
    const auto jack = maudlin::decodeDips (dips);

    auto* jackInBus = getBus (true, 1);
    auto* jackOutBus = getBus (false, 1);
    const bool jackInEnabled = jackInBus != nullptr && jackInBus->isEnabled();
    const bool sendEnabled = jackOutBus != nullptr && jackOutBus->isEnabled();

    // Copy the jack input first: in JUCE the aux input and aux output share channels.
    int jackChannels = 0;
    if (jackInEnabled)
    {
        auto jackIn = getBusBuffer (buffer, true, 1);
        jackChannels = juce::jmin (2, jackIn.getNumChannels());
        if (returnScratch.getNumSamples() < n)
            returnScratch.setSize (2, n, false, false, true);
        for (int ch = 0; ch < jackChannels; ++ch)
            returnScratch.copyFrom (ch, 0, jackIn, ch, 0, n);
    }

    // CV value (0..1 = 0..5 V).
    double cv = 0.0;
    if (jack.mode == maudlin::JackMode::externalControl)
    {
        const int source = (int) pCvSource->load();
        if (source == 0 || ! jackInEnabled || jackChannels == 0)
        {
            cv = source == 0 ? (double) pCv->load() : 0.0;
        }
        else
        {
            // Tip = channel 0.
            const float* tip = returnScratch.getReadPointer (0);
            if (source == 1)
            {
                double sum = 0.0;
                for (int i = 0; i < n; ++i)
                    sum += tip[i];
                cv = n > 0 ? sum / n : 0.0; // DC-coupled CV, 1.0 full scale = 5 V
            }
            else
            {
                for (int i = 0; i < n; ++i)
                {
                    const double r = std::abs ((double) tip[i]);
                    const double c = r > cvEnvelope ? cvEnvAttack : cvEnvRelease;
                    cvEnvelope = c * cvEnvelope + (1.0 - c) * r;
                }
                cv = 2.0 * cvEnvelope;
            }
        }
        cv = juce::jlimit (0.0, 1.0, cv);
    }

    maudlin::Params p;
    p.volume = pVolume->load();
    p.tone = pTone->load();
    p.mix = pMix->load();
    p.mod = (maudlin::ModDepth) juce::jlimit (0, 2, (int) pMod->load());
    p.heavyComp = pComp->load() > 0.5f;
    p.stereo = (maudlin::StereoMode) juce::jlimit (0, 2, (int) pStereo->load());

    // Feed: CV is summed with the panel control.
    p.feed = pFeed->load();
    if (jack.cvToFeed)
        p.feed = maudlin::sumCv (p.feed, cv);

    if (pSync->load() > 0.5f)
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    if (*bpm > 1.0)
                        lastBpm = *bpm;

        // Synced: the host tempo owns the delay time, so CV -> TIME is ignored.
        const int div = juce::jlimit (0, maudlin::kNumDivisions - 1, (int) pDivision->load());
        p.timeMs = maudlin::syncedDelayMs (lastBpm, maudlin::kDivisions[div].beats);
    }
    else
    {
        p.timeMs = pTime->load();
        if (jack.cvToTime)
        {
            const auto& range = apvts.getParameterRange (ParamIDs::time);
            p.timeMs = range.convertFrom0to1 ((float) maudlin::sumCv (range.convertTo0to1 ((float) p.timeMs), cv));
        }
    }

    // Effect loop.
    maudlin::LoopIO loop;
    loop.active = jack.mode == maudlin::JackMode::effectLoop;
    if (loop.active && jackChannels > 0)
    {
        // Return = ring. A stereo jack bus carries L/R returns; a mono one feeds both lines.
        loop.returnL = returnScratch.getReadPointer (0);
        loop.returnR = jackChannels > 1 ? returnScratch.getReadPointer (1) : loop.returnL;
    }

    if (sendEnabled)
    {
        auto send = getBusBuffer (buffer, false, 1);
        send.clear();
        if (loop.active && send.getNumChannels() > 0)
        {
            loop.sendL = send.getWritePointer (0);
            loop.sendR = send.getNumChannels() > 1 ? send.getWritePointer (1) : nullptr;
        }
    }

    float* left = mainOut.getWritePointer (0);
    float* right = numOut > 1 ? mainOut.getWritePointer (1) : nullptr;
    engine.process (left, right, n, p, loop);

    currentDelayMs.store ((float) p.timeMs);
    currentClockHz.store ((float) engine.getClockHz (0));
    jackMode.store ((int) jack.mode);
    jackBusConnected.store (jack.mode == maudlin::JackMode::effectLoop ? (jackInEnabled && sendEnabled)
                                                                       : jackInEnabled);
    currentCv.store ((float) cv);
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
