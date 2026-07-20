#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>

// Feed-forward, stereo-linked compressor with a soft knee.
// Unlike juce::dsp::Compressor this exposes its gain reduction,
// so the UI can draw a live GR meter.
class GRCompressor
{
public:
    static constexpr float kneeWidthDb = 6.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        envDb = 0.0f;
        updateTimeConstants();
    }

    void setParameters (float thresholdDb_, float ratio_,
                        float attackMs_, float releaseMs_, float makeupDb_)
    {
        thresholdDb = thresholdDb_;
        ratio       = juce::jmax (1.0f, ratio_);
        makeupDb    = makeupDb_;

        if (! juce::approximatelyEqual (attackMs, attackMs_)
            || ! juce::approximatelyEqual (releaseMs, releaseMs_))
        {
            attackMs  = attackMs_;
            releaseMs = releaseMs_;
            updateTimeConstants();
        }
    }

    // Static transfer function (also used by the UI to draw the curve).
    static float gainReductionFor (float levelDb, float thresholdDb, float ratio)
    {
        const auto slope = 1.0f - 1.0f / juce::jmax (1.0f, ratio);
        const auto diff  = levelDb - thresholdDb;

        if (diff <= -kneeWidthDb * 0.5f)
            return 0.0f;

        if (diff >= kneeWidthDb * 0.5f)
            return slope * diff;

        const auto t = diff + kneeWidthDb * 0.5f;
        return slope * t * t / (2.0f * kneeWidthDb);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const auto numSamples = buffer.getNumSamples();
        auto* left  = buffer.getWritePointer (0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

        const auto makeupGain = juce::Decibels::decibelsToGain (makeupDb);
        auto maxGr = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            auto level = std::abs (left[i]);
            if (right != nullptr)
                level = juce::jmax (level, std::abs (right[i]));

            const auto levelDb  = juce::Decibels::gainToDecibels (level, -80.0f);
            const auto targetGr = gainReductionFor (levelDb, thresholdDb, ratio);

            const auto coeff = targetGr > envDb ? attackCoeff : releaseCoeff;
            envDb += coeff * (targetGr - envDb);

            const auto gain = juce::Decibels::decibelsToGain (-envDb) * makeupGain;
            left[i] *= gain;
            if (right != nullptr)
                right[i] *= gain;

            maxGr = juce::jmax (maxGr, envDb);
        }

        currentGrDb.store (maxGr);
    }

    float getGainReductionDb() const { return currentGrDb.load(); }

private:
    void updateTimeConstants()
    {
        if (sr <= 0.0)
            return;

        attackCoeff  = 1.0f - std::exp (-1.0f / float (sr * attackMs  * 0.001));
        releaseCoeff = 1.0f - std::exp (-1.0f / float (sr * releaseMs * 0.001));
    }

    double sr = 0.0;
    float thresholdDb = -18.0f, ratio = 3.0f, makeupDb = 0.0f;
    float attackMs = 10.0f, releaseMs = 150.0f;
    float attackCoeff = 1.0f, releaseCoeff = 1.0f;
    float envDb = 0.0f;
    std::atomic<float> currentGrDb { 0.0f };
};
