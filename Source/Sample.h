// One sound, and the set of sounds an arm can pick from. Both never change once made, so the audio thread can read them without asking.
#pragma once
#include "Arms.h"

namespace octo
{
struct Sample : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Sample>;
    juce::String name, path, sha;               // path: where it came from; only ever a hint
    juce::MemoryBlock bytes;                    // the file itself, kept so a project or a kit can carry it
    juce::AudioBuffer<float> audio;             // one or two channels
    double rate = 44100;
    std::vector<juce::Range<float>> shape;      // for drawing

    int length() const noexcept { return audio.getNumSamples(); }
    bool missing() const noexcept { return length() == 0; }   // a project remembers it, but it wasn't there
    double seconds() const noexcept { return length() / rate; }
    juce::String extension() const;

    static constexpr juce::int64 kMostBytes = 64 << 20;     // the same as a Slop Factory kit allows for one file
    static constexpr double kMostSeconds = 600;
    // Reads and decodes. Not for the audio thread. Null, with the reason, if it can't.
    static Ptr fromFile (const juce::File&, juce::String& why);
    static Ptr fromBytes (juce::MemoryBlock&&, const juce::String& name, const juce::String& path, juce::String& why);
    static juce::String wildcard();             // "*.wav;*.aif..." for whatever this machine can read
    static bool looksReadable (const juce::File&);
};

struct Takes : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Takes>;
    juce::ReferenceCountedArray<Sample> list;
};

// Hands sets of sounds to the audio thread. Whatever is swapped out waits here until nothing is playing it, and is then
// deleted by whoever calls tidy(), never by the audio thread.
class Shelf
{
public:
    void put (int arm, Takes::Ptr);                      // message thread
    Takes::Ptr get (int arm) const;                      // message thread
    void tidy();                                         // message thread, now and then
    bool collect (std::array<Takes::Ptr, kArms>& mine) noexcept;   // audio thread: never waits, says whether anything changed
    int waiting() const { const juce::ScopedLock sl (keeping); return kept.size(); }
private:
    juce::SpinLock lock;
    std::array<Takes::Ptr, kArms> now;
    std::atomic<bool> changed { false };
    juce::CriticalSection keeping;      // hosts restore projects on whatever thread they like
    juce::ReferenceCountedArray<Takes> kept;
};

// One sound at a time, straight to the main output and not part of the kit: for listening before choosing.
class Audition
{
public:
    void play (Sample::Ptr);        // message thread; null to stop
    void tidy();                    // message thread, now and then
    void render (float* left, float* right, int n, double sampleRate) noexcept;       // audio thread: adds to what is there
    bool playing() const { return on.load(); }
private:
    juce::SpinLock lock; Sample::Ptr next; std::atomic<bool> changed { false }, on { false };
    juce::ReferenceCountedArray<Sample> kept;       // holds one of each, so the audio thread never deletes one
    Sample::Ptr now, after; double pos = 0; float fade = 1;
};
} // namespace octo
