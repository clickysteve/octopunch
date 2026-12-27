// Taking a break apart: where the hits are, what each one sounds like, and how they are dealt to the drums.
// Nothing in here is for the audio thread, and none of it knows about the window.
#pragma once
#include "Sample.h"

namespace octo
{
constexpr int kLeaveOut = -2, kSpareSlice = -1;     // instead of a drum: not wanted at all, or kept with the kit to one side

struct Hit { int at = 0; float strength = 0; };     // a sample position, and how sure we are of it, 0..1
struct Slice { int from = 0, to = 0, drum = kSpareSlice; float loud = 0; };      // loud: mean square of its loudest moment

struct Break { Sample::Ptr sample; std::vector<Hit> hits; };        // one that has been listened to

namespace chop
{
constexpr double kMostSeconds = 120;
constexpr int kMost = 64;
// Everything that might be a hit, in order. It takes a moment: not for the message thread.
std::vector<Hit> listen (const Sample&);
// The ones to cut at. eagerness 0..1: only the obvious ones, up to every last ghost note.
std::vector<int> pick (const std::vector<Hit>&, float eagerness);
std::vector<int> even (int length, int pieces);
// A slice from each cut to the next, each given to the drum it sounds most like. Anything before the first cut isn't played.
std::vector<Slice> slices (const Sample&, const std::vector<int>& cuts);
// How many bars of four it probably is: from the tempo in its name if there is one, or else whatever gives a likely one.
int bars (const Sample&);
inline double bpm (const Sample& s, int bars) { return s.seconds() > 0 ? bars * 240.0 / s.seconds() : 120; }

// Who plays what once it's dealt. Each drum has its slices from softest to hardest, so a velocity picks one.
struct Deal
{
    std::array<std::vector<int>, kDrums> drums;     // slice numbers
    std::vector<int> spare;
    std::vector<float> velocity;                    // for each slice: what plays exactly that one. 0: nobody does
};
Deal deal (const std::vector<Slice>&);
// The break's own rhythm, for whoever is going to play the slices.
juce::MidiFile rhythm (const Sample&, const std::vector<Slice>&, const Deal&, int bars, const std::array<int, kDrums>& notes);
}
} // namespace octo
