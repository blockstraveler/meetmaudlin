#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PedalLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh,
                       juce::ComboBox&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

// Mini toggle switch: click the upper half to move up a position, the lower half to move down.
class ToggleSwitch final : public juce::Slider
{
public:
    ToggleSwitch();
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override {}
    void mouseUp (const juce::MouseEvent&) override {}
};

// One microswitch of the internal DIP block (ON is up).
class DipSwitch final : public juce::ToggleButton
{
public:
    DipSwitch() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class MaudlinEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MaudlinEditor (MaudlinProcessor&);
    ~MaudlinEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateSyncState();

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    MaudlinProcessor& proc;
    PedalLookAndFeel lnf;

    juce::Slider volume, feed, tone, mix, time;
    ToggleSwitch modSwitch, compSwitch;
    juce::ToggleButton syncButton { "SYNC" };
    juce::ComboBox division, stereoMode;

    // CV jack programmer.
    DipSwitch dips[6];
    juce::Slider cvKnob;
    juce::ComboBox cvSource;

    std::unique_ptr<SliderAttachment> aVolume, aFeed, aTone, aMix, aTime, aMod, aComp;
    std::unique_ptr<ButtonAttachment> aSync;
    std::unique_ptr<ComboAttachment> aDivision, aStereo, aCvSource;
    std::unique_ptr<SliderAttachment> aCv;
    std::unique_ptr<ButtonAttachment> aDips[6];

    juce::String jackStatus1, jackStatus2;
    void updateJackState();

    juce::String readout;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MaudlinEditor)
};
