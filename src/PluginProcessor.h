#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/GRCompressor.h"
#include "dsp/SpectrumSource.h"
#include "dsp/LoudnessMeter.h"

// Parameter IDs live in one place so the processor and editor never drift apart.
namespace ParamIDs
{
    // Global
    inline constexpr auto gain    = "gain";      // input gain
    inline constexpr auto bypass  = "bypass";
    inline constexpr auto outGain = "outGain";

    // EQ
    inline constexpr auto eqBypass = "eqBypass";
    inline constexpr auto hpfFreq  = "hpfFreq";
    inline constexpr auto lsFreq   = "lsFreq";
    inline constexpr auto lsGain   = "lsGain";
    inline constexpr auto p1Freq   = "p1Freq";
    inline constexpr auto p1Gain   = "p1Gain";
    inline constexpr auto p1Q      = "p1Q";
    inline constexpr auto p2Freq   = "p2Freq";
    inline constexpr auto p2Gain   = "p2Gain";
    inline constexpr auto p2Q      = "p2Q";
    inline constexpr auto hsFreq   = "hsFreq";
    inline constexpr auto hsGain   = "hsGain";

    // Compressor
    inline constexpr auto compBypass    = "compBypass";
    inline constexpr auto compThreshold = "compThreshold";
    inline constexpr auto compRatio     = "compRatio";
    inline constexpr auto compAttack    = "compAttack";
    inline constexpr auto compRelease   = "compRelease";
    inline constexpr auto compMakeup    = "compMakeup";

    // Reverb
    inline constexpr auto revBypass = "revBypass";
    inline constexpr auto revSize   = "revSize";
    inline constexpr auto revDamp   = "revDamp";
    inline constexpr auto revWidth  = "revWidth";
    inline constexpr auto revMix    = "revMix";

    // Master limiter
    inline constexpr auto limBypass    = "limBypass";
    inline constexpr auto limThreshold = "limThreshold";
    inline constexpr auto limRelease   = "limRelease";
}

class MyVST3Processor : public juce::AudioProcessor
{
public:
    MyVST3Processor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; } // reverb tail

    int getNumPrograms() override    { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Feeds the editor's spectrum analyser (UI thread pulls FFT blocks).
    SpectrumSource spectrum;

    // Read by the editor's meters on the UI timer thread.
    float getInLevel() const  { return inLevel.load(); }
    float getOutLevel() const { return outLevel.load(); }
    float getGainReductionDb() const { return grDisplay.load(); }
    float getMomentaryLufs() const { return loudness.getMomentaryLufs(); }

    // Sample audition: the Sample tab hands over a buffer that gets mixed
    // into the plugin's output until it has played through (or is stopped).
    void startAudition (juce::AudioBuffer<float>&& buffer, double bufferSampleRate);
    void stopAudition() { auditionActive.store (false); }
    bool isAuditioning() const { return auditionActive.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    float raw (const char* paramID) const { return apvts.getRawParameterValue (paramID)->load(); }
    bool isOn (const char* paramID) const { return raw (paramID) >= 0.5f; }

    void updateEqCoefficients (double sampleRate, bool force = false);

    using Band = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                juce::dsp::IIR::Coefficients<float>>;

    juce::dsp::Gain<float> inputGain, outputGain;
    Band hpf, lowShelf, peak1, peak2, highShelf;
    GRCompressor compressor;
    juce::dsp::Reverb reverb;
    juce::dsp::Limiter<float> limiter;
    LoudnessMeter loudness;

    void mixAudition (juce::AudioBuffer<float>& buffer);

    std::array<float, 11> lastEqParams {};
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, grDisplay { 0.0f };

    juce::CriticalSection auditionLock;
    juce::AudioBuffer<float> auditionBuffer;
    double auditionSampleRate = 44100.0, auditionPosition = 0.0;
    std::atomic<bool> auditionActive { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MyVST3Processor)
};
