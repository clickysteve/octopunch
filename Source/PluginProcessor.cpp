#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace octo;
using juce::String;

static juce::File library()
{
    const auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);   // ~/Library on a Mac
   #if JUCE_MAC
    return f;
   #else
    return f.getChildFile ("AMFAS");
   #endif
}
juce::File& Places::kits()  { static juce::File f = library().getChildFile ("Audio/Presets/AMFAS/Octo Punch"); return f; }
juce::File& Places::crate() { static juce::File f = library().getChildFile ("Application Support/AMFAS/Octo Punch/crate.txt"); return f; }
juce::File& Places::skin()  { static juce::File f = library().getChildFile ("Application Support/AMFAS/Octo Punch/skin.txt"); return f; }
juce::File& Places::launchpad() { static juce::File f = library().getChildFile ("Application Support/AMFAS/Octo Punch/launchpad.txt"); return f; }
juce::File& Places::gridTheory()    // the same words as userProfileFolder() in Grid Theory
{
    static juce::File f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AMFAS/Grid Theory/Instruments");
    return f;
}

const std::array<const char*, kMacros>& OctoPunchProcessor::macroIds()
{
    static const std::array<const char*, kMacros> a { "punch", "squeeze", "ink", "dive", "pitch", "snip", "slop", "level" };
    return a;
}
const juce::StringArray& OctoPunchProcessor::kitIds()
{
    static const juce::StringArray a { "level", "pan", "pitch", "start", "end", "attack", "decay", "tone", "peak", "drive", "crush", "velocity", "wander", "stumble", "reverse", "play", "overlap", "choke", "pick", "echo", "cave", "smash", "through" };
    return a;
}
const juce::StringArray& OctoPunchProcessor::mixIds()
{
    static const juce::StringArray a { "through", "amount", "echoTime", "echoRepeats", "echoLevel", "caveSize", "caveTone", "caveLevel", "smashPump", "smashGrit", "smashLevel", "match" };
    return a;
}
static constexpr double kEchoBeats[] { 0.25, 1.0 / 3, 0.375, 0.5, 0.75, 1, 1.5, 2 };

juce::AudioProcessorValueTreeState::ParameterLayout OctoPunchProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout out;
    using Text = std::function<String (float)>;
    const auto number = [] (const String& id, const String& name, NormalisableRange<float> range, float def, Text text)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })
                                           .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); }));
    };
    const auto choice = [] (const String& id, const String& name, const StringArray& items, int def) { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def); };
    const auto yesNo  = [] (const String& id, const String& name, bool def, bool automatable = true) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def, AudioParameterBoolAttributes().withAutomatable (automatable)); };
    const Text percent = [] (float v) { return String (roundToInt (v)) + "%"; };
    const Text db      = [] (float v) { return v <= -47.9f ? String ("Off") : String (v, 1) + " dB"; };
    const Text semis   = [] (float v) { return (v > 0.005f ? "+" : "") + (std::abs (v - std::round (v)) < 0.005f ? String (juce::roundToInt (v)) : String (v, 2)) + " st"; };
    const Text ms      = [] (float v) { return v < 1000 ? String (roundToInt (v)) + " ms" : String (v * 0.001f, 2) + " s"; };
    NormalisableRange<float> decay (8.0f, 10000.0f,
        [] (float a, float b, float x) { return a * std::pow (b / a, x); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
    NormalisableRange<float> loud (-48.0f, 12.0f, 0.1f, 2.2f);
    StringArray clean, colours; for (int i = 0; i < loopsab::kNumOutputStages; ++i) { clean.add (loopsab::outputStageShortName (i)); colours.add (i == 0 ? "Nothing" : loopsab::outputStageShortName (i)); }

    const auto drum = [&] (int i)
    {
        const auto& arm = arms()[(size_t) i];
        const String label (arm.name);
        const auto id = [i] (const char* s) { return armId (i, s); };
        const auto name = [&label] (const char* s) { return label + " " + s; };
        auto g = std::make_unique<AudioProcessorParameterGroup> ("arm" + String (i + 1), label, "|");
        g->addChild (number (id ("level"), name ("Level"), loud, 0, db));
        g->addChild (number (id ("pan"), name ("Pan"), { -100, 100, 1 }, 0, [] (float v) { return std::abs (v) < 0.5f ? String ("Centre") : String (roundToInt (std::abs (v))) + (v < 0 ? " L" : " R"); }));
        g->addChild (number (id ("pitch"), name ("Pitch"), { -24, 24, 0.01f }, 0, semis));
        g->addChild (number (id ("start"), name ("Start"), { 0, 100, 0.01f }, 0, [] (float v) { return String (v, 1) + "%"; }));
        g->addChild (number (id ("end"), name ("End"), { 0, 100, 0.01f }, 100, [] (float v) { return String (v, 1) + "%"; }));
        g->addChild (number (id ("attack"), name ("Attack"), { 0, 500, 0.1f, 0.35f }, 0, ms));
        g->addChild (number (id ("decay"), name ("Decay"), decay, 10000, [ms] (float v) { return v > 9990 ? String ("Whole") : ms (v); }));
        g->addChild (number (id ("tone"), name ("Tone"), { -100, 100, 0.1f }, 0, [] (float v) { return std::abs (v) < 0.5f ? String ("Flat") : String (roundToInt (std::abs (v))) + (v < 0 ? " dark" : " thin"); }));
        g->addChild (number (id ("peak"), name ("Peak"), { 0, 100, 0.1f }, 0, percent));
        g->addChild (number (id ("drive"), name ("Drive"), { 0, 100, 0.1f }, 0, percent));
        g->addChild (number (id ("crush"), name ("Crush"), { 0, 100, 0.1f }, 0, percent));
        g->addChild (number (id ("velocity"), name ("Velocity"), { 0, 100, 0.1f }, 80, percent));
        g->addChild (number (id ("wander"), name ("Random Pitch"), { 0, 12, 0.01f, 0.5f }, 0, [] (float v) { return v < 0.005f ? String ("None") : String::fromUTF8 ("\xc2\xb1") + String (v, 1) + " st"; }));
        g->addChild (number (id ("stumble"), name ("Random Start"), { 0, 100, 0.1f }, 0, percent));
        g->addChild (yesNo (id ("reverse"), name ("Reverse"), false));
        g->addChild (choice (id ("play"), name ("Play"), { "One shot", "While held", "Loop held" }, 0));
        g->addChild (choice (id ("overlap"), name ("Overlap"), { "Cuts itself", "2 at once", "4 at once", "8 at once" }, 2));
        g->addChild (choice (id ("choke"), name ("Choke Group"), { "None", "1", "2", "3", "4" }, i == 2 || i == 3 ? 1 : 0));
        g->addChild (choice (id ("pick"), name ("Variations"), { "In turn", "Random", "By velocity" }, 0));
        g->addChild (yesNo (id ("mute"), name ("Mute"), false));
        g->addChild (yesNo (id ("solo"), name ("Solo"), false));
        g->addChild (yesNo (id ("lock"), name ("Lock"), false, false));
        g->addChild (std::make_unique<AudioParameterChoice> (ParameterID { id ("out"), 1 }, name ("Output"), StringArray { "Main mix", "Its own" }, 0, AudioParameterChoiceAttributes().withAutomatable (false)));
        const auto noteText = [] (int v, int) { return noteName (v); };
        g->addChild (std::make_unique<AudioParameterInt> (ParameterID { id ("note"), 1 }, name ("Note"), -1, 127, arm.note, AudioParameterIntAttributes().withStringFromValueFunction (noteText).withAutomatable (false)));
        g->addChild (std::make_unique<AudioParameterInt> (ParameterID { id ("also"), 1 }, name ("Second Note"), -1, 127, arm.also, AudioParameterIntAttributes().withStringFromValueFunction (noteText).withAutomatable (false)));
        for (const auto& [s, n] : { std::pair { "echo", "Echo" }, { "cave", "Cave" }, { "smash", "Smash" } }) g->addChild (number (id (s), name (n), { 0, 100, 0.1f }, 0, percent));
        g->addChild (choice (id ("through"), name ("Played Through"), clean, 0));
        out.add (std::move (g));
    };
    for (int i = 0; i < 8; ++i) drum (i);
    out.add (number ("punch", "Punch", { 0, 100, 0.1f }, 0, percent), number ("squeeze", "Squeeze", { 0, 100, 0.1f }, 0, percent),
             number ("ink", "Ink", { 0, 100, 0.1f }, 0, percent), number ("dive", "Dive", { 0, 100, 0.1f }, 0, percent),
             number ("pitch", "Kit Pitch", { -24, 24, 0.01f }, 0, semis), number ("snip", "Snip", { 0, 100, 0.1f }, 0, percent),
             number ("slop", "Slop", { 0, 100, 0.1f }, 0, percent), number ("level", "Level", loud, 0, db));
    out.add (choice ("through", "Played Through", colours, 0), yesNo ("limit", "Soft Limit", true), yesNo ("match", "Match Loudness", false));
    out.add (number ("amount", "Played Through Amount", { 0, 100, 0.1f }, 80, percent),
             choice ("echoTime", "Echo Time", { "1/16", "1/8T", "1/16.", "1/8", "1/8.", "1/4", "1/4.", "1/2" }, 4), number ("echoRepeats", "Echo Repeats", { 0, 100, 0.1f }, 40, percent), number ("echoLevel", "Echo Level", loud, 0, db),
             number ("caveSize", "Cave Size", { 0, 100, 0.1f }, 60, percent), number ("caveTone", "Cave Tone", { 0, 100, 0.1f }, 50, percent), number ("caveLevel", "Cave Level", loud, 0, db),
             number ("smashPump", "Smash Pump", { 0, 100, 0.1f }, 40, percent), number ("smashGrit", "Smash Grit", { 0, 100, 0.1f }, 30, percent), number ("smashLevel", "Smash Level", loud, 0, db));
    StringArray channels { "Any" }; for (int i = 1; i <= 16; ++i) channels.add (String (i));
    out.add (std::make_unique<AudioParameterChoice> (ParameterID { "channel", 1 }, "MIDI Channel", channels, 0, AudioParameterChoiceAttributes().withAutomatable (false)));
    for (int i = 8; i < kDrums; ++i) drum (i);       // last, so that nothing a DAW has already counted moves
    return out;
}

juce::AudioProcessor::BusesProperties OctoPunchProcessor::outputs()
{
    const auto stereo = juce::AudioChannelSet::stereo();
    auto b = juce::AudioProcessor::BusesProperties().withOutput ("Main", stereo, true);
    for (const auto& a : arms()) b = b.withOutput (a.name, stereo, false);
    return b;
}

OctoPunchProcessor::OctoPunchProcessor() : AudioProcessor (outputs()), apvts (*this, nullptr, "OctoPunch", layout())
{
    for (int i = 0; i < kDrums; ++i)
    {
        const auto at = [&] (const char* id) { auto* p = apvts.getRawParameterValue (armId (i, id)); jassert (p != nullptr); return p; };
        raw[(size_t) i] = { at ("level"), at ("pan"), at ("pitch"), at ("start"), at ("end"), at ("attack"), at ("decay"), at ("tone"), at ("peak"), at ("drive"), at ("crush"), at ("velocity"), at ("wander"), at ("stumble"),
                            at ("reverse"), at ("play"), at ("overlap"), at ("choke"), at ("pick"), at ("mute"), at ("solo"), at ("out"), at ("note"), at ("also"),
                            at ("echo"), at ("cave"), at ("smash"), at ("through") };
    }
    for (size_t k = 0; k < kMacros; ++k) { macro[k] = apvts.getParameter (macroIds()[k]); macroWas[k] = macro[k]->getValue(); }
    jassert (mixIds().size() == (int) mix_.size()); for (size_t k = 0; k < mix_.size(); ++k) mix_[k] = apvts.getRawParameterValue (mixIds()[(int) k]);
    through_ = apvts.getRawParameterValue ("through"); limit_ = apvts.getRawParameterValue ("limit"); channel_ = apvts.getRawParameterValue ("channel");

    crateFolder_ = juce::File::isAbsolutePath (Places::crate().loadFileAsString().trim()) ? juce::File (Places::crate().loadFileAsString().trim()) : juce::File();
    crate.onChange = [this]
    {
        soundsChanged++;
        const int n = crate.size();
        if (std::exchange (shuffleWhenReady, false) && n > 0) shuffle();
        else say (n > 0 ? String (n) + " sounds in " + crate.folder().getFileName() + "." : "No sounds in " + crate.folder().getFileName() + ".");
    };
    apply (factoryKit (0), false);
    for (int i = 0; i < kDrums; ++i) for (const auto& id : kitIds()) apvts.getParameter (armId (i, id))->addListener (this);
    for (const auto* id : macroIds()) apvts.getParameter (id)->addListener (this);
    for (const auto& id : mixIds()) apvts.getParameter (id)->addListener (this);
    launchpad = std::make_unique<LaunchpadHub> (*this);
    startTimer (500);
}
OctoPunchProcessor::~OctoPunchProcessor() { launchpad.reset(); stopTimer(); for (auto* p : getParameters()) p->removeListener (this); crate.onChange = nullptr; pool.removeAllJobs (true, 20000); }

bool OctoPunchProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (! l.inputBuses.isEmpty() || l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i)
        if (const auto& b = l.outputBuses.getReference (i); ! b.isDisabled() && b != juce::AudioChannelSet::stereo()) return false;
    return true;
}
void OctoPunchProcessor::prepareToPlay (double rate, int) { engine.prepare (rate); }

Settings OctoPunchProcessor::read()
{
    Settings s;
    const auto on = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed); };
    const auto gain = [] (float db) { return db <= -47.9f ? 0.0f : juce::Decibels::decibelsToGain (db); };
    bool anySolo = false;
    for (const auto& r : raw) anySolo = anySolo || on (r.solo) > 0.5f;
    for (size_t i = 0; i < kDrums; ++i)
    {
        const auto& r = raw[i]; auto& a = s.arm[i];
        a.level = gain (on (r.level)); a.pan = on (r.pan) * 0.01f; a.pitch = on (r.pitch); a.start = on (r.start) * 0.01f; a.end = on (r.end) * 0.01f;
        a.attack = on (r.attack) * 0.001f; a.decay = on (r.decay) * 0.001f; a.tone = on (r.tone) * 0.01f; a.peak = on (r.peak) * 0.01f;
        a.drive = on (r.drive) * 0.01f; a.crush = on (r.crush) * 0.01f; a.velocity = on (r.velocity) * 0.01f; a.wander = on (r.wander); a.stumble = on (r.stumble) * 0.01f;
        a.reverse = on (r.reverse) > 0.5f; a.play = (Play) juce::roundToInt (on (r.play)); a.overlap = 1 << juce::roundToInt (on (r.overlap));
        a.choke = juce::roundToInt (on (r.choke)); a.pick = (Pick) juce::roundToInt (on (r.pick));
        a.silent = on (r.mute) > 0.5f || (anySolo && on (r.solo) < 0.5f); a.ownOut = on (r.out) > 0.5f;
        a.note = juce::roundToInt (on (r.note)); a.also = juce::roundToInt (on (r.also));
        const auto send = [&] (const std::atomic<float>* p) { const float x = on (p) * 0.01f; return x * x; };       // more room at the quiet end
        a.echo = send (r.echo); a.cave = send (r.cave); a.smash = send (r.smash); a.through = juce::roundToInt (on (r.through));
    }
    std::array<float, kMacros> v;
    for (size_t k = 0; k < kMacros; ++k)
    {
        // Whoever moved it last is in charge: the knob (or the host's automation), or a MIDI controller.
        const float now = macro[k]->getValue();
        if (now != macroWas[k]) { macroWas[k] = now; engine.cc[k].store (-1); }
        v[k] = macroNow ((int) k);
    }
    auto& m = s.master;
    m.punch = v[0] * 0.01f; m.squeeze = v[1] * 0.01f; m.ink = v[2] * 0.01f; m.dive = v[3] * 0.01f; m.pitch = v[4]; m.snip = v[5] * 0.01f; m.slop = v[6] * 0.01f; m.level = gain (v[7]);
    m.through = juce::roundToInt (on (through_)); m.limit = on (limit_) > 0.5f; m.channel = juce::roundToInt (on (channel_));
    m.amount = on (mix_[1]) * 0.01f;
    double secs = kEchoBeats[juce::jlimit (0, 7, juce::roundToInt (on (mix_[2])))] * 60 / bpm; while (secs > 2.9) secs *= 0.5;      // very slow songs: still in time, only shorter
    m.echoSecs = (float) secs; m.echoRepeats = on (mix_[3]) * 0.01f; m.echoLevel = gain (on (mix_[4]));
    m.caveSize = on (mix_[5]) * 0.01f; m.caveTone = on (mix_[6]) * 0.01f; m.caveLevel = gain (on (mix_[7]));
    m.smashPump = on (mix_[8]) * 0.01f; m.smashGrit = on (mix_[9]) * 0.01f; m.smashLevel = gain (on (mix_[10])); m.match = on (mix_[11]) > 0.5f;
    return s;
}
float OctoPunchProcessor::macroNow (int k) const
{
    const float c = engine.cc[(size_t) k].load(); const auto* p = macro[(size_t) k];
    return p->convertFrom0to1 (c >= 0 ? c : p->getValue());
}

void OctoPunchProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) { midi.clear(); return; }
    if (auto* head = getPlayHead()) if (const auto at = head->getPosition()) if (const auto b = at->getBpm(); b && *b > 1 && *b < 2000) bpm = *b;
    std::array<std::array<float*, 2>, kDrums> own {};
    for (int i = 0; i < kDrums; ++i)
        if (const auto* bus = getBus (false, i + 1); bus != nullptr && bus->isEnabled())
            for (int c = 0; c < 2; ++c)
                if (const int ch = getChannelIndexInProcessBlockBuffer (false, i + 1, c); ch < buffer.getNumChannels()) own[(size_t) i][(size_t) c] = buffer.getWritePointer (ch);
    engine.process (midi, buffer.getWritePointer (0), buffer.getWritePointer (1), own, n, read());
    midi.clear();
}

void OctoPunchProcessor::set (const String& id, float plain)
{
    auto* p = apvts.getParameter (id); jassert (p != nullptr);
    const float v = p->convertTo0to1 (p->getNormalisableRange().getRange().clipValue (plain));
    if (std::abs (p->getValue() - v) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
}

// ---------- sounds ----------
void OctoPunchProcessor::work (std::function<std::function<void()> ()> job)
{
    juce::WeakReference<OctoPunchProcessor> me (this);
    pool.addJob ([me, job]
    {
        auto then = job();
        juce::MessageManager::callAsync ([me, then] { if (me != nullptr) then(); });
    });
}

void OctoPunchProcessor::setTakes (int arm, Takes::Ptr t, bool wholeThing)
{
    const Quietly q (*this);
    engine.shelf.put (arm, t != nullptr && ! t->list.isEmpty() ? t : Takes::Ptr());
    if (wholeThing) { set (arm, "start", 0); set (arm, "end", 100); }
    soundsChanged++;
}

void OctoPunchProcessor::load (int arm, const juce::Array<juce::File>& files, bool alongside, int at)
{
    if (files.isEmpty()) return;
    remember();
    const int ticket = ++asked[(size_t) arm];
    work ([this, arm, files, alongside, at, ticket]() -> std::function<void()>
    {
        juce::ReferenceCountedArray<Sample> got; String why;
        for (const auto& f : files) if (got.size() < kMaxTakes) if (auto s = Sample::fromFile (f, why)) got.add (s);
        return [this, arm, got, why, alongside, at, ticket]
        {
            if (why.isNotEmpty()) say (why);
            if (got.isEmpty() || (! alongside && asked[(size_t) arm] != ticket)) return;
            Takes::Ptr t = new Takes; int extra = 0;
            if (alongside) if (const auto old = takes (arm)) t->list = old->list;
            int where = at < 0 ? t->list.size() : juce::jmin (at, t->list.size());
            for (auto* s : got) if (t->list.size() < kMaxTakes) t->list.insert (where++, s); else ++extra;
            const bool first = ! alongside || t->list.size() == got.size();
            setTakes (arm, t, first);
            if (extra > 0) say ("Eight variations is all a drum can hold.");
            else if (why.isEmpty()) say (String (arms()[(size_t) arm].name) + ": " + got.getLast()->name);
        };
    });
}

void OctoPunchProcessor::loadHeap (const juce::Array<juce::File>& dropped)
{
    for (const auto& f : dropped) if (KitFile::looksLikeOne (f)) { loadKitFile (f); return; }
    if (dropped.size() == 1 && dropped[0].isDirectory()) { openCrate (dropped[0]); shuffleWhenReady = true; return; }
    juce::Array<juce::File> files;
    for (const auto& f : dropped) if (! f.isDirectory() && Sample::looksReadable (f)) files.add (f);
    if (files.isEmpty()) { say ("Nothing there I can play."); return; }
    // One loop by itself, or something as long as one with a name that says nothing.
    if (const auto k = files.size() == 1 ? kindOf (files[0], files[0].getParentDirectory()) : kFx; k == kLoop || (k == kOther && Sample::secondsOf (files[0]) > 1.3)) { loop_ = files[0]; ++loopsDropped; return; }
    remember();
    const auto dealt = dealOut (files);
    for (auto& a : asked) ++a;
    const auto ticket = asked;
    work ([this, dealt, ticket]() -> std::function<void()>
    {
        std::array<Takes::Ptr, kDrums> got; String why; int n = 0;
        for (size_t i = 0; i < kDrums; ++i) for (const auto& f : dealt[i]) if (auto s = Sample::fromFile (f, why)) { if (got[i] == nullptr) got[i] = new Takes; got[i]->list.add (s); ++n; }
        return [this, got, ticket, why, n]
        {
            for (int i = 0; i < kDrums; ++i) if (got[(size_t) i] != nullptr && asked[(size_t) i] == ticket[(size_t) i]) setTakes (i, got[(size_t) i], true);
            say (why.isNotEmpty() ? why : String (n) + (n == 1 ? " sound" : " sounds") + ", handed out.");
        };
    });
}

void OctoPunchProcessor::removeTake (int arm, int take)
{
    const auto old = takes (arm);
    if (old == nullptr) return;
    remember();
    ++asked[(size_t) arm];
    Takes::Ptr t;
    if (take >= 0) { t = new Takes; t->list = old->list; t->list.remove (take); }
    setTakes (arm, t, t == nullptr || t->list.isEmpty());
}

// An old project, or the DAW, may have narrowed the whole arm as well. What you see and move is what you hear.
Trim OctoPunchProcessor::trimOf (int arm, int take) const
{
    const auto t = takes (arm); if (t == nullptr || ! juce::isPositiveAndBelow (take, t->list.size())) return {};
    auto own = t->list[take]->trim; const float a = value (arm, "start") * 0.01f, b = value (arm, "end") * 0.01f, room = own.end - own.start, from = own.start;
    own.start = from + juce::jmin (a, b) * room; own.end = from + juce::jmax (a, b) * room;
    return own.sane();
}
void OctoPunchProcessor::setTrim (int arm, int take, const Trim& wanted)
{
    const auto old = takes (arm); if (old == nullptr || ! juce::isPositiveAndBelow (take, old->list.size())) return;
    const auto to = wanted.sane(); if (to == trimOf (arm, take)) return;
    // The arm's own start and end are handed to its variations first, so that moving one leaves the others as they sound.
    const bool narrowed = value (arm, "start") != 0 || value (arm, "end") != 100;
    Takes::Ptr t = new Takes;
    for (int i = 0; i < old->list.size(); ++i) t->list.add (i == take ? old->list[i]->with (to) : narrowed ? old->list[i]->with (trimOf (arm, i)) : old->list[i]);
    setTakes (arm, t, narrowed);
}

// ---------- kits ----------
Kit OctoPunchProcessor::collect() const
{
    Kit k; k.name = kitName(); k.ours = true; k.baggage = baggage();
    for (int i = 0; i < kDrums; ++i)
    {
        auto& s = k.slots[(size_t) i];
        s.takes = takes (i);
        for (const auto& id : kitIds()) s.values[id] = value (i, id.toRawUTF8());
    }
    for (const auto* id : macroIds()) if (String (id) != "level") k.values[id] = value (String (id));
    for (const auto& id : mixIds()) k.values[id] = value (id);
    return k;
}

void OctoPunchProcessor::apply (const Kit& k, bool respectLocks)
{
    const Quietly q (*this);
    const auto plain = [&] (const Values& v, const String& id, const String& param)
    {
        const auto* p = apvts.getParameter (param);
        const auto it = v.find (id);
        set (param, it != v.end() ? (float) it->second : p->convertFrom0to1 (p->getDefaultValue()));
    };
    auto bags = std::make_shared<Baggage> (k.baggage != nullptr ? *k.baggage : Baggage()); const auto old = baggage();
    for (int i = 0; i < kDrums; ++i)
    {
        if (respectLocks && value (i, "lock") > 0.5f) { bags->from[(size_t) i] = old->from[(size_t) i]; continue; }
        ++asked[(size_t) i];
        const auto& s = k.slots[(size_t) i];
        setTakes (i, s.takes, false);
        for (const auto& id : kitIds()) plain (s.values, id, armId (i, id));
    }
    if (k.ours) { for (const auto* id : macroIds()) if (String (id) != "level") plain (k.values, id, id); for (const auto& id : mixIds()) plain (k.values, id, id); }
    { const juce::ScopedLock sl (words); kitName_ = k.name; }
    setBaggage (bags);
}

juce::StringArray OctoPunchProcessor::savedKits() const
{
    juce::StringArray out;
    for (const auto& f : Places::kits().findChildFiles (juce::File::findFiles, false, "*" + String (KitFile::kEnding))) out.add (f.getFileName().dropLastCharacters (String (KitFile::kEnding).length()));
    out.sortNatural();
    return out;
}
void OctoPunchProcessor::loadFactory (int index) { remember(); apply (factoryKit (index), true); }
void OctoPunchProcessor::emptyKit() { remember(); Kit k; k.name = "Empty"; k.ours = true; apply (k, true); }

void OctoPunchProcessor::turnKit (int by)
{
    const auto& f = factoryKitNames(); auto all = f; all.addArray (savedKits());
    int i = all.indexOf (kitName()); i = i < 0 ? (by > 0 ? 0 : all.size() - 1) : (i + by + all.size()) % all.size();
    if (i < f.size()) loadFactory (i); else loadKitFile (kitFile (all[i]));
}

void OctoPunchProcessor::loadKitFile (const juce::File& f)
{
    lookInside (f, [this] (std::shared_ptr<Kit> k, const String& why)
    {
        if (k == nullptr) { say (why); return; }
        remember(); apply (*k, true);
        int left = 0; for (const auto& s : k->baggage->spares) left += s.takes->list.size();
        say ("Playing " + k->name + "." + (left > 0 ? " " + String (left) + (left == 1 ? " spare sound is" : " spare sounds are") + " in BUILD." : String()));
    });
}
void OctoPunchProcessor::lookInside (const juce::File& f, Opened then)
{
    work ([f, then]() -> std::function<void()>
    {
        String why; juce::MemoryBlock b; std::shared_ptr<Kit> k;
        if (f.getSize() > (juce::int64) 512 << 20 || ! f.loadFileAsData (b)) why = "Couldn't read " + f.getFileName() + ".";
        else k = KitFile::read (b.getData(), b.getSize(), false, why);
        if (k != nullptr && k->name.isEmpty()) k->name = f.getFileName().upToFirstOccurrenceOf (".", false, false);
        return [k, why, then] { then (k, why); };
    });
}

bool OctoPunchProcessor::saveKit (const juce::File& f, const String& name)
{
    auto k = collect(); k.name = name; String why; juce::MemoryBlock b;
    if (! KitFile::write (k, false, b, why)) { say (why); return false; }
    f.getParentDirectory().createDirectory();
    if (! f.replaceWithData (b.getData(), b.getSize())) { say ("Couldn't save " + f.getFileName() + "."); return false; }
    { const juce::ScopedLock sl (words); kitName_ = name; }
    soundsChanged++;
    say ("Saved " + name + ".");
    return true;
}

OctoPunchProcessor::Moment OctoPunchProcessor::present() const
{
    Moment m; m.name = kitName(); m.baggage = baggage();
    for (int i = 0; i < kDrums; ++i) { m.takes[(size_t) i] = takes (i); for (const auto& id : kitIds()) { const auto full = armId (i, id); m.values[full] = value (full); } }
    for (const auto* id : macroIds()) m.values[id] = value (String (id));
    for (const auto& id : mixIds()) m.values[id] = value (id);
    return m;
}
bool OctoPunchProcessor::same (const Moment& a, const Moment& b) { return a.takes == b.takes && a.values == b.values && a.baggage == b.baggage; }
void OctoPunchProcessor::remember()
{
    auto m = present();
    if (! moments.empty() && same (moments.back(), m)) return;
    moments.push_back (std::move (m)); ++stamp;
    int sounds = 0; size_t keep = moments.size();       // how many of the newest there is room for
    for (size_t i = moments.size(); i-- > 0;) { if (i + 1 < moments.size() && moments[i].takes != moments[i + 1].takes) ++sounds; if (sounds >= kMostSounds || moments.size() - i > kMostSteps) { keep = moments.size() - i - 1; break; } }
    moments.erase (moments.begin(), moments.end() - (std::ptrdiff_t) keep);
}
void OctoPunchProcessor::touch (const String& what)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (touched.what == what && touched.stamp == stamp && now - touched.at < 600) return;       // a wheel's next click, say
    const auto was = stamp; remember();
    touched.what = what; touched.stamp = stamp; touched.added = stamp != was;
}
void OctoPunchProcessor::settle (const String& what)
{
    if (touched.what != what || touched.stamp != stamp) return;
    touched.at = juce::Time::getMillisecondCounter();
    if (touched.added && ! moments.empty() && same (moments.back(), present())) { moments.pop_back(); ++stamp; touched.what.clear(); }
}
void OctoPunchProcessor::parameterGestureChanged (int index, bool starting)
{
    if (quiet > 0 || ! juce::MessageManager::existsAndIsCurrentThread()) return;
    const auto* p = dynamic_cast<const juce::RangedAudioParameter*> (getParameters()[index]); if (p == nullptr) return;
    if (starting) touch (p->paramID); else settle (p->paramID);
}
bool OctoPunchProcessor::goBack()
{
    if (moments.empty()) return false;
    const Quietly q (*this);
    const auto m = moments.back(); moments.pop_back(); ++stamp;
    for (auto& a : asked) ++a;
    for (int i = 0; i < kDrums; ++i) setTakes (i, m.takes[(size_t) i], false);
    for (const auto& [id, v] : m.values) set (id, v);
    { const juce::ScopedLock sl (words); kitName_ = m.name; }
    setBaggage (m.baggage);
    return true;
}

// ---------- building one ----------
void OctoPunchProcessor::setBaggage (std::shared_ptr<const Baggage> b) { { const juce::ScopedLock sl (words); std::swap (baggage_, b); } soundsChanged++; }
void OctoPunchProcessor::describe (const String& s) { if (s == baggage()->description) return; auto b = std::make_shared<Baggage> (*baggage()); b->description = s; setBaggage (b); }

int OctoPunchProcessor::place (int arm, const Sounds& sounds, int at)
{
    const auto old = takes (arm); Takes::Ptr t = new Takes; if (old != nullptr) t->list = old->list;
    int put = 0, where = at < 0 ? t->list.size() : juce::jmin (at, t->list.size());
    for (auto* s : sounds) if (t->list.size() < kMaxTakes) { t->list.insert (where++, s); ++put; }
    if (put < sounds.size()) say ("Eight variations is all a drum can hold.");
    if (put == 0) return 0;
    remember(); ++asked[(size_t) arm]; setTakes (arm, t, old == nullptr);
    return put;
}
void OctoPunchProcessor::moveTake (int from, int take, int to, int at)
{
    if (! juce::isPositiveAndBelow (from, kDrums) || ! juce::isPositiveAndBelow (to, kDrums)) return;
    const auto a = takes (from), b = takes (to);
    if (a == nullptr || ! juce::isPositiveAndBelow (take, a->list.size())) return;
    if (from != to && b != nullptr && b->list.size() >= kMaxTakes) { say ("Eight variations is all a drum can hold."); return; }
    const Sample::Ptr s = a->list[take];
    Takes::Ptr left = new Takes; left->list = a->list; left->list.remove (take);
    Takes::Ptr got = from == to ? left : Takes::Ptr (new Takes); if (from != to && b != nullptr) got->list = b->list;
    if (from == to && at > take) --at;
    if (from == to && (at == take || (at < 0 && take == a->list.size() - 1))) return;
    remember(); ++asked[(size_t) from]; ++asked[(size_t) to];
    got->list.insert (at < 0 ? got->list.size() : juce::jmin (at, got->list.size()), s);
    if (from != to) setTakes (from, left, left->list.isEmpty());
    setTakes (to, got, from != to && b == nullptr);
}
void OctoPunchProcessor::setAside (int arm, int take)
{
    if (! juce::isPositiveAndBelow (arm, kDrums)) return;
    const auto old = takes (arm); if (old == nullptr || ! juce::isPositiveAndBelow (take, old->list.size())) return;
    remember(); ++asked[(size_t) arm];
    auto b = std::make_shared<Baggage> (*baggage()); const Sample::Ptr s = old->list[take]; const String role (arms()[(size_t) arm].role);
    // With the others that were put aside from here, if there are any.
    Spare* home = nullptr; for (auto& x : b->spares) if (x.instrument["role"].toString() == role && x.instrument["samples"].isVoid()) home = &x;
    if (home == nullptr) { auto* o = new juce::DynamicObject; b->spares.push_back ({ juce::var (o), new Takes }); o->setProperty ("role", role); home = &b->spares.back(); }
    Takes::Ptr more = new Takes; more->list = home->takes->list; more->list.addIfNotAlreadyThere (s); home->takes = more;
    Takes::Ptr left = new Takes; left->list = old->list; left->list.remove (take);
    setTakes (arm, left, left->list.isEmpty()); setBaggage (b);
}
static std::shared_ptr<Baggage> without (const Baggage& was, int spare, int sound)
{
    auto b = std::make_shared<Baggage> (was); auto& x = b->spares[(size_t) spare];
    Takes::Ptr left = new Takes; left->list = x.takes->list; left->list.remove (sound); x.takes = left;
    if (left->list.isEmpty()) b->spares.erase (b->spares.begin() + spare);
    return b;
}
static bool isThere (const Baggage& b, int spare, int sound) { return juce::isPositiveAndBelow (spare, (int) b.spares.size()) && juce::isPositiveAndBelow (sound, b.spares[(size_t) spare].takes->list.size()); }
void OctoPunchProcessor::takeBack (int spare, int sound, int arm, int at)
{
    const auto was = baggage(); if (! isThere (*was, spare, sound)) return;
    Sounds one; one.add (was->spares[(size_t) spare].takes->list[sound]);
    if (place (arm, one, at) > 0) setBaggage (without (*was, spare, sound));
}
void OctoPunchProcessor::dropSpare (int spare, int sound) { const auto was = baggage(); if (isThere (*was, spare, sound)) { remember(); setBaggage (without (*was, spare, sound)); } }

void OctoPunchProcessor::audition (Sample::Ptr s) { ++listening; engine.audition.play (s); }
void OctoPunchProcessor::auditionFile (const juce::File& f)
{
    const int ticket = ++listening;
    work ([this, f, ticket]() -> std::function<void()>
    {
        String why; auto s = Sample::fromFile (f, why);
        return [this, s, why, ticket] { if (ticket != listening) return; if (s != nullptr) engine.audition.play (s); else say (why); };
    });
}

// ---------- chopping ----------
static std::shared_ptr<Break> listenTo (Sample::Ptr s, String& why)
{
    if (s == nullptr) return nullptr;
    if (s->missing()) { why = s->name + " is missing."; return nullptr; }
    if (s->seconds() > chop::kMostSeconds) { why = s->name + " is too long to chop (two minutes at most)."; return nullptr; }
    auto b = std::make_shared<Break>(); b->sample = s; b->hits = chop::listen (*s); return b;
}
void OctoPunchProcessor::takeApart (const juce::File& f, TakenApart then)
{
    work ([f, then]() -> std::function<void()> { String why; const auto b = listenTo (Sample::fromFile (f, why), why); return [b, why, then] { then (b, why); }; });
}
void OctoPunchProcessor::takeApart (Sample::Ptr s, TakenApart then)
{
    if (s != nullptr) s = s->untrimmed();
    work ([s, then]() -> std::function<void()> { String why; const auto b = listenTo (s, why); return [b, why, then] { then (b, why); }; });
}
void OctoPunchProcessor::chopUp (Sample::Ptr s, const std::vector<Slice>& slices)
{
    if (s == nullptr) return;
    auto d = chop::deal (slices); std::array<bool, kDrums> mine {};
    for (int i = 0; i < kDrums; ++i)
    {
        auto& x = d.drums[(size_t) i]; if (x.empty()) continue;
        if (value (i, "lock") > 0.5f) { d.spare.insert (d.spare.end(), x.begin(), x.end()); x.clear(); } else { mine[(size_t) i] = true; ++asked[(size_t) i]; }
    }
    if (std::none_of (mine.begin(), mine.end(), [] (bool b) { return b; })) { say ("Nobody's free to play it."); return; }
    std::sort (d.spare.begin(), d.spare.end()); const auto ticket = asked; const auto title = s->name.contains (".") ? s->name.upToLastOccurrenceOf (".", false, false) : s->name;
    work ([this, s, slices, d, mine, ticket, title]() -> std::function<void()>
    {
        // Each is a sound of its own, not a part of the whole loop: other applications can play the kit then, and the waveform shows the slice.
        const auto cut = [&] (int i) { const auto& x = slices[(size_t) i]; return s->cut (x.from, x.to, title + " " + String (i + 1).paddedLeft ('0', 2) + ".wav"); };
        std::array<Takes::Ptr, kDrums> got; Takes::Ptr over = new Takes; int n = 0;
        for (size_t i = 0; i < kDrums; ++i) if (mine[i]) { got[i] = new Takes; for (int k : d.drums[i]) if (auto x = cut (k)) { got[i]->list.add (x); ++n; } }
        for (int k : d.spare) if (auto x = cut (k)) over->list.add (x);
        return [this, got, over, mine, ticket, title, n]
        {
            remember(); const Quietly q (*this); int drums = 0;
            for (int i = 0; i < kDrums; ++i)
            {
                if (! mine[(size_t) i] || asked[(size_t) i] != ticket[(size_t) i] || got[(size_t) i]->list.isEmpty()) continue;
                // As it was on the record, to begin with. The softer slices are softer already, so velocity only chooses.
                for (auto* id : { "level", "pan", "pitch", "attack", "decay", "tone", "peak", "drive", "crush", "wander", "stumble", "reverse", "play" }) { const auto* p = apvts.getParameter (armId (i, id)); set (i, id, p->convertFrom0to1 (p->getDefaultValue())); }
                set (i, "velocity", 0); set (i, "pick", 2); setTakes (i, got[(size_t) i], true); ++drums;
            }
            auto b = std::make_shared<Baggage> (*baggage()); const auto label = "CHOPPED: " + title;
            b->spares.erase (std::remove_if (b->spares.begin(), b->spares.end(), [&] (const Spare& x) { return x.instrument["label"].toString() == label; }), b->spares.end());        // from the last time it was chopped
            if (! over->list.isEmpty()) { auto* o = new juce::DynamicObject; const juce::var v (o); o->setProperty ("role", "unassigned"); o->setProperty ("label", label); b->spares.push_back ({ v, over }); }
            setBaggage (b); { const juce::ScopedLock sl (words); kitName_ = title; }
            const int left = over->list.size(); say (String (n) + (n == 1 ? " slice on " : " slices on ") + String (drums) + (drums == 1 ? " drum." : " drums.") + (left > 0 ? " " + String (left) + " more in BUILD, under SPARE." : String()));
        };
    });
}

// ---------- the crate ----------
juce::File OctoPunchProcessor::crateFolder() const { return crate.folder() != juce::File() ? crate.folder() : crateFolder_; }
void OctoPunchProcessor::openCrate (const juce::File& f)
{
    crateFolder_ = f;
    Places::crate().getParentDirectory().createDirectory();
    Places::crate().replaceWithText (f.getFullPathName());
    say ("Digging through " + f.getFileName() + "...");
    crate.open (f);
}

void OctoPunchProcessor::shuffle (int only)
{
    if (crate.folder() == juce::File() && crateFolder_.isDirectory()) { openCrate (crateFolder_); shuffleWhenReady = only < 0; return; }
    if (crate.digging()) { shuffleWhenReady = shuffleWhenReady || only < 0; return; }
    if (crate.size() == 0) { say ("Choose a folder of samples first."); return; }

    std::array<juce::Array<juce::File>, kDrums> picks; std::array<juce::int64, kDrums> seeds {}; bool anyone = false;
    for (int i = 0; i < kDrums; ++i)
    {
        if (only >= 0 ? i != only : value (i, "lock") > 0.5f) continue;
        anyone = true; seeds[(size_t) i] = dice.nextInt64(); ++asked[(size_t) i];
        for (int t = 0; t < 4; ++t) picks[(size_t) i].add (crate.pick (i, dice));      // spares, in case one can't be read
    }
    if (! anyone) { say ("Everybody is locked."); return; }
    remember();
    const auto ticket = asked;
    work ([this, picks, seeds, ticket, only]() -> std::function<void()>
    {
        std::array<Sample::Ptr, kDrums> got; String why;
        for (size_t i = 0; i < kDrums; ++i) for (const auto& f : picks[i]) if (got[i] == nullptr && f != juce::File()) got[i] = Sample::fromFile (f, why);
        return [this, got, seeds, ticket, only]
        {
            for (int i = 0; i < kDrums; ++i)
            {
                const auto s = got[(size_t) i];
                if (s == nullptr || asked[(size_t) i] != ticket[(size_t) i]) continue;
                Trim own;
                if (s->seconds() > 1.8 && kindOf (juce::File (s->path)) == kLoop)     // it's a break: play one sixteenth of it
                {
                    juce::Random r (seeds[(size_t) i]); const int slice = r.nextInt (16);
                    own.start = (float) slice / 16; own.end = (float) (slice + 1) / 16;
                }
                Takes::Ptr t = new Takes; t->list.add (own == Trim() ? s : s->with (own));
                setTakes (i, t, true);
            }
            if (only < 0) { { const juce::ScopedLock sl (words); kitName_ = "Lucky dip"; } auto b = std::make_shared<Baggage>(); for (size_t i = 0; i < kDrums; ++i) b->from[i] = baggage()->from[i]; setBaggage (b); }
            soundsChanged++;
            say (only < 0 ? String ("New drums. UNDO if you hate them.") : String (arms()[(size_t) only].name) + ": " + (got[(size_t) only] != nullptr ? got[(size_t) only]->name : String ("nothing readable")));
        };
    });
}

// ---------- Grid Theory ----------
String OctoPunchProcessor::gridTheoryProfile (const std::function<int (int, bool)>& note, int channel)
{
    static constexpr const char* names[] { "Kick", "Snare", "Hat", "Open", "Tom L", "Tom R", "FX", "Clap", "Ride", "Crash" };
    static constexpr const char* macros[] { "Punch", "Squeeze", "Ink", "Dive", "Kit pitch", "Snip", "Slop", "Level" };
    String s ("# Octo Punch, by Slop Factory. Written by the plugin: choose it in Grid Theory's instrument list.\nname = Octo Punch\n");
    if (channel > 0) s << "channel = " << channel << "\n";
    juce::Array<int> used; int count = 0;
    for (const bool also : { false, true })
        for (int i = 0; i < kDrums; ++i)
            if (const int n = note (i, also); n >= 0 && ! used.contains (n) && count < 16)
            {
                used.add (n); ++count;
                s << "drum " << n << " = " << (String (names[i]) + (also ? " 2" : "")) << "\n";
            }
    for (int k = 0; k < kMacros; ++k) s << "cc " << (kFirstCc + k) << " = " << macros[k] << "\n";
    return s;
}
juce::Result OctoPunchProcessor::tellGridTheory() const
{
    const auto text = gridTheoryProfile ([this] (int i, bool also) { return juce::roundToInt (value (i, also ? "also" : "note")); }, juce::roundToInt (value (String ("channel"))));
    if (const auto r = Places::gridTheory().createDirectory(); r.failed()) return r;
    return Places::gridTheory().getChildFile ("Octo Punch.txt").replaceWithText (text) ? juce::Result::ok() : juce::Result::fail ("Couldn't write Grid Theory's profile.");
}
void OctoPunchProcessor::gridTheoryNotes()
{
    for (int i = 0; i < kDrums; ++i) { set (i, "note", (float) arms()[(size_t) i].note); set (i, "also", (float) arms()[(size_t) i].also); }
}

void OctoPunchProcessor::say (const String& s) { { const juce::ScopedLock sl (words); news_ = s; } newsCount++; }

// ---------- the project ----------
void OctoPunchProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto k = collect();
    auto* all = new juce::DynamicObject; const juce::var params (all);
    for (auto* q : getParameters()) if (const auto* p = dynamic_cast<const juce::RangedAudioParameter*> (q)) all->setProperty (p->paramID, p->convertFrom0to1 (p->getValue()));
    auto* o = new juce::DynamicObject; k.project = juce::var (o);
    o->setProperty ("params", params); o->setProperty ("chosen", chosen.load()); o->setProperty ("shades", shades.load()); o->setProperty ("mixing", mixing.load());
    String why;
    KitFile::write (k, true, out, why);
}

void OctoPunchProcessor::setStateInformation (const void* data, int size)
{
    String why;
    const auto k = KitFile::read (data, (size_t) size, true, why);
    if (k == nullptr || ! k->ours) return;
    apply (*k, false);
    const auto params = k->project["params"];
    for (auto* q : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (q))
        {
            const auto v = params[juce::Identifier (p->paramID)];
            const bool number = v.isDouble() || v.isInt() || v.isInt64();
            const float plain = number && std::isfinite ((double) v) ? (float) v : p->convertFrom0to1 (p->getDefaultValue());
            p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().getRange().clipValue (plain)));
        }
    for (auto& c : engine.cc) c = -1;
    chosen = juce::jlimit (0, kDrums - 1, (int) k->project["chosen"]); shades = (bool) k->project["shades"]; mixing = (bool) k->project["mixing"];
    juce::StringArray lost;
    for (const auto& s : k->slots) if (s.takes != nullptr) for (auto* t : s.takes->list) if (t->missing()) lost.addIfNotAlreadyThere (t->name);
    if (! lost.isEmpty()) say ("Missing: " + lost.joinIntoString (", "));
}

juce::AudioProcessorEditor* OctoPunchProcessor::createEditor() { return new OctoPunchEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OctoPunchProcessor(); }
