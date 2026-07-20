#include "PluginProcessor.h"
#include "PluginEditor.h"

MyVST3Processor::MyVST3Processor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout MyVST3Processor::createParameterLayout()
{
    using FloatParam = juce::AudioParameterFloat;
    using BoolParam  = juce::AudioParameterBool;
    using Attr       = juce::AudioParameterFloatAttributes;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const juce::String& name,
                               juce::NormalisableRange<float> range, float def,
                               const juce::String& unit)
    {
        layout.add (std::make_unique<FloatParam> (juce::ParameterID { id, 1 }, name,
                                                  range, def, Attr().withLabel (unit)));
    };
    auto addBool = [&layout] (const char* id, const juce::String& name, bool def)
    {
        layout.add (std::make_unique<BoolParam> (juce::ParameterID { id, 1 }, name, def));
    };
    auto freqRange = [] (float min, float max, float centre)
    {
        juce::NormalisableRange<float> r { min, max, 0.01f };
        r.setSkewForCentre (centre);
        return r;
    };

    // Global
    addFloat (ParamIDs::gain,    "Input Gain",  { -24.0f, 24.0f, 0.1f }, 0.0f, "dB");
    addFloat (ParamIDs::outGain, "Output Gain", { -24.0f, 24.0f, 0.1f }, 0.0f, "dB");
    addBool  (ParamIDs::bypass,  "Bypass", false);

    // EQ
    addBool  (ParamIDs::eqBypass, "EQ Bypass", false);
    addFloat (ParamIDs::hpfFreq, "HPF Freq",        freqRange (20.0f, 1000.0f, 120.0f),    20.0f,   "Hz");
    addFloat (ParamIDs::lsFreq,  "Low Shelf Freq",  freqRange (40.0f, 500.0f, 150.0f),     120.0f,  "Hz");
    addFloat (ParamIDs::lsGain,  "Low Shelf Gain",  { -15.0f, 15.0f, 0.1f },               0.0f,    "dB");
    addFloat (ParamIDs::p1Freq,  "Peak 1 Freq",     freqRange (100.0f, 2000.0f, 500.0f),   500.0f,  "Hz");
    addFloat (ParamIDs::p1Gain,  "Peak 1 Gain",     { -15.0f, 15.0f, 0.1f },               0.0f,    "dB");
    addFloat (ParamIDs::p1Q,     "Peak 1 Q",        freqRange (0.3f, 8.0f, 1.0f),          0.9f,    "");
    addFloat (ParamIDs::p2Freq,  "Peak 2 Freq",     freqRange (500.0f, 12000.0f, 3000.0f), 3000.0f, "Hz");
    addFloat (ParamIDs::p2Gain,  "Peak 2 Gain",     { -15.0f, 15.0f, 0.1f },               0.0f,    "dB");
    addFloat (ParamIDs::p2Q,     "Peak 2 Q",        freqRange (0.3f, 8.0f, 1.0f),          0.9f,    "");
    addFloat (ParamIDs::hsFreq,  "High Shelf Freq", freqRange (1500.0f, 16000.0f, 8000.0f), 8000.0f, "Hz");
    addFloat (ParamIDs::hsGain,  "High Shelf Gain", { -15.0f, 15.0f, 0.1f },               0.0f,    "dB");

    // Compressor
    addBool  (ParamIDs::compBypass, "Comp Bypass", false);
    addFloat (ParamIDs::compThreshold, "Comp Threshold", { -60.0f, 0.0f, 0.1f },        -18.0f, "dB");
    addFloat (ParamIDs::compRatio,     "Comp Ratio",     freqRange (1.0f, 20.0f, 4.0f),  3.0f,  ":1");
    addFloat (ParamIDs::compAttack,    "Comp Attack",    freqRange (0.1f, 100.0f, 10.0f), 10.0f, "ms");
    addFloat (ParamIDs::compRelease,   "Comp Release",   freqRange (10.0f, 1000.0f, 150.0f), 150.0f, "ms");
    addFloat (ParamIDs::compMakeup,    "Comp Makeup",    { 0.0f, 24.0f, 0.1f },          0.0f,  "dB");

    // Reverb
    addBool  (ParamIDs::revBypass, "Reverb Bypass", false);
    addFloat (ParamIDs::revSize,  "Reverb Size",    { 0.0f, 1.0f, 0.01f }, 0.5f,  "");
    addFloat (ParamIDs::revDamp,  "Reverb Damping", { 0.0f, 1.0f, 0.01f }, 0.5f,  "");
    addFloat (ParamIDs::revWidth, "Reverb Width",   { 0.0f, 1.0f, 0.01f }, 1.0f,  "");
    addFloat (ParamIDs::revMix,   "Reverb Mix",     { 0.0f, 1.0f, 0.01f }, 0.25f, "");

    // Master limiter
    addBool  (ParamIDs::limBypass, "Limiter Bypass", false);
    addFloat (ParamIDs::limThreshold, "Limiter Ceiling", { -20.0f, 0.0f, 0.1f },          -1.0f,  "dB");
    addFloat (ParamIDs::limRelease,   "Limiter Release", freqRange (1.0f, 500.0f, 100.0f), 100.0f, "ms");

    return layout;
}

void MyVST3Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32> (getTotalNumOutputChannels());

    inputGain.prepare (spec);
    outputGain.prepare (spec);
    inputGain.setRampDurationSeconds (0.02);
    outputGain.setRampDurationSeconds (0.02);

    // Assign real biquad coefficients before prepare() so the filters size
    // their state for 2nd-order sections from the start.
    updateEqCoefficients (sampleRate, true);
    for (auto* band : { &hpf, &lowShelf, &peak1, &peak2, &highShelf })
        band->prepare (spec);

    compressor.prepare (sampleRate);
    reverb.prepare (spec);
    limiter.prepare (spec);
    loudness.prepare (sampleRate, getTotalNumOutputChannels());
}

bool MyVST3Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return out == layouts.getMainInputChannelSet();
}

void MyVST3Processor::updateEqCoefficients (double sampleRate, bool force)
{
    const std::array<float, 11> current {
        raw (ParamIDs::hpfFreq),
        raw (ParamIDs::lsFreq), raw (ParamIDs::lsGain),
        raw (ParamIDs::p1Freq), raw (ParamIDs::p1Gain), raw (ParamIDs::p1Q),
        raw (ParamIDs::p2Freq), raw (ParamIDs::p2Gain), raw (ParamIDs::p2Q),
        raw (ParamIDs::hsFreq), raw (ParamIDs::hsGain),
    };

    if (! force && current == lastEqParams)
        return;

    lastEqParams = current;

    using Coeffs = juce::dsp::IIR::Coefficients<float>;
    const auto gainFactor = [] (float db) { return juce::Decibels::decibelsToGain (db); };

    *hpf.state       = *Coeffs::makeHighPass  (sampleRate, current[0]);
    *lowShelf.state  = *Coeffs::makeLowShelf  (sampleRate, current[1], 0.707f, gainFactor (current[2]));
    *peak1.state     = *Coeffs::makePeakFilter (sampleRate, current[3], current[5], gainFactor (current[4]));
    *peak2.state     = *Coeffs::makePeakFilter (sampleRate, current[6], current[8], gainFactor (current[7]));
    *highShelf.state = *Coeffs::makeHighShelf (sampleRate, current[9], 0.707f, gainFactor (current[10]));
}

void MyVST3Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    auto meterLevel = [&buffer]
    {
        auto rms = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            rms = juce::jmax (rms, buffer.getRMSLevel (ch, 0, buffer.getNumSamples()));
        return rms;
    };

    if (isOn (ParamIDs::bypass))
    {
        inLevel.store (meterLevel());
        outLevel.store (inLevel.load());
        grDisplay.store (0.0f);
        mixAudition (buffer);
        spectrum.push (buffer);
        loudness.process (buffer);
        return;
    }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    inputGain.setGainDecibels (raw (ParamIDs::gain));
    inputGain.process (context);
    inLevel.store (meterLevel());

    if (! isOn (ParamIDs::eqBypass))
    {
        updateEqCoefficients (getSampleRate());
        hpf.process (context);
        lowShelf.process (context);
        peak1.process (context);
        peak2.process (context);
        highShelf.process (context);
    }

    if (! isOn (ParamIDs::compBypass))
    {
        compressor.setParameters (raw (ParamIDs::compThreshold), raw (ParamIDs::compRatio),
                                  raw (ParamIDs::compAttack), raw (ParamIDs::compRelease),
                                  raw (ParamIDs::compMakeup));
        compressor.process (buffer);
        grDisplay.store (compressor.getGainReductionDb());
    }
    else
    {
        grDisplay.store (0.0f);
    }

    if (! isOn (ParamIDs::revBypass))
    {
        juce::Reverb::Parameters params;
        params.roomSize   = raw (ParamIDs::revSize);
        params.damping    = raw (ParamIDs::revDamp);
        params.width      = raw (ParamIDs::revWidth);
        params.wetLevel   = raw (ParamIDs::revMix);
        params.dryLevel   = 1.0f - raw (ParamIDs::revMix);
        params.freezeMode = 0.0f;
        reverb.setParameters (params);
        reverb.process (context);
    }

    if (! isOn (ParamIDs::limBypass))
    {
        limiter.setThreshold (raw (ParamIDs::limThreshold));
        limiter.setRelease (raw (ParamIDs::limRelease));
        limiter.process (context);
    }

    outputGain.setGainDecibels (raw (ParamIDs::outGain));
    outputGain.process (context);
    outLevel.store (meterLevel());

    mixAudition (buffer);
    spectrum.push (buffer);
    loudness.process (buffer);
}

void MyVST3Processor::startAudition (juce::AudioBuffer<float>&& buffer, double bufferSampleRate)
{
    const juce::ScopedLock lock (auditionLock);
    auditionBuffer = std::move (buffer);
    auditionSampleRate = bufferSampleRate;
    auditionPosition = 0.0;
    auditionActive.store (auditionBuffer.getNumSamples() > 1);
}

void MyVST3Processor::mixAudition (juce::AudioBuffer<float>& buffer)
{
    if (! auditionActive.load())
        return;

    // Never block the audio thread; skip a block if the UI holds the lock.
    const juce::ScopedTryLock lock (auditionLock);
    if (! lock.isLocked())
        return;

    const auto hostRate = getSampleRate() > 0.0 ? getSampleRate() : auditionSampleRate;
    const auto ratio = auditionSampleRate / hostRate;
    const auto sourceLength = auditionBuffer.getNumSamples();

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto position = auditionPosition + i * ratio;
        const auto index = (int) position;
        if (index + 1 >= sourceLength)
        {
            auditionActive.store (false);
            break;
        }

        const auto frac = (float) (position - index);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const auto* src = auditionBuffer.getReadPointer (
                juce::jmin (ch, auditionBuffer.getNumChannels() - 1));
            buffer.addSample (ch, i, (src[index] + frac * (src[index + 1] - src[index])) * 0.9f);
        }
    }

    auditionPosition += buffer.getNumSamples() * ratio;
}

juce::AudioProcessorEditor* MyVST3Processor::createEditor()
{
    return new MyVST3Editor (*this);
}

void MyVST3Processor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream stream (destData, false);
    apvts.state.writeToStream (stream);
}

void MyVST3Processor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData (data, static_cast<size_t> (sizeInBytes));
    if (tree.isValid())
        apvts.replaceState (tree);
}

// JUCE's entry point — the host calls this to instantiate the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MyVST3Processor();
}
