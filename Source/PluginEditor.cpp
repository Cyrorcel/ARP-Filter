#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// LookAndFeel minimaliste
ArpLookAndFeel::ArpLookAndFeel()
{
    setColour (Slider::textBoxTextColourId,       ArpColours::text);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxOutlineColourId,    Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId,  ArpColours::accent.withAlpha (0.35f));
    setColour (Label::textColourId,               ArpColours::text);
    setColour (TextEditor::textColourId,          ArpColours::text);
    setColour (TextEditor::backgroundColourId,    ArpColours::panel);
    setColour (TextEditor::highlightColourId,     ArpColours::accent.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId,     ArpColours::accent);
}

void ArpLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h,
                                        float sliderPos, float, float,
                                        Slider::SliderStyle, Slider& s)
{
    const float cx     = (float) x + (float) w * 0.5f;
    const float top    = (float) y + 9.0f;
    const float bottom = (float) (y + h) - 9.0f;
    const bool  on     = s.isEnabled();

    // Graduations
    g.setColour (ArpColours::line);
    for (int i = 0; i <= 10; ++i)
    {
        const float ty = top + (bottom - top) * (float) i / 10.0f;
        const float len = (i % 5 == 0) ? 9.0f : 5.0f;
        g.drawLine (cx - 14.0f - len, ty, cx - 14.0f, ty, 1.0f);
        g.drawLine (cx + 14.0f, ty, cx + 14.0f + len, ty, 1.0f);
    }

    // Rail
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (cx - 2.5f, top, 5.0f, bottom - top, 2.5f);

    // Remplissage : depuis 0 dB pour les gains, depuis le bas sinon
    float from = bottom;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        from = jlimit (top, bottom, (float) s.getPositionOfValue (0.0));

    const float y1 = jmin (from, sliderPos), y2 = jmax (from, sliderPos);
    g.setColour (ArpColours::accent.withAlpha (on ? 0.9f : 0.3f));
    g.fillRoundedRectangle (cx - 1.5f, y1, 3.0f, y2 - y1, 1.5f);

    // Curseur
    const float tw = jmin ((float) w * 0.62f, 42.0f), th = 18.0f;
    Rectangle<float> thumb (cx - tw * 0.5f, sliderPos - th * 0.5f, tw, th);

    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (thumb.translated (0.0f, 2.0f), 3.0f);

    g.setGradientFill (ColourGradient (Colour (0xff4a5058), thumb.getX(), thumb.getY(),
                                       Colour (0xff2a2e33), thumb.getX(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 3.0f);
    g.setColour (Colour (0xff5d646d));
    g.drawRoundedRectangle (thumb.reduced (0.5f), 3.0f, 1.0f);

    g.setColour (on ? ArpColours::accent : ArpColours::textDim);
    g.fillRect (thumb.getX() + 5.0f, thumb.getCentreY() - 1.0f, thumb.getWidth() - 10.0f, 2.0f);
}

void ArpLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&,
                                            bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool lit = b.getToggleState();

    if (lit)
    {
        g.setColour (ArpColours::accent.withAlpha (0.18f));
        g.fillRoundedRectangle (r.expanded (2.0f), 5.0f);
        g.setColour (ArpColours::accent.withAlpha (down ? 0.75f : 0.92f));
        g.fillRoundedRectangle (r, 3.0f);
    }
    else
    {
        g.setColour (ArpColours::panel.brighter (highlighted ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (ArpColours::line.brighter (highlighted ? 0.3f : 0.0f));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
}

void ArpLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? ArpColours::bg : ArpColours::textDim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

Label* ArpLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (FontOptions (13.0f));
    l->setColour (Label::textColourId, ArpColours::text);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    return l;
}

//==============================================================================
// VU stéréo
void StereoMeter::setLevels (float rmsL, float rmsR, float peakL, float peakR)
{
    const float r[2] = { rmsL, rmsR };
    const float p[2] = { peakL, peakR };

    for (int c = 0; c < 2; ++c)
    {
        rms[c] = Decibels::gainToDecibels (r[c], -100.0f);
        const float pd = Decibels::gainToDecibels (p[c], -100.0f);

        if (pd >= hold[c]) { hold[c] = pd; holdCounter[c] = 45; }   // maintien 1,5 s
        else if (holdCounter[c] > 0) --holdCounter[c];
        else hold[c] = jmax (-100.0f, hold[c] - 0.8f);               // retombée ~24 dB/s
    }
    repaint();
}

float StereoMeter::dbToY (float db, Rectangle<float> a) const
{
    const float t = (jlimit (minDb, maxDb, db) - minDb) / (maxDb - minDb);
    return a.getBottom() - t * a.getHeight();
}

void StereoMeter::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float barW = 10.0f, gap = 4.0f, barsW = barW * 2.0f + gap;

    Rectangle<float> bars = scaleRight ? b.removeFromLeft (barsW) : b.removeFromRight (barsW);
    bars = bars.withTrimmedTop (9.0f).withTrimmedBottom (9.0f);
    auto scale = b.withTrimmedTop (9.0f).withTrimmedBottom (9.0f);

    // Échelle
    g.setFont (FontOptions (10.0f));
    for (float db : { 6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f })
    {
        const float y = dbToY (db, bars);
        g.setColour (db == 0.0f ? ArpColours::text : ArpColours::textDim);
        auto txt = (db > 0 ? "+" : "") + String ((int) db);
        if (scaleRight)
            g.drawText (txt, Rectangle<float> (scale.getX() + 4.0f, y - 6.0f, scale.getWidth() - 4.0f, 12.0f),
                        Justification::centredLeft);
        else
            g.drawText (txt, Rectangle<float> (scale.getX(), y - 6.0f, scale.getWidth() - 4.0f, 12.0f),
                        Justification::centredRight);
    }

    for (int c = 0; c < 2; ++c)
    {
        Rectangle<float> bar (bars.getX() + (float) c * (barW + gap), bars.getY(), barW, bars.getHeight());

        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (bar.expanded (1.0f), 2.0f);

        const float yTop = dbToY (rms[c], bar);
        if (yTop < bar.getBottom())
        {
            ColourGradient grad (Colour (0xffff4a3d), 0.0f, dbToY (maxDb, bar),
                                 ArpColours::accent.darker (0.3f), 0.0f, bar.getBottom(), false);
            grad.addColour ((maxDb - 0.0f)  / (maxDb - minDb), Colour (0xffff4a3d));
            grad.addColour ((maxDb + 0.5f)  / (maxDb - minDb), Colour (0xffffa63d));
            grad.addColour ((maxDb + 6.0f)  / (maxDb - minDb), Colour (0xffe6d84a));
            grad.addColour ((maxDb + 18.0f) / (maxDb - minDb), ArpColours::accent);
            g.setGradientFill (grad);
            g.fillRect (bar.withTop (yTop));
        }

        // Effet LED discret
        g.setColour (ArpColours::bg.withAlpha (0.6f));
        for (float ly = bar.getY() + 3.0f; ly < bar.getBottom(); ly += 3.0f)
            g.fillRect (bar.getX(), ly, barW, 1.0f);

        // Crête maintenue
        if (hold[c] > minDb)
        {
            const float py = dbToY (hold[c], bar);
            g.setColour (hold[c] >= 0.0f ? Colour (0xffff4a3d) : ArpColours::text);
            g.fillRect (bar.getX(), py - 1.0f, barW, 2.0f);
        }
    }

    // Repère 0 dB
    g.setColour (ArpColours::text.withAlpha (0.5f));
    const float y0 = dbToY (0.0f, bars);
    g.drawLine (bars.getX() - 2.0f, y0, bars.getRight() + 2.0f, y0, 1.0f);
}

//==============================================================================
// Éditeur
ArpFilterEditor::ArpFilterEditor (ArpFilterProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    setupFader (inSlider,  inLabel,  "INPUT");
    setupFader (cutSlider, cutLabel, "CUTOFF");
    setupFader (resSlider, resLabel, "RESONANCE");
    setupFader (mixSlider, mixLabel, "MIX");
    setupFader (outSlider, outLabel, "OUTPUT");

    inAtt  = std::make_unique<SA> (proc.apvts, "input",     inSlider);
    cutAtt = std::make_unique<SA> (proc.apvts, "cutoff",    cutSlider);
    resAtt = std::make_unique<SA> (proc.apvts, "resonance", resSlider);
    mixAtt = std::make_unique<SA> (proc.apvts, "mix",       mixSlider);
    outAtt = std::make_unique<SA> (proc.apvts, "output",    outSlider);

    // Double-clic = valeur par défaut
    inSlider.setDoubleClickReturnValue  (true, 0.0);
    cutSlider.setDoubleClickReturnValue (true, 1000.0);
    resSlider.setDoubleClickReturnValue (true, 20.0);
    mixSlider.setDoubleClickReturnValue (true, 100.0);
    outSlider.setDoubleClickReturnValue (true, 0.0);

    powerButton.setClickingTogglesState (true);
    addAndMakeVisible (powerButton);
    powerAtt = std::make_unique<BA> (proc.apvts, "power", powerButton);

    clipButton.setClickingTogglesState (true);
    addAndMakeVisible (clipButton);
    clipAtt = std::make_unique<BA> (proc.apvts, "clip", clipButton);

    for (int i = 0; i < 4; ++i)
    {
        addAndMakeVisible (typeButtons[i]);
        typeButtons[i].onClick = [this, i] { setChoice ("type", i); };
    }
    for (int i = 0; i < 2; ++i)
    {
        addAndMakeVisible (slopeButtons[i]);
        slopeButtons[i].onClick = [this, i] { setChoice ("slope", i); };
    }

    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    setSize (725, 430);
    timerCallback();
    startTimerHz (30);
}

ArpFilterEditor::~ArpFilterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ArpFilterEditor::setupFader (Slider& s, Label& l, const String& name)
{
    s.setSliderStyle (Slider::LinearVertical);
    s.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 22);
    s.setMouseDragSensitivity (300);
    s.setVelocityBasedMode (false);
    s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    s.setColour (Slider::textBoxTextColourId, ArpColours::text);
    addAndMakeVisible (s);

    l.setText (name, dontSendNotification);
    l.setJustificationType (Justification::centred);
    l.setFont (FontOptions (11.5f, Font::bold));
    l.setColour (Label::textColourId, ArpColours::textDim);
    addAndMakeVisible (l);
}

void ArpFilterEditor::setChoice (const String& paramId, int index)
{
    if (auto* param = proc.apvts.getParameter (paramId))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
        param->endChangeGesture();
    }
    timerCallback();
}

void ArpFilterEditor::timerCallback()
{
    const int type  = (int) proc.apvts.getRawParameterValue ("type")->load();
    const int slope = (int) proc.apvts.getRawParameterValue ("slope")->load();

    for (int i = 0; i < 4; ++i)
        typeButtons[i].setToggleState (i == type, dontSendNotification);
    for (int i = 0; i < 2; ++i)
        slopeButtons[i].setToggleState (i == slope, dontSendNotification);

    if (proc.clipHit.exchange (false)) clipLedFrames = 6;   // ~200 ms
    else if (clipLedFrames > 0) --clipLedFrames;
    repaint (getWidth() - 110, 22, 20, 16);

    inMeter.setLevels  (proc.vuIn[0].load(),  proc.vuIn[1].load(),
                        proc.pkIn[0].exchange (0.0f),  proc.pkIn[1].exchange (0.0f));
    outMeter.setLevels (proc.vuOut[0].load(), proc.vuOut[1].load(),
                        proc.pkOut[0].exchange (0.0f), proc.pkOut[1].exchange (0.0f));
}

void ArpFilterEditor::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    g.setGradientFill (ColourGradient (Colour (0xff1d2024), 0.0f, 0.0f,
                                       ArpColours::bg, 0.0f, b.getBottom(), false));
    g.fillAll();

    // En-tête
    g.setColour (ArpColours::line);
    g.fillRect (0.0f, 58.0f, b.getWidth(), 1.0f);

    g.setColour (ArpColours::text);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("ARP", 82, 16, 60, 28, Justification::centredLeft);
    g.setColour (ArpColours::text.withAlpha (0.75f));
    g.setFont (FontOptions (22.0f));
    g.drawText ("FILTER", 134, 16, 160, 28, Justification::centredLeft);

    // Témoin du clipper (s'allume quand il écrête)
    {
        Rectangle<float> led ((float) getWidth() - 104.0f, 25.0f, 9.0f, 9.0f);
        const bool active = clipButton.getToggleState() && clipLedFrames > 0;
        if (active)
        {
            g.setColour (Colour (0xffff4a3d).withAlpha (0.3f));
            g.fillEllipse (led.expanded (3.0f));
        }
        g.setColour (active ? Colour (0xffff4a3d) : Colour (0xff3a2a2a));
        g.fillEllipse (led);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (led, 1.0f);
    }

    // Panneau central des curseurs
    g.setColour (ArpColours::panel.withAlpha (0.7f));
    g.fillRoundedRectangle (100.0f, 116.0f, 525.0f, 298.0f, 6.0f);
    g.setColour (ArpColours::line);
    g.drawRoundedRectangle (100.5f, 116.5f, 524.0f, 297.0f, 6.0f, 1.0f);

    // Titres des VU
    g.setColour (ArpColours::textDim);
    g.setFont (FontOptions (11.5f, Font::bold));
    g.drawText ("IN",  20, 122, 26, 16, Justification::centred);
    g.drawText ("OUT", getWidth() - 46, 122, 26, 16, Justification::centred);
    g.setFont (FontOptions (9.5f));
    g.drawText ("L   R", 20, 386, 26, 14, Justification::centred);
    g.drawText ("L   R", getWidth() - 46, 386, 26, 14, Justification::centred);
}

void ArpFilterEditor::resized()
{
    powerButton.setBounds (20, 18, 48, 24);
    clipButton.setBounds (getWidth() - 88, 18, 68, 24);

    // Sélecteurs : type + pente
    const int bw = 62, bh = 24, gapB = 6, sbw = 54;
    const int totalW = 4 * bw + 3 * gapB + 22 + 2 * sbw + gapB;
    int x = (getWidth() - totalW) / 2;
    const int y = 74;
    for (auto& tb : typeButtons) { tb.setBounds (x, y, bw, bh); x += bw + gapB; }
    x += 22 - gapB;
    for (auto& sb : slopeButtons) { sb.setBounds (x, y, sbw, bh); x += sbw + gapB; }

    // VU
    inMeter.setBounds  (20, 140, 64, 244);
    outMeter.setBounds (getWidth() - 84, 140, 64, 244);

    // Curseurs
    Slider* sliders[] = { &inSlider, &cutSlider, &resSlider, &mixSlider, &outSlider };
    Label*  labels[]  = { &inLabel,  &cutLabel,  &resLabel,  &mixLabel,  &outLabel };
    const int colW = 105, x0 = 100;
    for (int i = 0; i < 5; ++i)
    {
        const int cx = x0 + i * colW;
        labels[i]->setBounds (cx, 122, colW, 16);
        sliders[i]->setBounds (cx + 10, 140, colW - 20, 266);
    }
}
