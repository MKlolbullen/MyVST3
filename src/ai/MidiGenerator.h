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
// chat-completions endpoint) on a background thread, asks it for a piece of
// music as JSON, and renders the result to a standard MIDI file the user can
// drag into REAPER. The user supplies their own API key.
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
        juce::File midiFile;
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

private:
    void run() override;
    Result performRequest() const;
    Result parseModelOutput (const juce::String& text) const;

    static juce::String extractJsonObject (const juce::String& text);

    Request request;
    std::function<void (Result)> onDone;
};
