// The eight arms: what each one plays, which notes it listens to, and its colour.
//
// Notes, names and colours are Grid Theory's own default drum lanes (GridTheoryProcessor::ensureDrumLanes and Palette.h),
// so a new Drum Act plays a new Octo Punch with nothing to set up. Grid Theory has ten lanes and an octopus has eight arms,
// so the open hat also takes the ride and the effects arm also takes the crash.
#pragma once
#include <JuceHeader.h>

namespace octo
{
constexpr int kArms = 8, kMaxTakes = 8, kNoNote = -1;

struct Arm
{
    const char *name, *role;      // the role is slopfactory-core's word for it, for sharing kits with The Breakery and DOWNBEAT
    int note, also;
    juce::uint32 colour;
    const char* accepts;          // roles to take when a kit has nothing of its own for this arm
};

inline const std::array<Arm, kArms>& arms()
{
    static const std::array<Arm, kArms> a { {
        { "KICK",   "kick",       36, 35,      0xffe53935, "" },
        { "SNARE",  "snare",      38, 40,      0xff43a047, "rim snare-ghost" },
        { "HAT",    "hat-closed", 42, 44,      0xfffb8c00, "hat-pedal shaker" },
        { "OPEN",   "hat-open",   46, 51,      0xfffdd835, "ride crash" },
        { "TOM L",  "tom-low",    41, 43,      0xff3557b7, "tom-mid conga perc" },   // Grid Theory's blue is 1e3a8a, too dark to see under the sea
        { "TOM R",  "tom-mid",    45, 47,      0xff8e24aa, "tom-high cowbell perc" },
        { "FX",     "fx",         48, 49,      0xffe91e63, "crash ride perc cowbell unassigned" },
        { "CLAP",   "clap",       39, 37,      0xfff2f2f2, "rim clave perc snare" },
    } };
    return a;
}

inline juce::Colour armColour (int i) { return juce::Colour (arms()[(size_t) i].colour); }

// Middle C is C3, as in Logic.
inline juce::String noteName (int n)
{
    return n < 0 ? juce::String ("None") : juce::MidiMessage::getMidiNoteName (n, true, true, 3) + " (" + juce::String (n) + ")";
}
} // namespace octo
