// A crate of records to dig through: a folder of samples, sorted by what their names say they are.
#pragma once
#include "Arms.h"

namespace octo
{
enum Kind { kKick, kSnare, kHat, kOpen, kTom, kFx, kClap, kRide, kCrash, kLoop, kOther, kKinds };

const char* kindName (Kind);
Kind kindNamed (const juce::String& nameOfASound);
Kind kindOf (const juce::File&, const juce::File& root = {});       // by its name, and failing that by the folders it is in, up to root
Kind kindFor (int drum);
bool suits (Kind, int arm);

// Files dropped in a heap: which arm gets what. One each first, then whoever is empty-handed, and the rest as variations.
std::array<juce::Array<juce::File>, kDrums> dealOut (const juce::Array<juce::File>&);

class Crate : private juce::Thread, private juce::AsyncUpdater
{
public:
    Crate() : juce::Thread ("Octo Punch crate") {}
    ~Crate() override { stopThread (4000); cancelPendingUpdate(); }
    void open (const juce::File& folder);           // looks through it in the background
    juce::File folder() const { return root; }
    int size() const { const juce::ScopedLock sl (lock); int n = 0; for (auto& p : piles) n += p.size(); return n; }
    bool digging() const { return busy.load(); }
    juce::File pick (int arm, juce::Random&) const; // no file if there is nothing at all
    juce::Array<std::pair<juce::File, Kind>> everything() const;        // all of it, by name
    std::function<void()> onChange;                 // message thread, when it has finished
private:
    void run() override;
    void handleAsyncUpdate() override { if (onChange) onChange(); }
    std::atomic<bool> busy { false };
    juce::CriticalSection lock; juce::File root;
    std::array<juce::Array<juce::File>, kKinds> piles;
};
} // namespace octo
