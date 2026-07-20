#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <vector>

struct GeneratedNote
{
    int pitch = 60;
    double startBeats = 0.0, lengthBeats = 1.0;
    int velocity = 90;
};

// Calls an LLM API (Anthropic Messages API, or any OpenAI-compatible
// chat-completions endpoint) on a background thread and asks it for a piece
// of music as JSON. The user supplies their own API key. File I/O and
// humanization live here too so GenView can reuse them for imported MIDI.
class MidiGenerator : private juce::Thread
{
public:
    struct Request
    {
        bool useAnthropic = true;
        juce::String endpoint, model, apiKey, prompt;
    };

    struct Result
    {
        bool success = false;
        juce::String message;
        std::vector<GeneratedNote> notes;
        double tempoBpm = 120.0;
    };

    MidiGenerator() : Thread ("MidiGenerator") {}
    ~MidiGenerator() override { stopThread (15000); }

    bool isBusy() const { return isThreadRunning(); }

    // callback is invoked on the message thread. It is captured by value, so
    // it must not reference components that may be destroyed mid-request
    // unless guarded (GenView uses a SafePointer).
    void generate (Request newRequest, std::function<void (Result)> callback);

    //==========================================================================
    // MIDI utilities (message thread)

    // Timing/length/velocity jitter; deterministic for a given seed so the
    // knob can be swept without the material drifting further each time.
    static std::vector<GeneratedNote> humanize (const std::vector<GeneratedNote>& notes,
                                                float amount01, juce::int64 seed);

    // Writes a standard MIDI file. When humanizeAmount01 > 0, sustain-pedal
    // (CC64) events with varying pressure are added at bar boundaries.
    static bool writeMidiFile (const std::vector<GeneratedNote>& notes, double tempoBpm,
                               float humanizeAmount01, juce::int64 seed,
                               const juce::File& target);

    static bool loadMidiFile (const juce::File& source,
                              std::vector<GeneratedNote>& notes, double& tempoBpm);

    // Compact JSON of the material, for sending back to the model as context.
    static juce::String notesToJson (const std::vector<GeneratedNote>& notes,
                                     double tempoBpm, int maxNotes = 200);

private:
    void run() override;
    Result performRequest() const;
    Result parseModelOutput (const juce::String& text) const;

    static juce::String extractJsonObject (const juce::String& text);

    Request request;
    std::function<void (Result)> onDone;
};
