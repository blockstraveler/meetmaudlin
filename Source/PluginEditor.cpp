#include "PluginEditor.h"

namespace
{
    const juce::Colour ink      { 0xff1d1d1f };
    const juce::Colour inkSoft  { 0xff4a4a4f };
    const juce::Colour metalHi  { 0xffd9d9d6 };
    const juce::Colour metalLo  { 0xffa9a9a6 };
    const juce::Colour ledOn    { 0xffff3b2f };

    constexpr int kWidth = 600;
    constexpr int kHeight = 440;

    juce::Font labelFont (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain))
            .withExtraKerningFactor (0.35f);
    }

    juce::Rectangle<int> square (int cx, int cy, int r) { return { cx - r, cy - r, 2 * r, 2 * r }; }
}

//==============================================================================
PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::ComboBox::outlineColourId, ink);
    setColour (juce::ComboBox::arrowColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, metalHi);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ink);
    setColour (juce::PopupMenu::highlightedTextColourId, metalHi);
    setColour (juce::Slider::textBoxTextColourId, ink);
}

void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    using namespace juce;
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float alpha = s.isEnabled() ? 1.0f : 0.45f;

    // Drop shadow.
    g.setColour (Colours::black.withAlpha (0.35f * alpha));
    g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c.translated (0, r * 0.09f)));

    // Knob body with a knurled skirt.
    const auto body = Rectangle<float> (2 * r * 0.94f, 2 * r * 0.94f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3e).withMultipliedAlpha (alpha), c.x - r, c.y - r,
                                       Colour (0xff0e0e10).withMultipliedAlpha (alpha), c.x + r, c.y + r, false));
    g.fillEllipse (body);
    g.setColour (Colours::black.withAlpha (0.5f * alpha));
    for (int i = 0; i < 48; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 48.0f;
        g.drawLine (c.x + std::sin (a) * r * 0.80f, c.y - std::cos (a) * r * 0.80f,
                    c.x + std::sin (a) * r * 0.93f, c.y - std::cos (a) * r * 0.93f, 1.0f);
    }
    g.setColour (Colours::black.withAlpha (0.8f * alpha));
    g.drawEllipse (body, 1.2f);

    // Cap highlight.
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f * alpha), c.x, c.y - r * 0.7f,
                                       Colours::transparentWhite, c.x, c.y + r * 0.2f, false));
    g.fillEllipse (Rectangle<float> (2 * r * 0.70f, 2 * r * 0.70f).withCentre (c));

    // Pointer line.
    Path line;
    line.addRoundedRectangle (-r * 0.035f, -r * 0.9f, r * 0.07f, r * 0.48f, r * 0.03f);
    line.applyTransform (AffineTransform::rotation (angle).translated (c));
    g.setColour (Colour (0xffeeeeea).withAlpha (alpha));
    g.fillPath (line);
}

void PedalLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float,
                                         float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    using namespace juce;
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c = b.getCentre();
    const float nut = jmin (b.getWidth() * 0.5f, b.getHeight() * 0.3f) * 0.8f;

    // Hex nut.
    Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = MathConstants<float>::pi / 3.0f * (float) i;
        const Point<float> p (c.x + nut * std::cos (a), c.y + nut * std::sin (a));
        i == 0 ? hex.startNewSubPath (p) : hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xffe8e8e8), c.x - nut, c.y - nut,
                                       Colour (0xff8a8a8a), c.x + nut, c.y + nut, false));
    g.fillPath (hex);
    g.setColour (inkSoft);
    g.strokePath (hex, PathStrokeType (1.0f));
    g.setColour (Colour (0xff2b2b2b));
    g.fillEllipse (Rectangle<float> (nut * 0.9f, nut * 0.9f).withCentre (c));

    // Bat lever: -1 = down, 0 = centre, +1 = up.
    const double range = s.getMaximum() - s.getMinimum();
    const float norm = range > 0 ? (float) ((s.getValue() - s.getMinimum()) / range) : 0.0f;
    const float dir = norm * 2.0f - 1.0f;
    const float len = b.getHeight() * 0.36f;
    const Point<float> tipPt (c.x, c.y - dir * len);

    if (std::abs (dir) < 0.01f)
    {
        g.setGradientFill (ColourGradient (Colours::white, c.x - 3, c.y - 3, Colour (0xff9a9a9a), c.x + 4, c.y + 4, false));
        g.fillEllipse (Rectangle<float> (nut * 0.75f, nut * 0.75f).withCentre (c));
    }
    else
    {
        Path bat;
        bat.startNewSubPath (c);
        bat.lineTo (tipPt);
        g.setColour (Colour (0xffc8c8c8));
        g.strokePath (bat, PathStrokeType (nut * 0.45f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::black.withAlpha (0.35f));
        g.strokePath (bat, PathStrokeType (1.0f));
        g.setGradientFill (ColourGradient (Colours::white, tipPt.x - 3, tipPt.y - 3, Colour (0xff8f8f8f), tipPt.x + 4, tipPt.y + 4, false));
        g.fillEllipse (Rectangle<float> (nut * 0.8f, nut * 0.8f).withCentre (tipPt));
        g.setColour (Colours::black.withAlpha (0.4f));
        g.drawEllipse (Rectangle<float> (nut * 0.8f, nut * 0.8f).withCentre (tipPt), 0.8f);
    }
}

void PedalLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    using namespace juce;
    auto area = b.getLocalBounds().toFloat();
    const auto led = area.removeFromLeft (area.getHeight()).reduced (area.getHeight() * 0.28f);
    const bool on = b.getToggleState();

    if (on)
    {
        g.setColour (ledOn.withAlpha (0.35f));
        g.fillEllipse (led.expanded (3.0f));
    }
    g.setColour (on ? ledOn : Colour (0xff5a1612));
    g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (led, 1.0f);

    g.setColour (highlighted ? Colours::black : ink);
    g.setFont (labelFont (12.0f));
    g.drawText (b.getButtonText(), area.withTrimmedLeft (6.0f), Justification::centredLeft);
}

void PedalLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int,
                                     juce::ComboBox& box)
{
    using namespace juce;
    const float alpha = box.isEnabled() ? 1.0f : 0.4f;
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (ink.withAlpha (alpha));
    g.drawRoundedRectangle (r, 3.0f, 1.2f);

    Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.fillPath (arrow);
}

juce::Font PedalLookAndFeel::getComboBoxFont (juce::ComboBox&) { return labelFont (12.0f); }
juce::Font PedalLookAndFeel::getPopupMenuFont() { return labelFont (13.0f, false); }

//==============================================================================
ToggleSwitch::ToggleSwitch()
{
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ToggleSwitch::mouseDown (const juce::MouseEvent& e)
{
    const double step = 1.0;
    const double v = getValue() + (e.position.y < (float) getHeight() * 0.5f ? step : -step);
    setValue (juce::jlimit (getMinimum(), getMaximum(), v), juce::sendNotificationSync);
}

//==============================================================================
MaudlinEditor::MaudlinEditor (MaudlinProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    auto& st = proc.apvts;
    auto setupKnob = [this] (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::degreesToRadians (-145.0f), juce::degreesToRadians (145.0f), true);
        s.setPopupDisplayEnabled (true, true, this);
        s.setMouseDragSensitivity (220);
        addAndMakeVisible (s);
    };

    for (auto* s : { &volume, &feed, &tone, &mix, &time })
        setupKnob (*s);
    tone.setDoubleClickReturnValue (true, 0.0);

    addAndMakeVisible (modSwitch);
    addAndMakeVisible (compSwitch);
    addAndMakeVisible (syncButton);
    addAndMakeVisible (division);
    addAndMakeVisible (stereoMode);

    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (st.getParameter (ParamIDs::division)))
        division.addItemList (param->choices, 1);
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (st.getParameter (ParamIDs::stereo)))
        stereoMode.addItemList (param->choices, 1);
    division.setJustificationType (juce::Justification::centred);
    stereoMode.setJustificationType (juce::Justification::centred);
    division.setTooltip ("Note value for tempo sync");
    stereoMode.setTooltip ("Linked: two matched delays. Wide: independent modulation per side. "
                           "Ping-Pong: repeats bounce left/right.");

    aVolume = std::make_unique<SliderAttachment> (st, ParamIDs::volume, volume);
    aFeed   = std::make_unique<SliderAttachment> (st, ParamIDs::feed, feed);
    aTone   = std::make_unique<SliderAttachment> (st, ParamIDs::tone, tone);
    aMix    = std::make_unique<SliderAttachment> (st, ParamIDs::mix, mix);
    aTime   = std::make_unique<SliderAttachment> (st, ParamIDs::time, time);
    aMod    = std::make_unique<SliderAttachment> (st, ParamIDs::mod, modSwitch);
    aComp   = std::make_unique<SliderAttachment> (st, ParamIDs::comp, compSwitch);
    aSync   = std::make_unique<ButtonAttachment> (st, ParamIDs::sync, syncButton);
    aDivision = std::make_unique<ComboAttachment> (st, ParamIDs::division, division);
    aStereo   = std::make_unique<ComboAttachment> (st, ParamIDs::stereo, stereoMode);

    syncButton.onStateChange = [this] { updateSyncState(); };
    updateSyncState();

    setSize (kWidth, kHeight);
    timerCallback();
    startTimerHz (15);
}

MaudlinEditor::~MaudlinEditor()
{
    setLookAndFeel (nullptr);
}

void MaudlinEditor::updateSyncState()
{
    const bool synced = syncButton.getToggleState();
    time.setEnabled (! synced);
    division.setEnabled (synced);
}

void MaudlinEditor::timerCallback()
{
    const float ms = proc.currentDelayMs.load();
    const float clk = proc.currentClockHz.load();
    auto text = juce::String (ms, 1) + " ms   " + juce::String (clk / 1000.0f, 2) + " kHz clk";
    if (text != readout)
    {
        readout = text;
        repaint (370, 250, 200, 24);
    }
}

void MaudlinEditor::resized()
{
    volume.setBounds (square (110, 118, 44));
    feed.setBounds (square (232, 118, 44));
    tone.setBounds (square (110, 240, 44));
    mix.setBounds (square (232, 240, 44));
    time.setBounds (square (468, 150, 72));

    modSwitch.setBounds (316, 80, 44, 70);
    compSwitch.setBounds (316, 206, 44, 70);

    syncButton.setBounds (232, 360, 80, 24);
    division.setBounds (316, 360, 78, 24);
    stereoMode.setBounds (430, 360, 120, 24);
}

void MaudlinEditor::paint (juce::Graphics& g)
{
    using namespace juce;

    g.fillAll (Colour (0xff141416));

    // Enclosure: brushed aluminium.
    const auto box = getLocalBounds().toFloat().reduced (10.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (box.translated (0, 3), 16.0f);
    g.setGradientFill (ColourGradient (metalHi, box.getX(), box.getY(), metalLo, box.getRight(), box.getBottom(), false));
    g.fillRoundedRectangle (box, 16.0f);

    {
        Graphics::ScopedSaveState save (g);
        Path clip;
        clip.addRoundedRectangle (box, 16.0f);
        g.reduceClipRegion (clip);
        Random rng (42);
        for (float yy = box.getY(); yy < box.getBottom(); yy += 1.0f)
        {
            g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.025f + 0.03f * rng.nextFloat()));
            g.drawHorizontalLine ((int) yy, box.getX(), box.getRight());
        }
    }
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (box, 16.0f, 1.5f);
    g.setColour (Colours::white.withAlpha (0.5f));
    g.drawRoundedRectangle (box.reduced (1.5f), 15.0f, 1.0f);

    // Knob legends.
    g.setColour (ink);
    g.setFont (labelFont (12.0f));
    auto legend = [&g] (const String& t, Rectangle<int> knob)
    {
        g.drawText (t, knob.getX() - 30, knob.getBottom() + 2, knob.getWidth() + 60, 16, Justification::centred);
    };
    legend ("VOLUME", volume.getBounds());
    legend ("FEED", feed.getBounds());
    legend ("TONE", tone.getBounds());
    legend ("MIX", mix.getBounds());
    legend ("TIME", time.getBounds().translated (0, -2));

    // Toggle legends, as on the pedal: M (0 / 1 / 2) and C (0 / 1).
    auto switchLegend = [&g] (const String& name, Rectangle<int> b, bool threeWay)
    {
        g.setFont (labelFont (13.0f));
        g.drawText (name, b.getX() - 22, b.getCentreY() - 8, 18, 16, Justification::centredRight);
        g.setFont (labelFont (11.0f));
        g.drawText (threeWay ? "2" : "1", b.getX(), b.getY() - 14, b.getWidth(), 14, Justification::centred);
        g.drawText ("0", b.getX(), b.getBottom(), b.getWidth(), 14, Justification::centred);
        if (threeWay)
            g.drawText ("1", b.getRight() + 2, b.getCentreY() - 7, 14, 14, Justification::centredLeft);
    };
    switchLegend ("M", modSwitch.getBounds(), true);
    switchLegend ("C", compSwitch.getBounds(), false);

    g.setFont (labelFont (9.0f, false));
    g.setColour (inkSoft);
    g.drawText ("MODULATION", modSwitch.getX() - 40, modSwitch.getBottom() + 14, modSwitch.getWidth() + 80, 12, Justification::centred);
    g.drawText ("COMPRESSION", compSwitch.getX() - 40, compSwitch.getBottom() + 14, compSwitch.getWidth() + 80, 12, Justification::centred);

    // Delay readout.
    g.setColour (ink);
    g.setFont (labelFont (11.0f, false));
    g.drawText (readout, 370, 250, 200, 24, Justification::centred);

    // Footer.
    g.setColour (ink.withAlpha (0.25f));
    g.drawHorizontalLine (338, 34.0f, (float) getWidth() - 34.0f);

    g.setColour (ink);
    g.setFont (labelFont (26.0f));
    g.drawText ("MAUDLIN", 34, 346, 200, 30, Justification::centredLeft);
    g.setFont (labelFont (10.0f, false));
    g.setColour (inkSoft);
    g.drawText ("MN3205 ANALOGUE DELAY", 34, 376, 200, 14, Justification::centredLeft);
    g.drawText ("STEREO", 430, 344, 120, 14, Justification::centred);
    g.drawText ("DIVISION", 316, 344, 78, 14, Justification::centred);

    // Footswitch-style screws in the corners.
    for (auto pt : { Point<float> (30, 30), Point<float> ((float) getWidth() - 30, 30),
                     Point<float> (30, (float) getHeight() - 30), Point<float> ((float) getWidth() - 30, (float) getHeight() - 30) })
    {
        const auto s = Rectangle<float> (9, 9).withCentre (pt);
        g.setColour (Colour (0xff8c8c8a));
        g.fillEllipse (s);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (s, 0.8f);
        g.drawLine (pt.x - 3, pt.y, pt.x + 3, pt.y, 1.0f);
    }
}
