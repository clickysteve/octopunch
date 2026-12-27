// The ten drums: which notes each one listens to, its colour, and which of the eight arms plays it.
//
// Notes, names and colours are Grid Theory's own default drum lanes (GridTheoryProcessor::ensureDrumLanes and Palette.h),
// so a new Drum Act plays a new Octo Punch with nothing to set up. There are ten of those and an octopus has eight arms, so the
// arm on the open hat reaches for the ride as well, and the one on the effects for the crash: see Reach. The two of them come
// last because projects, kits and automation know the others by number.
#pragma once
#include <JuceHeader.h>

namespace octo
{
constexpr int kArms = 8, kDrums = 10, kMaxTakes = 8, kNoNote = -1;
constexpr int kRideDrum = 8, kCrashDrum = 9;

struct Arm
{
    const char *name, *role;      // the role is slopfactory-core's word for it, for sharing kits with The Breakery and DOWNBEAT
    int note, also;
    juce::uint32 colour;
    const char* accepts;          // roles to take when a kit has nothing of its own for this drum
    int covers = -1;              // a drum it stands in for, on its second note, for as long as that one has no sound
};

inline const std::array<Arm, kDrums>& arms()
{
    static const std::array<Arm, kDrums> a { {
        { "KICK",   "kick",       36, 35,      0xffe53935, "" },
        { "SNARE",  "snare",      38, 40,      0xff43a047, "rim snare-ghost" },
        { "HAT",    "hat-closed", 42, 44,      0xfffb8c00, "hat-pedal shaker" },
        { "OPEN",   "hat-open",   46, 51,      0xfffdd835, "", kRideDrum },
        { "TOM L",  "tom-low",    41, 43,      0xff3557b7, "tom-mid conga perc" },   // Grid Theory's blue is 1e3a8a, too dark to see under the sea
        { "TOM R",  "tom-mid",    45, 47,      0xff8e24aa, "tom-high cowbell perc" },
        { "FX",     "fx",         48, 49,      0xffe91e63, "perc cowbell unassigned", kCrashDrum },
        { "CLAP",   "clap",       39, 37,      0xfff2f2f2, "rim clave perc snare" },
        { "RIDE",   "ride",       51, 59,      0xff9e9e9e, "" },
        { "CRASH",  "crash",      49, 57,      0xff00bcd4, "" },
    } };
    return a;
}

// Which arm hits which drum, for whoever is drawing them: its own, or for the ride and the crash whichever is nearest and free.
struct Reach
{
    std::array<int, kArms> at { 0, 1, 2, 3, 4, 5, 6, 7 };       // the drum each arm is over just now
    std::array<double, kArms> since; Reach() { since.fill (-100); }
    std::array<int, 4> ride { 3, 7, 5, 4 }, crash { 6, 7, 5, 4 };        // who is asked, in order
    int strike (int drum, double now)       // which arm does it
    {
        int arm = drum;
        if (drum >= kArms)
        {
            const auto& near = drum == kRideDrum ? ride : crash; arm = near[0];
            for (int a : near) if (now - since[(size_t) a] > 0.06 || at[(size_t) a] == drum) { arm = a; break; }
        }
        at[(size_t) arm] = drum; since[(size_t) arm] = now; return arm;
    }
    void settle (double now) { for (int a = 0; a < kArms; ++a) if (at[(size_t) a] != a && now - since[(size_t) a] > 0.30) at[(size_t) a] = a; }     // and home again
};

inline juce::Colour armColour (int i) { return juce::Colour (arms()[(size_t) i].colour); }

// Middle C is C3, as in Logic.
inline juce::String noteName (int n)
{
    return n < 0 ? juce::String ("None") : juce::MidiMessage::getMidiNoteName (n, true, true, 3) + " (" + juce::String (n) + ")";
}
} // namespace octo
