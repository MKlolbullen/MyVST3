#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cstring>

// Collects mono-summed audio on the audio thread into fixed-size blocks the
// UI thread can pull for FFT analysis (the classic JUCE analyser pattern).
class SpectrumSource
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;

    void push (const juce::AudioBuffer<float>& buffer)
    {
        const auto* left  = buffer.getReadPointer (0);
        const auto* right = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : nullptr;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            fifo[(size_t) index++] = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];

            if (index == fftSize)
            {
                index = 0;
                if (! blockReady.load())
                {
                    std::memcpy (snapshot.data(), fifo.data(), sizeof (float) * fftSize);
                    blockReady.store (true);
                }
            }
        }
    }

    // UI thread: copies the latest block into dest (fftSize floats). Returns
    // false if no new block is available since the last pull.
    bool pull (float* dest)
    {
        if (! blockReady.load())
            return false;

        std::memcpy (dest, snapshot.data(), sizeof (float) * fftSize);
        blockReady.store (false);
        return true;
    }

private:
    std::array<float, fftSize> fifo {}, snapshot {};
    int index = 0;
    std::atomic<bool> blockReady { false };
};
