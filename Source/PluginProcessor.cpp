#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
ArpFilterProcessor::ArpFilterProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ARP_FILTER", createLayout())
{
    pInput  = apvts.getRawParameterValue ("input");
    pCutoff = apvts.getRawParameterValue ("cutoff");
    pReso   = apvts.getRawParameterValue ("resonance");
    pOutput = apvts.getRawParameterValue ("output");
    pType   = apvts.getRawParameterValue ("type");
    pSlope  = apvts.getRawParameterValue ("slope");
    pPower  = apvts.getRawParameterValue ("power");
    pMix    = apvts.getRawParameterValue ("mix");
    pClip   = apvts.getRawParameterValue ("clip");
}

juce::AudioProcessorValueTreeState::ParameterLayout ArpFilterProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto dbText = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    auto hzText = [] (float v, int)
    {
        return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                            : String ((int) std::round (v)) + " Hz";
    };

    NormalisableRange<float> cutRange (20.0f, 20000.0f, 0.0f);
    cutRange.setSkewForCentre (632.46f); // centre géométrique : course logarithmique

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input",
                    NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "cutoff", 1 }, "Cutoff",
                    cutRange, 1000.0f,
                    AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hzText)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "resonance", 1 }, "Resonance",
                    NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f,
                    AudioParameterFloatAttributes().withLabel ("%")
                        .withStringFromValueFunction ([] (float v, int) { return String ((int) std::round (v)) + " %"; })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                    AudioParameterFloatAttributes().withLabel ("%")
                        .withStringFromValueFunction ([] (float v, int) { return String ((int) std::round (v)) + " %"; })));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                    NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "type", 1 }, "Type",
                    StringArray { "Low Pass", "High Pass", "Band Pass", "Notch" }, 0));

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "slope", 1 }, "Slope",
                    StringArray { "12 dB/oct", "24 dB/oct" }, 1));

    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "power", 1 }, "Power", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "clip", 1 }, "Clipper", true));

    return { p.begin(), p.end() };
}

bool ArpFilterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

//==============================================================================
void ArpFilterProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;

    sCutoff.reset (sr, 0.03);
    sReso.reset   (sr, 0.03);
    sInGain.reset (sr, 0.05);
    sOutGain.reset(sr, 0.05);
    sPower.reset  (sr, 0.02);
    sMix.reset    (sr, 0.03);
    sClip.reset   (sr, 0.02);
    for (auto* s : { &sMixLP, &sMixBP, &sMixHP, &sComp, &sSlope24 })
        s->reset (sr, 0.02);

    sCutoff.setCurrentAndTargetValue (pCutoff->load());
    sReso.setCurrentAndTargetValue (pReso->load() * 0.01f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pInput->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sMix.setCurrentAndTargetValue (pMix->load() * 0.01f);
    sClip.setCurrentAndTargetValue (pClip->load() > 0.5f ? 1.0f : 0.0f);

    const int type = (int) pType->load();
    sMixLP.setCurrentAndTargetValue (type == 0 || type == 3 ? 1.0f : 0.0f);
    sMixBP.setCurrentAndTargetValue (type == 2 ? 1.0f : 0.0f);
    sMixHP.setCurrentAndTargetValue (type == 1 || type == 3 ? 1.0f : 0.0f);
    sComp.setCurrentAndTargetValue  (type <= 1 ? 1.0f : 0.0f);
    sSlope24.setCurrentAndTargetValue ((int) pSlope->load() == 1 ? 1.0f : 0.0f);

    for (int c = 0; c < 2; ++c)
    {
        st12[c].reset(); st24a[c].reset(); st24b[c].reset();
        vuStateIn[c] = vuStateOut[c] = 0.0f;
    }

    vuCoef = 1.0f - std::exp (-1.0f / (0.12f * (float) sr)); // intégration type VU
}

void ArpFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (2, getTotalNumInputChannels());
    const int n     = buffer.getNumSamples();
    for (int c = numCh; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (numCh == 0) return;

    // Cibles des lissages
    sCutoff.setTargetValue (pCutoff->load());
    sReso.setTargetValue (pReso->load() * 0.01f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pInput->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sMix.setTargetValue (pMix->load() * 0.01f);
    sClip.setTargetValue (pClip->load() > 0.5f ? 1.0f : 0.0f);

    const int type = (int) pType->load();
    sMixLP.setTargetValue (type == 0 || type == 3 ? 1.0f : 0.0f);
    sMixBP.setTargetValue (type == 2 ? 1.0f : 0.0f);
    sMixHP.setTargetValue (type == 1 || type == 3 ? 1.0f : 0.0f);
    sComp.setTargetValue  (type <= 1 ? 1.0f : 0.0f);
    sSlope24.setTargetValue ((int) pSlope->load() == 1 ? 1.0f : 0.0f);

    float* ch[2] = { buffer.getWritePointer (0),
                     numCh > 1 ? buffer.getWritePointer (1) : nullptr };

    constexpr float q12Min = 0.70710678f;   // Butterworth 2e ordre
    constexpr float q24a   = 0.54119610f;   // Butterworth 4e ordre, étage 1
    constexpr float q24bMin= 1.30656296f;   // Butterworth 4e ordre, étage 2
    constexpr float qMax   = 25.0f;         // résonance forte mais sans auto-oscillation
    const float k24a = 1.0f / q24a;
    const float maxFc = 0.45f * (float) sr;
    const float ceiling = juce::Decibels::decibelsToGain (-0.3f);   // plafond du clipper
    bool clipped = false;

    float peakIn[2]  { 0.0f, 0.0f };
    float peakOut[2] { 0.0f, 0.0f };

    for (int i = 0; i < n; ++i)
    {
        const float fc  = juce::jmin (sCutoff.getNextValue(), maxFc);
        const float g   = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        const float rr  = std::pow (juce::jlimit (0.0f, 1.0f, sReso.getNextValue()), 1.2f);

        const float q12  = q12Min  * std::pow (qMax / q12Min,  rr);
        const float q24b = q24bMin * std::pow (qMax / q24bMin, rr);
        const float k12 = 1.0f / q12, k24b = 1.0f / q24b;

        auto coefs = [g] (float k, float& a1, float& a2, float& a3)
        {
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        };
        float a1_12, a2_12, a3_12, a1_a, a2_a, a3_a, a1_b, a2_b, a3_b;
        coefs (k12,  a1_12, a2_12, a3_12);
        coefs (k24a, a1_a,  a2_a,  a3_a);
        coefs (k24b, a1_b,  a2_b,  a3_b);

        const float mL = sMixLP.getNextValue();
        const float mB = sMixBP.getNextValue();
        const float mH = sMixHP.getNextValue();
        const float wC = sComp.getNextValue();
        const float s24 = sSlope24.getNextValue();

        // Compensation de niveau de la résonance (LP / HP uniquement)
        const float comp12 = 1.0f + wC * (std::pow (q12Min  / q12, 0.4f)  - 1.0f);
        const float comp24 = 1.0f + wC * (std::pow (q24bMin / q24b, 0.4f) - 1.0f);

        const float inG  = sInGain.getNextValue();
        const float outG = sOutGain.getNextValue();
        const float pw   = sPower.getNextValue();
        const float mix  = sMix.getNextValue();
        const float cl   = sClip.getNextValue();

        for (int c = 0; c < numCh; ++c)
        {
            const float dry = ch[c][i];
            const float x = dry * inG;

            float lp, bp, hp;

            st12[c].process (x, a1_12, a2_12, a3_12, k12, lp, bp, hp);
            const float y12 = (mL * lp + mB * k12 * bp + mH * hp) * comp12;

            st24a[c].process (x, a1_a, a2_a, a3_a, k24a, lp, bp, hp);
            const float mid = mL * lp + mB * k24a * bp + mH * hp;
            st24b[c].process (mid, a1_b, a2_b, a3_b, k24b, lp, bp, hp);
            const float y24 = (mL * lp + mB * k24b * bp + mH * hp) * comp24;

            // Chaîne : INPUT -> FILTRE -> MIX (dry/wet) -> OUTPUT -> CLIPPER
            const float filt = y12 + s24 * (y24 - y12);
            const float mixed = (x + mix * (filt - x)) * outG;
            const float hard  = juce::jlimit (-ceiling, ceiling, mixed);
            if (cl > 0.5f && hard != mixed) clipped = true;
            const float wet = mixed + cl * (hard - mixed);
            const float y   = dry + pw * (wet - dry);
            ch[c][i] = y;

            // VU : entrée (après gain d'entrée) / sortie (fin de chaîne)
            const float xm = pw > 0.5f ? x : dry;
            vuStateIn[c]  += vuCoef * (xm * xm - vuStateIn[c]);
            vuStateOut[c] += vuCoef * (y * y - vuStateOut[c]);
            peakIn[c]  = juce::jmax (peakIn[c],  std::abs (xm));
            peakOut[c] = juce::jmax (peakOut[c], std::abs (y));
        }
    }

    if (numCh == 1)
    {
        vuStateIn[1] = vuStateIn[0];  vuStateOut[1] = vuStateOut[0];
        peakIn[1] = peakIn[0];        peakOut[1] = peakOut[0];
    }

    if (clipped && pPower->load() > 0.5f)
        clipHit.store (true);

    for (int c = 0; c < 2; ++c)
    {
        vuIn[c].store  (std::sqrt (vuStateIn[c]));
        vuOut[c].store (std::sqrt (vuStateOut[c]));
        storeMax (pkIn[c],  peakIn[c]);
        storeMax (pkOut[c], peakOut[c]);
    }
}

//==============================================================================
void ArpFilterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ArpFilterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ArpFilterProcessor::createEditor()
{
    return new ArpFilterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ArpFilterProcessor();
}
