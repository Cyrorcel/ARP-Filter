#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

//==============================================================================
// Filtre à variable d'état "zero-delay feedback" (topologie TPT, type analogique)
// Sorties LP / BP / HP calculées à partir des mêmes états : le changement de
// type se fait donc sans clic, par simple fondu des coefficients de mixage.
struct SvfStage
{
    float ic1 = 0.0f, ic2 = 0.0f;

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    inline void process (float v0, float a1, float a2, float a3, float k,
                         float& lp, float& bp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        bp = v1;
        hp = v0 - k * v1 - v2;
    }
};

//==============================================================================
class ArpFilterProcessor : public juce::AudioProcessor
{
public:
    ArpFilterProcessor();
    ~ArpFilterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ARP FILTER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Mesures pour les VU (lues par l'interface)
    std::atomic<float> vuIn[2]   { {0.0f}, {0.0f} };   // RMS (balistique VU 300 ms)
    std::atomic<float> vuOut[2]  { {0.0f}, {0.0f} };
    std::atomic<float> pkIn[2]   { {0.0f}, {0.0f} };   // crête depuis la dernière lecture
    std::atomic<float> pkOut[2]  { {0.0f}, {0.0f} };
    std::atomic<bool>  clipHit   { false };            // le clipper a travaillé

private:
    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load();
        while (v > cur && ! a.compare_exchange_weak (cur, v)) {}
    }

    std::atomic<float>* pInput  = nullptr;
    std::atomic<float>* pCutoff = nullptr;
    std::atomic<float>* pReso   = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pType   = nullptr;
    std::atomic<float>* pSlope  = nullptr;
    std::atomic<float>* pPower  = nullptr;
    std::atomic<float>* pMix    = nullptr;
    std::atomic<float>* pClip   = nullptr;

    double sr = 44100.0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> sCutoff;
    juce::SmoothedValue<float> sReso, sInGain, sOutGain, sPower, sMix, sClip;
    juce::SmoothedValue<float> sMixLP, sMixBP, sMixHP, sComp, sSlope24;

    SvfStage st12[2];          // chemin 12 dB/oct
    SvfStage st24a[2], st24b[2]; // chemin 24 dB/oct (deux étages)

    float vuStateIn[2]  { 0.0f, 0.0f };
    float vuStateOut[2] { 0.0f, 0.0f };
    float vuCoef = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpFilterProcessor)
};
