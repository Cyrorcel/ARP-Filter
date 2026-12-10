#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
namespace ArpColours
{
    const juce::Colour bg       { 0xff15171a };
    const juce::Colour panel    { 0xff1c1f23 };
    const juce::Colour line     { 0xff2c3036 };
    const juce::Colour text     { 0xffd9dde2 };
    const juce::Colour textDim  { 0xff7c838c };
    const juce::Colour accent   { 0xff46d3c4 };
}

//==============================================================================
class ArpLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ArpLookAndFeel();

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    juce::Label* createSliderTextBox (juce::Slider&) override;
};

//==============================================================================
class StereoMeter : public juce::Component
{
public:
    explicit StereoMeter (bool scaleOnRight) : scaleRight (scaleOnRight) {}

    void setLevels (float rmsL, float rmsR, float peakL, float peakR);
    void paint (juce::Graphics&) override;

private:
    float dbToY (float db, juce::Rectangle<float> area) const;

    bool scaleRight;
    float rms[2]   { -100.0f, -100.0f };
    float hold[2]  { -100.0f, -100.0f };
    int   holdCounter[2] { 0, 0 };

    static constexpr float minDb = -48.0f, maxDb = 6.0f;
};

//==============================================================================
class ArpFilterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ArpFilterEditor (ArpFilterProcessor&);
    ~ArpFilterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setChoice (const juce::String& paramId, int index);
    void setupFader (juce::Slider&, juce::Label&, const juce::String& name);

    ArpFilterProcessor& proc;
    ArpLookAndFeel lnf;

    juce::Slider inSlider, cutSlider, resSlider, mixSlider, outSlider;
    juce::Label  inLabel, cutLabel, resLabel, mixLabel, outLabel;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> inAtt, cutAtt, resAtt, mixAtt, outAtt;

    juce::TextButton powerButton { "ON" };
    std::unique_ptr<BA> powerAtt;

    juce::TextButton clipButton { "CLIP" };
    std::unique_ptr<BA> clipAtt;
    int clipLedFrames = 0;   // témoin d'activité du clipper

    juce::TextButton typeButtons[4]  { juce::TextButton ("LP"), juce::TextButton ("HP"),
                                       juce::TextButton ("BP"), juce::TextButton ("NOTCH") };
    juce::TextButton slopeButtons[2] { juce::TextButton ("12 dB"), juce::TextButton ("24 dB") };

    StereoMeter inMeter { true }, outMeter { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpFilterEditor)
};
