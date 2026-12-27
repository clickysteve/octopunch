// Grid Theory's own sequencer, playing Octo Punch. Both from source, nothing in between but MIDI.
#include "PluginProcessor.h"
#include "Sequencer.h"
#include "InstrumentProfiles.h"
#include "Check.h"

struct Head : juce::AudioPlayHead { double ppq = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (true); p.setPpqPosition (ppq); p.setBpm (120); return p; } };

// Grid Theory's default drum lanes, read out of its source, so if they change there this notices.
static std::vector<std::pair<int, juce::String>> lanes()
{
    std::vector<std::pair<int, juce::String>> out;
    const auto src = juce::File (OP_GRID_THEORY_SOURCE).getChildFile ("PluginProcessor.cpp").loadFileAsString().fromFirstOccurrenceOf ("static constexpr DrumDef defs[] = {", false, false).upToFirstOccurrenceOf ("};", false, false);
    for (const auto& l : juce::StringArray::fromLines (src)) if (l.contains ("{") && l.contains ("\"")) out.push_back ({ l.fromFirstOccurrenceOf ("{", false, false).getIntValue(), l.fromFirstOccurrenceOf ("\"", false, false).upToFirstOccurrenceOf ("\"", false, false) });
    return out;
}
static std::map<int, int> armFor() { std::map<int, int> m; for (int i = 0; i < octo::kDrums; ++i) { m[octo::arms()[(size_t) i].note] = i; m[octo::arms()[(size_t) i].also] = i; } return m; }

static void everyLane()
{
    const auto all = lanes(); const auto arm = armFor(); CHECK (all.size() == 10);
    for (const auto& [note, name] : all) { CHECK (arm.count (note) == 1); if (arm.count (note)) std::cout << "        " << name << " " << note << " -> " << octo::arms()[(size_t) arm.at (note)].name << "\n"; }
}
static void plays()
{
    using namespace gridtheory;
    const auto all = lanes(); const auto arm = armFor();
    auto project = std::make_unique<Project>(); 
    auto& act = project->acts[0]; act.mode = Mode::Drum; act.drum.lanes.clear();
    for (const auto& [note, name] : all) { DrumLane l; l.midiNote = note; l.name = name; act.drum.lanes.push_back (l); }
    act.length = 16;
    for (size_t i = 0; i < all.size() && i < act.steps.size(); ++i) { Note n; n.pitch = all[i].first; act.steps[(size_t) i].notes.push_back (n); }
    auto seq = std::make_unique<Sequencer> (*project); seq->prepareToPlay (48000);
    OctoPunchProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); p.prepareToPlay (48000, 256);
    Head ph; juce::MidiBuffer midi, in; juce::AudioBuffer<float> b (2, 256); std::map<int, int> played; float loud = 0; int late = 0;
    std::array<juce::uint32, octo::kDrums> was {}; for (size_t i = 0; i < octo::kDrums; ++i) was[i] = p.engine.seen[i].hits;
    for (juce::int64 t = 0; t < 48000 * 2 - 256; t += 256)       // one bar at 120
    {
        ph.ppq = (double) t / 24000; midi.clear(); in.clear(); seq->setCurrentBlockIndex (0); seq->processBlock (midi, 256, &ph, 0, false, in, nullptr);
        for (const auto m : midi) if (m.getMessage().isNoteOn()) { ++played[m.getMessage().getNoteNumber()]; late += m.samplePosition < 0 || m.samplePosition >= 256; }
        b.clear(); p.processBlock (b, midi); loud = juce::jmax (loud, b.getMagnitude (0, 256));
    }
    std::array<int, octo::kDrums> wanted {}; for (auto [note, n] : played) if (arm.count (note)) wanted[(size_t) arm.at (note)] += n;
    for (const auto& [note, name] : all) CHECK (played[note] >= 1);
    for (size_t i = 0; i < octo::kDrums; ++i) { NEAR (p.engine.seen[i].hits.load() - was[i], wanted[i], 0); CHECK (wanted[i] > 0); }
    CHECK (loud > 0.1f); CHECK (late == 0); NEAR (p.engine.strayNote.load(), octo::kNoNote, 0);
}
static void profile()
{
    const auto text = OctoPunchProcessor::gridTheoryProfile ([] (int i, bool also) { return also ? octo::arms()[(size_t) i].also : octo::arms()[(size_t) i].note; }, 0);
    const auto q = gridtheory::parseProfile (text, "wrong"); CHECK (q.name == "Octo Punch"); CHECK (q.drums.size() == 16); CHECK (q.ccs.size() == 8);
    for (int i = 0; i < 8 && q.drums.size() >= 8; ++i) CHECK (q.drums[(size_t) i].first == octo::arms()[(size_t) i].note);
    for (int k = 0; k < 8 && q.ccs.size() == 8; ++k) CHECK (q.ccs[(size_t) k].first == octo::kFirstCc + k);
}
int main() { const juce::ScopedJuceInitialiser_GUI init; runAll ({ { "everyLane", everyLane }, { "plays", plays }, { "profile", profile } }); return failures != 0; }
