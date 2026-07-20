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

struct GeneratedTrack
{
    juce::String name, instrument;
    int gmProgram = 0;      // General MIDI program (ignored for drums)
    bool isDrums = false;   // true -> MIDI channel 10, GM drum-map pitches
    std::vector<GeneratedNote> notes;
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
        bool multiTrack = false;   // one prompt -> a full arrangement of tracks
        juce::String endpoint, model, apiKey, prompt;
    };

    struct Result
    {
        bool success = false;
        juce::String message;
        std::vector<GeneratedNote> notes;       // single-track requests
        std::vector<GeneratedTrack> tracks;     // multi-track requests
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
    // midiChannel/gmProgram let multi-track callers target drums (10) or set
    // an instrument sound; the defaults match the original behaviour.
    static bool writeMidiFile (const std::vector<GeneratedNote>& notes, double tempoBpm,
                               float humanizeAmount01, juce::int64 seed,
                               const juce::File& target,
                               int midiChannel = 1, int gmProgram = -1);

    // One MIDI track per GeneratedTrack (format-1 file), drums on channel 10.
    static bool writeMultiTrackFile (const std::vector<GeneratedTrack>& tracks,
                                     double tempoBpm, const juce::File& target);

    static bool loadMidiFile (const juce::File& source,
                              std::vector<GeneratedNote>& notes, double& tempoBpm);

    // Compact JSON of the material, for sending back to the model as context.
    static juce::String notesToJson (const std::vector<GeneratedNote>& notes,
                                     double tempoBpm, int maxNotes = 200);

    // Same, for a whole arrangement (used as context by "Create Track").
    static juce::String tracksToJson (const std::vector<GeneratedTrack>& tracks,
                                      double tempoBpm, int maxNotesPerTrack = 120);

private:
    void run() override;
    Result performRequest() const;
    Result parseModelOutput (const juce::String& text) const;

    static juce::String extractJsonObject (const juce::String& text);

    Request request;
    std::function<void (Result)> onDone;
};
