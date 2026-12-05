#include "PluginEditor.h"

namespace
{
    // Strictly two colours.
    const juce::Colour black { 0xff000000 };
    const juce::Colour white { 0xffffffff };

    constexpr int kWidth = 600;
    constexpr int kHeight = 540;

    juce::Font labelFont (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain))
            .withExtraKerningFactor (0.35f);
    }

    juce::Rectangle<int> square (int cx, int cy, int r) { return { cx - r, cy - r, 2 * r, 2 * r }; }

    void strokeDashed (juce::Graphics& g, const juce::Path& p, float thickness)
    {
        juce::Path dashed;
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType (thickness).createDashedStroke (dashed, p, dashes, 2);
        g.fillPath (dashed);
    }
}

//==============================================================================
PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, white);
    setColour (juce::ComboBox::textColourId, black);
    setColour (juce::ComboBox::outlineColourId, black);
    setColour (juce::ComboBox::arrowColourId, black);
    setColour (juce::PopupMenu::backgroundColourId, white);
    setColour (juce::PopupMenu::textColourId, black);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, black);
    setColour (juce::PopupMenu::highlightedTextColourId, white);
    setColour (juce::Slider::textBoxTextColourId, black);
    setColour (juce::BubbleComponent::backgroundColourId, white);
    setColour (juce::BubbleComponent::outlineColourId, black);
    setColour (juce::TooltipWindow::backgroundColourId, white);
    setColour (juce::TooltipWindow::textColourId, black);
    setColour (juce::TooltipWindow::outlineColourId, black);
}

void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    using namespace juce;
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool enabled = s.isEnabled();

    // Scale ticks around the knob.
    g.setColour (black);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        const float r0 = r * 0.97f, r1 = r * (i % 5 == 0 ? 1.10f : 1.04f);
        g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0,
                    c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.2f);
    }

    const auto body = Rectangle<float> (2 * r * 0.86f, 2 * r * 0.86f).withCentre (c);
    Path pointer;
    pointer.addRoundedRectangle (-r * 0.04f, -r * 0.80f, r * 0.08f, r * 0.42f, r * 0.04f);
    pointer.applyTransform (AffineTransform::rotation (angle).translated (c));

    if (enabled)
    {
        g.setColour (black);
        g.fillEllipse (body);
        g.setColour (white);
        g.drawEllipse (body.reduced (r * 0.10f), 1.0f); // cap edge
        g.fillPath (pointer);
    }
    else
    {
        // Disabled: outline only.
        g.setColour (black);
        Path outline;
        outline.addEllipse (body);
        strokeDashed (g, outline, 1.5f);
        g.fillPath (pointer);
    }
}

void PedalLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float,
                                         float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    using namespace juce;
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c = b.getCentre();
    const float nut = jmin (b.getWidth() * 0.5f, b.getHeight() * 0.3f) * 0.8f;

    // Hex nut, line-drawn.
    Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = MathConstants<float>::pi / 3.0f * (float) i;
        const Point<float> p (c.x + nut * std::cos (a), c.y + nut * std::sin (a));
        i == 0 ? hex.startNewSubPath (p) : hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (white);
    g.fillPath (hex);
    g.setColour (black);
    g.strokePath (hex, PathStrokeType (1.5f));
    g.fillEllipse (Rectangle<float> (nut * 0.9f, nut * 0.9f).withCentre (c));

    // Bat lever: -1 = down, 0 = centre, +1 = up.
    const double range = s.getMaximum() - s.getMinimum();
    const float norm = range > 0 ? (float) ((s.getValue() - s.getMinimum()) / range) : 0.0f;
    const float dir = norm * 2.0f - 1.0f;
    const float len = b.getHeight() * 0.36f;
    const Point<float> tipPt (c.x, c.y - dir * len);
    const float head = nut * 0.85f;

    if (std::abs (dir) > 0.01f)
    {
        Path bat;
        bat.startNewSubPath (c);
        bat.lineTo (tipPt);
        g.setColour (black);
        g.strokePath (bat, PathStrokeType (nut * 0.45f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (black);
    g.fillEllipse (Rectangle<float> (head, head).withCentre (tipPt));
    g.setColour (white);
    g.fillEllipse (Rectangle<float> (head * 0.4f, head * 0.4f).withCentre (tipPt.translated (-head * 0.12f, -head * 0.12f)));
}

void PedalLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    using namespace juce;
    auto area = b.getLocalBounds().toFloat();
    const auto led = area.removeFromLeft (area.getHeight()).reduced (area.getHeight() * 0.25f);
    const bool on = b.getToggleState();

    g.setColour (black);
    if (on)
    {
        g.fillEllipse (led);
        g.drawEllipse (led.expanded (3.0f), 1.0f); // "lit" ring
    }
    else
    {
        g.drawEllipse (led, 1.5f);
    }

    g.setFont (labelFont (12.0f));
    g.drawText (b.getButtonText(), area.withTrimmedLeft (6.0f), Justification::centredLeft);
    if (highlighted)
        g.drawHorizontalLine ((int) area.getBottom() - 3, area.getX() + 6.0f, area.getRight() - 8.0f);
}

void PedalLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int,
                                     juce::ComboBox& box)
{
    using namespace juce;
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.75f);
    g.setColour (white);
    g.fillRect (r);
    g.setColour (black);
    if (box.isEnabled())
    {
        g.drawRect (r, 1.5f);
    }
    else
    {
        Path outline;
        outline.addRectangle (r);
        strokeDashed (g, outline, 1.0f);
    }

    Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.fillPath (arrow);
}

void PedalLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    // Like the default, but never greyed out when disabled: everything is black or white.
    g.fillAll (label.findColour (juce::Label::backgroundColourId));
    if (! label.isBeingEdited())
    {
        g.setColour (label.findColour (juce::Label::textColourId).withAlpha (1.0f));
        g.setFont (getLabelFont (label));
        const auto area = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
        g.drawFittedText (label.getText(), area, label.getJustificationType(),
                          juce::jmax (1, (int) ((float) area.getHeight() / getLabelFont (label).getHeight())),
                          label.getMinimumHorizontalScale());
    }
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
void DipSwitch::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto slot = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
    g.setColour (white);
    g.fillRect (slot);
    g.setColour (black);
    g.drawRect (slot, highlighted ? 2.0f : 1.2f);
    auto actuator = slot.reduced (3.0f);
    actuator = getToggleState() ? actuator.removeFromTop (actuator.getHeight() * 0.5f)
                                : actuator.removeFromBottom (actuator.getHeight() * 0.5f);
    g.fillRect (actuator);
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

    // CV jack programmer.
    for (int i = 0; i < 6; ++i)
    {
        addAndMakeVisible (dips[i]);
        dips[i].setTooltip ("DIP switch " + juce::String (i + 1));
        aDips[i] = std::make_unique<ButtonAttachment> (st, ParamIDs::dip[i], dips[i]);
        dips[i].onStateChange = [this] { updateJackState(); };
    }
    setupKnob (cvKnob);
    cvKnob.setTooltip ("Expression pedal / CV (0-5 V). Summed with FEED and/or TIME.");
    addAndMakeVisible (cvSource);
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (st.getParameter (ParamIDs::cvSource)))
        cvSource.addItemList (param->choices, 1);
    cvSource.setJustificationType (juce::Justification::centred);
    cvSource.setTooltip ("Expression: the CV knob (automate it or map a pedal). "
                         "Sidechain CV: DC level on the CV / FX Return input (1.0 = 5 V). "
                         "Sidechain Envelope: loudness of the sidechain input.");
    aCv = std::make_unique<SliderAttachment> (st, ParamIDs::cv, cvKnob);
    aCvSource = std::make_unique<ComboAttachment> (st, ParamIDs::cvSource, cvSource);
    cvSource.onChange = [this] { updateJackState(); };

    syncButton.onStateChange = [this] { updateSyncState(); };
    updateSyncState();
    updateJackState();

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

void MaudlinEditor::updateJackState()
{
    bool s[6];
    for (int i = 0; i < 6; ++i)
        s[i] = dips[i].getToggleState();
    const auto jack = maudlin::decodeDips (s);
    const bool ext = jack.mode == maudlin::JackMode::externalControl;
    cvSource.setEnabled (ext);
    cvKnob.setEnabled (ext && cvSource.getSelectedItemIndex() == 0);

    juce::String l1, l2;
    switch (jack.mode)
    {
        case maudlin::JackMode::externalControl:
            l1 = "EXTERNAL CONTROL";
            l2 = jack.cvToFeed && jack.cvToTime ? "CV > FEED + TIME"
               : jack.cvToFeed ? "CV > FEED"
               : jack.cvToTime ? "CV > TIME" : "CV > NOTHING";
            break;
        case maudlin::JackMode::effectLoop:
            l1 = "EFFECT LOOP";
            l2 = proc.jackBusConnected.load() ? "SEND / RETURN" : "CONNECT SEND+RETURN";
            break;
        case maudlin::JackMode::inactive:
            l1 = "JACK INACTIVE";
            l2 = "INVALID PROGRAM";
            break;
    }
    if (l1 != jackStatus1 || l2 != jackStatus2)
    {
        jackStatus1 = l1;
        jackStatus2 = l2;
        repaint (430, 438, 140, 60);
    }
}

void MaudlinEditor::timerCallback()
{
    updateJackState();

    const float ms = proc.currentDelayMs.load();
    const float clk = proc.currentClockHz.load();
    auto text = juce::String (ms, 1) + " ms   " + juce::String (clk / 1000.0f, 2) + " kHz clk";
    if (text != readout)
    {
        readout = text;
        repaint (376, 262, 188, 22);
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

    // Programmer panel: DIP block, CV knob, CV source.
    for (int i = 0; i < 6; ++i)
        dips[i].setBounds (54 + i * 20, 446, 18, 40);
    cvKnob.setBounds (square (222, 466, 26));
    cvSource.setBounds (276, 456, 140, 24);
}

void MaudlinEditor::paint (juce::Graphics& g)
{
    using namespace juce;

    g.fillAll (black);

    // Enclosure: white face, black keyline.
    const auto box = getLocalBounds().toFloat().reduced (10.0f);
    g.setColour (white);
    g.fillRoundedRectangle (box, 16.0f);
    g.setColour (black);
    g.drawRoundedRectangle (box.reduced (6.0f), 11.0f, 1.5f);

    // Knob legends.
    g.setFont (labelFont (12.0f));
    auto legend = [&g] (const String& t, Rectangle<int> knob)
    {
        g.drawText (t, knob.getX() - 30, knob.getBottom() + 4, knob.getWidth() + 60, 16, Justification::centred);
    };
    legend ("VOLUME", volume.getBounds());
    legend ("FEED", feed.getBounds());
    legend ("TONE", tone.getBounds());
    legend ("MIX", mix.getBounds());
    legend ("TIME", time.getBounds().translated (0, 2));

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
    g.drawText ("MODULATION", modSwitch.getX() - 40, modSwitch.getBottom() + 14, modSwitch.getWidth() + 80, 12, Justification::centred);
    g.drawText ("COMPRESSION", compSwitch.getX() - 40, compSwitch.getBottom() + 14, compSwitch.getWidth() + 80, 12, Justification::centred);

    // Delay readout in an inverted strip.
    const Rectangle<int> readoutBox (376, 262, 188, 22);
    g.fillRect (readoutBox);
    g.setColour (white);
    g.setFont (labelFont (11.0f, false).withExtraKerningFactor (0.12f));
    g.drawText (readout, readoutBox, Justification::centred);
    g.setColour (black);

    // Footer.
    g.fillRect (34, 337, getWidth() - 68, 2);

    g.setFont (labelFont (26.0f));
    g.drawText ("MAUDLIN", 34, 346, 200, 30, Justification::centredLeft);
    g.setFont (labelFont (10.0f, false));
    g.drawText ("MN3205 ANALOGUE DELAY", 34, 376, 200, 14, Justification::centredLeft);
    g.drawText ("STEREO", 430, 344, 120, 14, Justification::centred);
    g.drawText ("DIVISION", 316, 344, 78, 14, Justification::centred);

    // Programmer panel (the pedal's internal DIP switches + CV jack).
    g.fillRect (34, 404, getWidth() - 68, 1);
    g.setFont (labelFont (10.0f));
    g.drawText ("CV JACK PROGRAMMER", 34, 412, 300, 14, Justification::centredLeft);

    const Rectangle<int> dipBlock (46, 432, 132, 70);
    g.drawRect (dipBlock, 2);
    g.setFont (labelFont (8.0f, false));
    g.drawText ("ON", 54, 434, 30, 11, Justification::centredLeft);
    for (int i = 0; i < 6; ++i)
        g.drawText (String (i + 1), dips[i].getX(), 488, dips[i].getWidth(), 12, Justification::centred);

    g.setFont (labelFont (10.0f));
    g.drawText ("CV", cvKnob.getX() - 20, cvKnob.getBottom() + 2, cvKnob.getWidth() + 40, 14, Justification::centred);
    g.setFont (labelFont (9.0f, false));
    g.drawText ("CV SOURCE", cvSource.getX(), cvSource.getY() - 16, cvSource.getWidth(), 12, Justification::centred);

    const Rectangle<int> status (430, 446, 136, 40);
    g.drawRect (status, 1);
    g.setFont (labelFont (9.0f).withExtraKerningFactor (0.15f));
    g.drawText (jackStatus1, status.withHeight (20).translated (0, 2), Justification::centred);
    g.setFont (labelFont (9.0f, false).withExtraKerningFactor (0.15f));
    g.drawText (jackStatus2, status.withTrimmedTop (18), Justification::centred);

    // Corner screws.
    for (auto pt : { Point<float> (30, 30), Point<float> ((float) getWidth() - 30, 30),
                     Point<float> (30, (float) getHeight() - 30), Point<float> ((float) getWidth() - 30, (float) getHeight() - 30) })
    {
        const auto sc = Rectangle<float> (9, 9).withCentre (pt);
        g.drawEllipse (sc, 1.2f);
        g.drawLine (pt.x - 3, pt.y, pt.x + 3, pt.y, 1.2f);
    }
}
