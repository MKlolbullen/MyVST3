#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

// Momentary loudness (LUFS) approximation per ITU-R BS.1770: K-weighting
// (high shelf + high-pass) followed by a ~400ms mean-square average.
class LoudnessMeter
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        channels = juce::jmin (numChannels, 2);

        using Coeffs = juce::dsp::IIR::Coefficients<float>;
        auto shelfCoeffs = Coeffs::makeHighShelf (sampleRate, 1681.97, 0.7071f,
                                                  juce::Decibels::decibelsToGain (4.0f));
        auto hpCoeffs = Coeffs::makeHighPass (sampleRate, 38.13, 0.5f);

        for (int ch = 0; ch < 2; ++ch)
        {
            shelf[ch].coefficients = shelfCoeffs;
            highPass[ch].coefficients = hpCoeffs;
            shelf[ch].reset();
            highPass[ch].reset();
            meanSquare[ch] = 0.0f;
        }

        smoothing = 1.0f - std::exp (-1.0f / float (0.4 * sampleRate));
    }

    void process (const juce::AudioBuffer<float>& buffer)
    {
        double sum = 0.0;

        for (int ch = 0; ch < channels; ++ch)
        {
            const auto* data = buffer.getReadPointer (ch);
            auto ms = meanSquare[ch];

            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto weighted = highPass[ch].processSample (shelf[ch].processSample (data[i]));
                ms += smoothing * (weighted * weighted - ms);
            }

            meanSquare[ch] = ms;
            sum += ms;
        }

        lufs.store (sum > 1.0e-10 ? float (-0.691 + 10.0 * std::log10 (sum)) : -70.0f);
    }

    float getMomentaryLufs() const { return lufs.load(); }

private:
    int channels = 2;
    juce::dsp::IIR::Filter<float> shelf[2], highPass[2];
    float meanSquare[2] {};
    float smoothing = 0.001f;
    std::atomic<float> lufs { -70.0f };
};
