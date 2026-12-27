// One sound, and the set of sounds an arm can pick from. Both never change once made, so the audio thread can read them without asking.
#pragma once
#include "Arms.h"

namespace octo
{
// What one variation has to itself, on top of what its arm does: which part of the file it is, its tuning and its level.
struct Trim
{
    float start = 0, end = 1, pitch = 0, level = 0;         // 0..1 of the file, semitones, dB
    bool operator== (const Trim& o) const { return start == o.start && end == o.end && pitch == o.pitch && level == o.level; }
    bool operator!= (const Trim& o) const { return ! (*this == o); }
    Trim sane() const;                                      // within its limits, and at least something to play
    static constexpr float kPitch = 24, kLevel = 24, kLeast = 0.0005f;
};

struct Sample : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Sample>;
    juce::String name, path, sha;               // path: where it came from; only ever a hint
    juce::MemoryBlock bytes;                    // the file itself, kept so a project or a kit can carry it. Ask file() for it.
    juce::AudioBuffer<float> audio;             // one or two channels
    double rate = 44100;
    std::vector<juce::Range<float>> shape;      // for drawing

    int length() const noexcept { return audio.getNumSamples(); }
    bool missing() const noexcept { return length() == 0; }   // a project remembers it, but it wasn't there
    double seconds() const noexcept { return length() / rate; }
    juce::String extension() const;
    const juce::MemoryBlock& file() const noexcept { return whole != nullptr ? whole->bytes : bytes; }

    Trim trim;
    Ptr with (const Trim&);                     // the same sound trimmed another way. It shares the audio, so there may be as many as you like.
    Ptr untrimmed() { return whole != nullptr ? whole : Ptr (this); }        // all of the file
    Ptr cut (int from, int to, const juce::String& name) const;               // that much of it, as a sound of its own. Not for the audio thread
    float loud = 0, peak = 0;                   // how loud the trimmed part sounds (mean square, weighted for the ear) and its highest point. 0: silent, or nobody listened
    void listen();                              // works those out; fromBytes() has done it already

    static constexpr juce::int64 kMostBytes = 64 << 20;     // the same as a Slop Factory kit allows for one file
    static constexpr double kMostSeconds = 600;
    // Reads and decodes. Not for the audio thread. Null, with the reason, if it can't.
    static Ptr fromFile (const juce::File&, juce::String& why);
    static Ptr fromBytes (juce::MemoryBlock&&, const juce::String& name, const juce::String& path, juce::String& why);
    static juce::String wildcard();             // "*.wav;*.aif..." for whatever this machine can read
    static bool looksReadable (const juce::File&);
    static double secondsOf (const juce::File&);      // 0 if it can't be read. Only the start of it is
private:
    struct Heard { int block = 1; std::vector<float> power, peak; };      // every few milliseconds, so that a new trim needn't go through the whole file
    std::shared_ptr<const Heard> heard;
    Ptr whole;                                  // whose audio and bytes these are, if not its own
    void measure();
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
    bool collect (std::array<Takes::Ptr, kDrums>& mine) noexcept;   // audio thread: never waits, says whether anything changed
    int waiting() const { const juce::ScopedLock sl (keeping); return kept.size(); }
private:
    juce::SpinLock lock;
    std::array<Takes::Ptr, kDrums> now;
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
    double where() const { return at.load(); }                // how far through the file it is, 0..1
private:
    juce::SpinLock lock; Sample::Ptr next; std::atomic<bool> changed { false }, on { false }; std::atomic<double> at { 0 };
    juce::ReferenceCountedArray<Sample> kept;       // holds one of each, so the audio thread never deletes one
    Sample::Ptr now, after; double pos = 0; float fade = 1;
    double first() const { return now != nullptr ? (double) now->trim.start * now->length() : 0.0; }
};
} // namespace octo
