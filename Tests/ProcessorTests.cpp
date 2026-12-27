// The whole plugin, short of a DAW: loading, kits, projects, outputs, shuffling. Run with the names of some tests to do only those, or a folder to leave a kit in it for tools/check-kit.mjs.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Skin.h"
#include "Check.h"
#include <thread>
#if JUCE_MAC
 #define Point MacPoint      // it has its own
 #define Component MacComponent
 #include <CoreFoundation/CoreFoundation.h>
 #undef Point
 #undef Component
#endif
using namespace octo; using juce::File; using juce::String;

// The tests run on a thread of their own, with the real message loop going on underneath, as in a DAW.
static void on (std::function<void()> f) { juce::MessageManager::getInstance()->callFunctionOnMessageThread ([] (void* p) -> void* { (*static_cast<std::function<void()>*> (p))(); return nullptr; }, &f); }
static bool until (std::function<bool()> f, int ms = 8000)
{
    for (int t = 0; t < ms; t += 5) { bool yes = false; on ([&] { yes = f(); }); if (yes) return true; juce::Thread::sleep (5); }
    return false;
}
static File room, left;
static File wav (const String& name, double hz, double secs = 0.25, int channels = 1)
{
    const auto f = room.getChildFile (name); f.getParentDirectory().createDirectory(); f.deleteFile();
    const int n = (int) (44100 * secs); juce::AudioBuffer<float> b (channels, n);
    for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / 44100));
    std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (f);
    auto w = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (44100).withNumChannels (channels).withBitsPerSample (24)); w->writeFromAudioSampleBuffer (b, 0, n);
    return f;
}
struct Plug
{
    std::unique_ptr<OctoPunchProcessor> p;
    Plug() { on ([&] { p = std::make_unique<OctoPunchProcessor>(); p->setPlayConfigDetails (0, 2, 48000, 256); p->prepareToPlay (48000, 256); }); }
    ~Plug() { on ([&] { p.reset(); }); }
    OctoPunchProcessor* operator->() { return p.get(); }
    juce::AudioBuffer<float> play (std::vector<int> notes, int n = 9600, float v = 1)
    {
        juce::AudioBuffer<float> all (juce::jmax (2, p->getTotalNumOutputChannels()), n); all.clear();
        on ([&] { p->reset(); for (int at = 0; at < n; at += 256) { juce::MidiBuffer m; if (at == 0) for (int k : notes) m.addEvent (juce::MidiMessage::noteOn (1, k, v), 0); juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), all.getNumChannels(), at, juce::jmin (256, n - at)); p->processBlock (b, m); } });
        return all;
    }
    int count (int arm) { int n = 0; on ([&] { const auto t = p->takes (arm); n = t == nullptr ? 0 : t->list.size(); }); return n; }
    String name (int arm, int take = 0) { String s; on ([&] { if (const auto t = p->takes (arm)) if (take < t->list.size()) s = t->list[take]->name; }); return s; }
};
static float differ (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) { float d = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) d = juce::jmax (d, std::abs (a.getSample (c, i) - b.getSample (c, i))); return d; }

static void factory()
{
    Plug p; for (int k = 0; k < factoryKitNames().size(); ++k) { on ([&] { p->loadFactory (k); }); for (int i = 0; i < kDrums; ++i) { CHECK (p.count (i) > 0); const float m = p.play ({ arms()[(size_t) i].note }).getMagnitude (0, 9600); CHECK (m > 0.02f); CHECK (m <= 1.0f); } }
}
static void loading()
{
    Plug p; const auto a = wav ("a.wav", 200), b = wav ("b.wav", 400, 0.25, 2), c = wav ("c.wav", 600); const auto bad = room.getChildFile ("bad.wav"); bad.replaceWithText ("not a sound");
    on ([&] { p->load (1, { a }, false); }); CHECK (until ([&] { const auto t = p->takes (1); return t != nullptr && t->list[0]->name == "a.wav"; }));
    on ([&] { p->load (1, { b, c }, true); }); CHECK (until ([&] { return p->takes (1)->list.size() == 3; }));
    on ([&] { p->load (1, { bad }, false); }); CHECK (until ([&] { return p->news().contains ("bad.wav"); })); CHECK (p.count (1) == 3);       // a bad file leaves what was there
    on ([&] { p->removeTake (1, 0); }); CHECK (p.count (1) == 2); CHECK (p.name (1) == "b.wav");
    on ([&] { p->goBack(); }); CHECK (p.count (1) == 3);
    on ([&] { p->load (4, { a }, false); p->load (4, { c }, false); }); CHECK (until ([&] { return ! p->isLoading(); })); juce::Thread::sleep (30); CHECK (p.name (4) == "c.wav");      // the last one asked for wins
    // ten files at once find their own places
    juce::Array<File> heap; for (auto* n : { "Kick 808.wav", "SD tight.wav", "Closed Hat.wav", "OH long.wav", "Low Tom.wav", "Hi Tom.wav", "Zap FX.wav", "Clap room.wav", "Ride 20in.wav", "Crash big.wav" }) heap.add (wav (n, 300));
    on ([&] { p->loadHeap (heap); }); CHECK (until ([&] { const auto t = p->takes (0); return t != nullptr && t->list[0]->name == "Kick 808.wav"; }));
    for (int i = 0; i < kDrums; ++i) { CHECK (p.count (i) == 1); CHECK (p.name (i) == heap[i].getFileName()); }
}
static void projects()
{
    juce::MemoryBlock saved; juce::AudioBuffer<float> before; const auto a = wav ("gone/first.wav", 220), b = wav ("gone/second.wav", 330);
    std::map<String, float> values;
    {
        Plug p; on ([&] { p->load (0, { a, b }, false); }); CHECK (until ([&] { return p->takes (0)->list.size() == 2; }));
        on ([&]
        {
            juce::Random d (3); for (auto* q : p->getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) if (! r->paramID.contains ("mute") && ! r->paramID.contains ("solo") && ! r->paramID.contains ("channel")) r->setValueNotifyingHost (r->convertTo0to1 (r->convertFrom0to1 (d.nextFloat())));
            for (auto* id : { "wander", "stumble", "attack", "start", "reverse", "pick" }) p->set (0, id, 0); p->set (0, "end", 100); p->set (0, "decay", 10000); p->set (0, "level", 0); p->set (0, "out", 0); p->set (0, "tone", 0); p->set (0, "note", 60); p->set (String ("slop"), 0); p->set (String ("level"), 0); p->set (String ("snip"), 0);
            p->chosen = 5; p->shades = true; for (auto* q : p->getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) values[r->paramID] = r->getValue();
        });
        before = p.play ({ 60 }); CHECK (before.getMagnitude (0, 9600) > 0.05f); on ([&] { p->getStateInformation (saved); });
    }
    CHECK (a.getParentDirectory().deleteRecursively());        // the samples have gone from the disk
    Plug q; on ([&] { q->setStateInformation (saved.getData(), (int) saved.getSize()); });
    CHECK (q.count (0) == 2); CHECK (q.name (0, 1) == "second.wav"); CHECK (q->chosen == 5 && q->shades);
    float worst = 0; String which; on ([&] { for (auto* x : q->getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (x)) if (const float d = std::abs (r->getValue() - values[r->paramID]); d > worst) { worst = d; which = r->paramID; } }); if (worst > 1.0e-4f) std::cout << "        " << which << " moved by " << worst << "\n"; CHECK (worst < 1.0e-4f);
    CHECK (differ (before, q.play ({ 60 })) < 1.0e-4f);
    // rubbish and half a project change nothing and don't crash
    on ([&] { const char junk[] = "PK\3\4 nonsense"; q->setStateInformation (junk, sizeof junk); q->setStateInformation (saved.getData(), (int) saved.getSize() / 2); q->setStateInformation (nullptr, 0); }); CHECK (q.count (0) == 2);
}
static void missing()
{
    // One sample was too big to carry (as if), so only its path is there. It is remembered, and said to be missing.
    std::array<Takes::Ptr, 1> t; Kit k; k.name = "Lost"; k.ours = true; Sample::Ptr s = new Sample; s->name = "lost.wav"; s->path = room.getChildFile ("nowhere/lost.wav").getFullPathName(); k.slots[0].takes = new Takes; k.slots[0].takes->list.add (s);
    juce::MemoryBlock b; String why; if (KitFile::write (k, true, b, why)) { const auto r = KitFile::read (b.getData(), b.getSize(), true, why); CHECK (r != nullptr); if (r != nullptr) { CHECK (r->slots[0].takes != nullptr && r->slots[0].takes->list[0]->missing()); CHECK (r->slots[0].takes->list[0]->name == "lost.wav"); } }
    else CHECK (false);
}
static void kits()
{
    Plug p; const auto a = wav ("mine kick.wav", 111), b = wav ("mine kick 2.wav", 222, 0.1, 2);
    on ([&] { p->load (0, { a, b }, false); }); CHECK (until ([&] { return p->takes (0) != nullptr && p->takes (0)->list.size() == 2; }));
    on ([&] { p->set (0, "pitch", -3); p->set (3, "choke", 2); p->set (String ("ink"), 40); p->set (0, "note", 60); p->set (2, "mute", 1); });
    const auto f = OctoPunchProcessor::kitFile ("Test Kit"); bool ok = false; on ([&] { ok = p->saveKit (f, "Test Kit"); }); CHECK (ok); CHECK (f.existsAsFile());
    juce::MemoryBlock raw; f.loadFileAsData (raw); const juce::ZipFile zip (f); CHECK (zip.getNumEntries() > 2);
    for (int i = 0; i < zip.getNumEntries(); ++i) if (zip.getEntry (i)->filename.endsWith (".json")) { const std::unique_ptr<juce::InputStream> in (const_cast<juce::ZipFile&> (zip).createStreamForEntry (i)); CHECK (! in->readEntireStreamAsString().contains (room.getFullPathName())); }      // nobody else needs to know where you keep things
    a.deleteFile(); b.deleteFile();
    Plug q; on ([&] { CHECK (q->savedKits().contains ("Test Kit")); q->loadKitFile (f); }); CHECK (until ([&] { return q->kitName() == "Test Kit"; }));
    CHECK (q.count (0) == 2); on ([&] { NEAR (q->value (0, "pitch"), -3, 0.01); NEAR (q->value (3, "choke"), 2, 0); NEAR (q->value (String ("ink")), 40, 0.1); NEAR (q->value (0, "note"), 36, 0); NEAR (q->value (2, "mute"), 0, 0); });   // notes and mutes are the project's, not the kit's
    // a locked arm sits it out
    on ([&] { q->loadFactory (1); q->set (5, "lock", 1); }); const auto was = q.name (5); on ([&] { q->loadFactory (3); }); CHECK (q.name (5) == was); CHECK (q.name (0) != "mine kick.wav");
    for (auto [in, out] : { std::pair { "  a/b:c  ", "" }, { "Fine Name", "Fine Name" } }) { const auto n = KitFile::tidyName (in); CHECK (! n.containsAnyOf ("/\\:")); if (*out) CHECK (n == out); }
    if (left != File()) { left.createDirectory(); f.copyFileTo (left.getChildFile ("octo.kit.zip")); }
}
// Test Kit again, but rewritten by slopfactory-core: tools/check.sh puts it here.
static void fromCore (const File& f)
{
    juce::MemoryBlock b; CHECK (f.loadFileAsData (b)); String why; const auto k = KitFile::read (b.getData(), b.getSize(), false, why); CHECK (k != nullptr); if (k == nullptr) { std::cout << why << "\n"; return; }
    CHECK (k->name == "Test Kit"); for (auto& s : k->slots) CHECK (s.takes != nullptr && ! s.takes->list[0]->missing()); CHECK (k->slots[0].takes->list.size() == 2); CHECK (k->ours); NEAR (k->slots[0].values["pitch"], -3, 0.01);
}
// The mixer: the echo keeps the DAW's time, and all of it is kept with kits, projects and undo.
static void mixing()
{
    struct Clock : juce::AudioPlayHead { double bpm = 120; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); return i; } } clock;
    Plug p; const auto a = wav ("blip.wav", 500, 0.02); on ([&] { p->emptyKit(); p->setPlayHead (&clock); p->load (0, { a }, false); }); CHECK (until ([&] { return p->takes (0) != nullptr; }));
    on ([&] { p->set (0, "echo", 100); p->set (String ("echoRepeats"), 0); p->set (String ("echoTime"), 5); });
    const auto comesBack = [&] { const auto b = p.play ({ 36 }, 60000); for (int i = 4000; i < 60000; ++i) if (std::abs (b.getSample (0, i)) > 0.05f) return i; return -1; };
    NEAR (comesBack(), 24000, 80); clock.bpm = 60; NEAR (comesBack(), 48000, 80); clock.bpm = 90; on ([&] { p->set (String ("echoTime"), 3); }); NEAR (comesBack(), 16000, 80);
    clock.bpm = 5; on ([&] { p->set (String ("echoTime"), 7); }); CHECK (std::isfinite (p.play ({ 36 }, 9600).getMagnitude (0, 9600)));       // 24 seconds would not fit

    const std::vector<std::pair<String, float>> set { { "a1_echo", 100 }, { "a2_cave", 35 }, { "a3_smash", 65 }, { "a4_through", 4 }, { "amount", 33 }, { "echoTime", 7 }, { "caveSize", 91 }, { "caveLevel", -9 }, { "smashGrit", 77 } };
    const auto same = [&] (OctoPunchProcessor& x) { on ([&] { for (auto& [id, v] : set) NEAR (x.value (id), v, 0.1); }); };
    juce::MemoryBlock project; on ([&] { for (auto& [id, v] : set) p->set (id, v); p->mixing = true; p->getStateInformation (project); CHECK (p->saveKit (OctoPunchProcessor::kitFile ("Mixed"), "Mixed")); });
    on ([&] { p->loadFactory (0); CHECK (p->value (String ("amount")) > 79); CHECK (p->value (0, "echo") < 1); p->goBack(); }); same (*p.p);
    Plug q; on ([&] { q->loadKitFile (OctoPunchProcessor::kitFile ("Mixed")); }); CHECK (until ([&] { return q->kitName() == "Mixed"; })); same (*q.p); CHECK (! q->mixing);
    Plug r; on ([&] { r->setStateInformation (project.getData(), (int) project.getSize()); }); same (*r.p); CHECK (r->mixing);
    on ([&] { p->setPlayHead (nullptr); });
}
static void outputs()
{
    Plug p; CHECK (p->getBusCount (false) == 11);
    on ([&] { p->releaseResources(); auto l = p->getBusesLayout(); for (int i = 1; i <= kDrums; ++i) l.outputBuses.set (i, juce::AudioChannelSet::stereo()); CHECK (p->setBusesLayout (l)); p->prepareToPlay (48000, 256); p->set (1, "out", 1); });
    CHECK (p->getTotalNumOutputChannels() == 22);
    auto b = p.play ({ 38 }); CHECK (b.getMagnitude (0, 0, 9600) < 0.001f); CHECK (b.getMagnitude (4, 0, 9600) > 0.05f); b = p.play ({ 36 }); CHECK (b.getMagnitude (0, 0, 9600) > 0.05f); CHECK (b.getMagnitude (2, 0, 9600) < 0.001f);
    on ([&] { p->set (0, "solo", 1); p->set (1, "out", 0); }); CHECK (p.play ({ 38 }).getMagnitude (0, 0, 9600) < 0.001f); on ([&] { p->set (0, "solo", 0); p->set (1, "mute", 1); }); CHECK (p.play ({ 38 }).getMagnitude (0, 0, 9600) < 0.001f);
}
static void shuffling()
{
    const auto dig = room.getChildFile ("crate");
    for (int i = 0; i < 6; ++i) for (auto* n : { "kicks/kick", "snares/snare", "hats/closed hat", "hats/open hat", "toms/tom", "fx/zap", "claps/clap", "cymbals/ride", "cymbals/crash" }) wav ("crate/" + String (n) + " " + String (i) + ".wav", 100 + 50 * i, 0.05);
    Plug p; on ([&] { p->set (7, "lock", 1); p->loadHeap ({ dig }); }); const auto clap = p.name (7);
    CHECK (until ([&] { return p->kitName() == "Lucky dip"; })); CHECK (p.name (0).startsWith ("kick")); CHECK (p.name (1).startsWith ("snare")); CHECK (p.name (2).startsWith ("closed hat")); CHECK (p.name (3).startsWith ("open hat")); CHECK (p.name (4).startsWith ("tom")); CHECK (p.name (6).startsWith ("zap")); CHECK (p.name (7) == clap); CHECK (p.name (kRideDrum).startsWith ("ride")); CHECK (p.name (kCrashDrum).startsWith ("crash"));
    juce::StringArray kicks; for (int i = 0; i < 12; ++i) { const int s = p->soundsChanged; on ([&] { p->shuffle (0); }); CHECK (until ([&] { return p->soundsChanged != s; })); kicks.addIfNotAlreadyThere (p.name (0)); CHECK (p.name (0).startsWith ("kick")); } CHECK (kicks.size() > 2);
    const auto snare = p.name (1); on ([&] { p->shuffle(); }); CHECK (until ([&] { return ! p->isLoading() && p->news().contains ("UNDO"); })); on ([&] { p->goBack(); }); CHECK (p.name (1) == snare); CHECK (p.name (7) == clap);
    CHECK (Places::crate().loadFileAsString() == dig.getFullPathName());
}
static void midiControl()
{
    Plug p; const auto send = [&] (int v) { on ([&] { juce::AudioBuffer<float> b (2, 64); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (1, 22, v), 0); p->processBlock (b, m); }); };
    send (127); on ([&] { NEAR (p->macroNow (2), 100, 0.1); }); on ([&] { p->set (String ("ink"), 30); juce::AudioBuffer<float> b (2, 64); juce::MidiBuffer m; p->processBlock (b, m); NEAR (p->macroNow (2), 30, 0.1); });
}
static void gridTheory()
{
    Plug p; on ([&] { CHECK (p->tellGridTheory().wasOk()); }); const auto s = Places::gridTheory().getChildFile ("Octo Punch.txt").loadFileAsString();
    for (auto* l : { "name = Octo Punch", "drum 36 = Kick", "drum 51 = Ride", "drum 49 = Crash", "cc 20 = Punch" }) CHECK (s.contains (l));
    on ([&] { p->set (0, "note", 1); p->gridTheoryNotes(); for (int i = 0; i < kDrums; ++i) NEAR (p->value (i, "note"), arms()[(size_t) i].note, 0); });
}
static void window()
{
    Plug p; std::unique_ptr<juce::AudioProcessorEditor> e; on ([&] { e.reset (p->createEditor()); static_cast<OctoPunchEditor*> (e.get())->board.wear (skins::underTheSea); });      // the others have a test of their own
    const auto shot = [&] (bool still = true) { on ([&] { auto* o = static_cast<OctoPunchEditor*> (e.get()); if (still) o->board.stage.tick (0.016); o->board.look_(); const auto i = o->createComponentSnapshot (o->getLocalBounds()); CHECK (i.isValid()); }); };
    shot(); for (int i = 0; i < kDrums; ++i) { on ([&] { static_cast<OctoPunchEditor*> (e.get())->board.choose (i); p->engine.tap (i, 1); }); p.play ({ 36 + i }, 512); shot(); }
    on ([&] { p->emptyKit(); }); shot();
    // the mixer: opened by the switch or by a project, and its controls are the same ones
    on ([&] { auto& b = static_cast<OctoPunchEditor*> (e.get())->board; CHECK (! b.mixer.isVisible()); b.showMixer (true); CHECK (p->mixing && b.mixer.isVisible()); }); p->loadFactory (2); for (int i = 0; i < kDrums; ++i) { on ([&] { p->engine.tap (i, 1); }); p.play ({ 36 + i }, 512); shot(); }
    on ([&] { auto& b = static_cast<OctoPunchEditor*> (e.get())->board; p->set (3, "level", -20); for (auto* c : b.mixer.strips[3]->getChildren()) if (auto* f = dynamic_cast<Fader*> (c)) { NEAR (f->getValue(), -20, 0.11); f->setValue (-6, juce::sendNotificationSync); } NEAR (p->value (3, "level"), -6, 0.11);
                p->mixing = false; b.look_(); CHECK (! b.mixer.isVisible()); });
    // choosing another arm must not move anything
    on ([&] { p->set (0, "pitch", 5); p->set (1, "pitch", -5); auto& b = static_cast<OctoPunchEditor*> (e.get())->board; b.choose (0); b.choose (1); b.choose (0); NEAR (p->value (0, "pitch"), 5, 0.01); NEAR (p->value (1, "pitch"), -5, 0.01); });
    // and the same with the painter on its own thread, while everything it might look at is changing
    int drawn = 0; for (int i = 0; i < 250; ++i) { on ([&] { auto& s = static_cast<OctoPunchEditor*> (e.get())->board.stage; p->engine.seen[(size_t) (i % kDrums)].hits++; drawn += s.advance (0.016); if (i % 9 == 0) p->loadFactory (i % 5); if (i % 11 == 0) s.soundsChanged(); }); juce::Thread::sleep (4); if (i % 25 == 0) shot (false); }
    CHECK (drawn > 20); on ([&] { e.reset(); e.reset (p->createEditor()); static_cast<OctoPunchEditor*> (e.get())->board.wear (skins::underTheSea); static_cast<OctoPunchEditor*> (e.get())->board.stage.advance (0.016); });     // closed in the middle of a frame
    on ([&] { e.reset(); });
}
static void skinsToo()
{
    Plug p; std::unique_ptr<juce::AudioProcessorEditor> e; const auto board = [&]() -> Board& { return static_cast<OctoPunchEditor*> (e.get())->board; };
    on ([&] { e.reset (p->createEditor()); CHECK (board().wearing == skins::fightNight && board().view != nullptr); });        // nobody has chosen yet
    const auto shot = [&] { on ([&] { board().drummer().tick (0.016); board().look_(); const auto i = e->createComponentSnapshot (e->getLocalBounds()); CHECK (i.isValid()); }); };
    const auto state = [&] { String s; on ([&] { juce::MemoryBlock m; p->getStateInformation (m); s = m.toBase64Encoding(); }); return s; };
    for (bool mixing : { false, true }) for (int skin = skins::kSkins; --skin >= 0;) { on ([&] { p->mixing = mixing; board().look_(); }); const auto sound = state(); on ([&] { board().wear (skin); board().look_(); CHECK (board().wearing == skin); }); CHECK (state() == sound); CHECK (p->mixing == mixing); }       // looks only
    on ([&] { p->mixing = false; board().look_(); });
    for (int skin = 0; skin < skins::kSkins; ++skin)
    {
        on ([&] { board().wear (skin); board().choose (0); board().choose (5); board().choose (0); }); shot();
        for (int page = 0; page < (skin == skins::underTheSea ? 1 : skin == skins::fightNight ? 6 : 3); ++page)
        {
            on ([&] { if (board().view != nullptr) board().view->turnTo (page); }); shot();
            on ([&] { for (int size : { 840, 1680 }) { e->setSize (size, size * 5 / 7); const auto i = e->createComponentSnapshot (e->getLocalBounds()); CHECK (i.isValid()); } e->setSize (1120, 800); });
            for (int i = 0; i < kDrums; ++i) { on ([&] { p->engine.tap (i, 1); }); p.play ({ 36 + i }, 512); shot(); }
            on ([&] { p->emptyKit(); }); shot(); on ([&] { p->loadFactory (page % 5); }); shot();
        }
        // nods off when nobody plays, and wakes up
        if (skin != skins::underTheSea) on ([&] { auto& d = board().drummer(); for (int i = 0; i < 900; ++i) d.tick (0.016); CHECK (d.asleep()); p->engine.seen[2].hits++; for (int i = 0; i < 60; ++i) d.tick (0.016); CHECK (! d.asleep()); });
        // its controls are the same controls
        if (skin != skins::underTheSea) on ([&]
        {
            board().view->turnTo (skin == skins::fightNight ? 0 : 1); board().choose (3); board().look_(); int found = 0;
            for (auto* c : board().view->getChildren()) if (auto* k = dynamic_cast<Ctl*> (c); k != nullptr && k->isVisible() && k->name == "PITCH")
            {
                ++found; p->set (3, "pitch", 4); NEAR (k->slider.getValue(), 4, 0.01); k->slider.setValue (-3, juce::sendNotificationSync); NEAR (p->value (3, "pitch"), -3, 0.01);
                p->set (4, "pitch", 7); board().choose (4); board().look_(); NEAR (k->slider.getValue(), 7, 0.01); NEAR (p->value (3, "pitch"), -3, 0.01); NEAR (p->value (4, "pitch"), 7, 0.01);
            }
            CHECK (found == 1);
        });
    }
    // it's remembered, and a file with nonsense in it does no harm
    for (int skin : { (int) skins::sheetRed, (int) skins::fightNight }) on ([&] { skins::save (skin); e.reset(); e.reset (p->createEditor()); CHECK (board().wearing == skin); });
    on ([&] { Places::skin().replaceWithText ("Plaid"); CHECK (skins::load() == skins::fightNight); });
    // the painter on its own thread, with the kit, the page and the skin changing under it
    int drawn = 0; for (int i = 0; i < 300; ++i)
    {
        on ([&] { p->engine.seen[(size_t) (i % kDrums)].hits++; drawn += board().drummer().advance (0.016); if (i % 9 == 0) p->loadFactory (i % 5); if (i % 13 == 0 && board().view != nullptr) board().view->turnTo (i / 13 % 3); if (i % 40 == 39) board().wear (i / 40 % skins::kSkins); board().look_(); });
        juce::Thread::sleep (4);
    }
    CHECK (drawn > 20);
    for (int skin = 0; skin < skins::kSkins; ++skin) on ([&] { board().wear (skin); board().drummer().advance (0.016); e.reset(); e.reset (p->createEditor()); });       // closed in the middle of a frame
    on ([&] { e.reset(); });
}
static juce::var manifestOf (const File&); static juce::var instrument (const juce::var&, const String&);
static File zipOf (const String&, const String&, const String&, const std::vector<std::pair<String, File>>&, const String& extra = {}, const String& extraText = {});
// Turning a knob is a step back too: one for each turn, and none for the plugin's own doings.
static void steps()
{
    Plug p; const auto turn = [&] (const String& id, std::vector<float> to) { on ([&] { auto& q = *p->apvts.getParameter (id); q.beginChangeGesture(); for (float v : to) q.setValueNotifyingHost (q.convertTo0to1 (v)); q.endChangeGesture(); }); };
    const auto now = [&] (const char* id) { float v = 0; on ([&] { v = p->value (String (id)); }); return v; }; const auto back = [&] { bool yes = false; on ([&] { yes = p->goBack(); }); return yes; };
    CHECK (! back());
    turn ("a1_pitch", { 1, 2, 5 }); turn ("a2_drive", { 40 }); turn ("ink", { 30 }); turn ("echoRepeats", { 80 }); turn ("a1_reverse", { 1 });
    CHECK (back()); NEAR (now ("a1_reverse"), 0, 0); NEAR (now ("echoRepeats"), 80, 0.1); CHECK (back()); NEAR (now ("echoRepeats"), 40, 0.1); CHECK (back()); NEAR (now ("ink"), 0, 0.1); NEAR (now ("a2_drive"), 40, 0.1);
    CHECK (back()); NEAR (now ("a2_drive"), 0, 0.1); NEAR (now ("a1_pitch"), 5, 0.01); CHECK (back()); NEAR (now ("a1_pitch"), 0, 0.01); CHECK (! back());
    // straight away again is the same step, later is another; nowhere is none
    turn ("a1_pitch", { 1 }); turn ("a1_pitch", { 2 }); juce::Thread::sleep (700); turn ("a1_pitch", { 3 }); turn ("a3_tone", {}); turn ("a3_tone", { 20, 0 }); CHECK (back()); NEAR (now ("a1_pitch"), 2, 0.01); CHECK (back()); NEAR (now ("a1_pitch"), 0, 0.01); CHECK (! back());
    // mute, solo and notes belong to the project; a throw from the Launchpad comes back by itself
    turn ("a1_mute", { 1 }); on ([&] { p->set (0, "note", 50); p->setInPassing ("ink", 90); p->setInPassing ("ink", 0); }); CHECK (! back());
    // the complaint: a new kit, then some knobs, then UNDO. The kit stays.
    on ([&] { p->loadFactory (3); }); const auto snare = p.name (1); turn ("a2_level", { -12 }); CHECK (back()); CHECK (p.name (1) == snare); NEAR (now ("a2_level"), -5, 0.1); CHECK (back()); CHECK (p.name (1) != snare); CHECK (! back());
    // there is an end to it, sooner for sounds than for knobs
    int n = 0; on ([&] { for (int i = 0; i < 300; ++i) { p->remember(); p->setInPassing ("a1_pitch", (float) (i % 40) * 0.5f - 9.9f); } while (p->goBack()) ++n; }); CHECK (n > 100 && n <= 200);
    n = 0; on ([&] { for (int i = 0; i < 80; ++i) p->loadFactory (i % 5); while (p->goBack()) ++n; }); CHECK (n >= 28 && n <= 30);
    // and through the window's own controls, whichever skin it wears
    std::unique_ptr<juce::AudioProcessorEditor> e; on ([&] { e.reset (p->createEditor()); auto& b = static_cast<OctoPunchEditor*> (e.get())->board; b.wear (skins::fightNight); b.choose (3); b.look_();
        for (auto* c : b.view->getChildren()) if (auto* k = dynamic_cast<Ctl*> (c); k != nullptr && k->isVisible() && k->name == "PITCH") { k->value.setText ("7", juce::sendNotificationSync); NEAR (p->value (3, "pitch"), 7, 0.01); CHECK (p->goBack()); NEAR (p->value (3, "pitch"), 0, 0.01); ++n; }
        CHECK (n > 28); e.reset(); });
}
// A variation's own part, tuning and level: they go wherever it goes.
static void trims()
{
    Plug p; const auto a = wav ("a.wav", 200, 1), b = wav ("b.wav", 400, 1), c = wav ("c.wav", 600, 1); on ([&] { p->emptyKit(); p->load (0, { a, b, c }, false); }); CHECK (until ([&] { return p.count (0) == 3; }));
    const auto of = [&] (int arm, int take) { Trim t; on ([&] { t = p->trimOf (arm, take); }); return t; }; const Trim mine { 0.25f, 0.5f, 7, -4.5f };
    on ([&] { p->touch ("x"); p->setTrim (0, 1, mine); p->settle ("x"); }); CHECK (of (0, 1) == mine); CHECK (of (0, 0) == Trim()); CHECK (of (0, 2) == Trim());
    on ([&] { p->goBack(); }); CHECK (of (0, 1) == Trim()); on ([&] { p->touch ("x"); p->setTrim (0, 1, mine); p->settle ("x"); p->moveTake (0, 1, 4); }); CHECK (of (4, 0) == mine); on ([&] { p->setAside (4, 0); p->takeBack (0, 0, 0, 0); }); CHECK (of (0, 0) == mine); CHECK (p.name (0) == "b.wav");
    // the same file twice, trimmed two ways, there and back in a kit; and it is only in there once
    const Trim other { 0.5f, 1, -3, 2 }; on ([&] { OctoPunchProcessor::Sounds s; s.add (p->takes (0)->list[0]); p->place (0, s, 1); p->setTrim (0, 1, other); });
    const auto f = OctoPunchProcessor::kitFile ("Trimmed"); on ([&] { p->set (String ("match"), 1); CHECK (p->saveKit (f, "Trimmed")); p->loadFactory (1); NEAR (p->value (String ("match")), 0, 0); p->loadKitFile (f); }); CHECK (until ([&] { return p->kitName() == "Trimmed"; }));
    const auto close = [] (Trim x, Trim y) { return std::abs (x.start - y.start) + std::abs (x.end - y.end) + std::abs (x.pitch - y.pitch) + std::abs (x.level - y.level) < 1.0e-4f; };
    CHECK (p.count (0) == 4); CHECK (close (of (0, 0), mine)); CHECK (close (of (0, 1), other)); CHECK (of (0, 2) == Trim()); on ([&] { NEAR (p->value (String ("match")), 1, 0); CHECK (p->takes (0)->list[0]->audio.getReadPointer (0) == p->takes (0)->list[1]->audio.getReadPointer (0)); }); CHECK (manifestOf (f)["samples"].size() == 3);
    // and in a project, whose sound is the same afterwards
    const auto before = p.play ({ 36 }); juce::MemoryBlock saved; on ([&] { p->getStateInformation (saved); }); { Plug q; on ([&] { q->setStateInformation (saved.getData(), (int) saved.getSize()); CHECK (close (q->trimOf (0, 1), other)); }); CHECK (differ (before, q.play ({ 36 })) < 1.0e-4f); }
    // an old project narrowed the whole arm. It sounds the same, and taking hold of one leaves the others where they were
    on ([&] { p->emptyKit(); p->load (0, { a, b }, false); }); CHECK (until ([&] { return p.count (0) == 2; })); on ([&] { p->set (0, "start", 50); p->set (0, "end", 75); }); CHECK (close (of (0, 1), { 0.5f, 0.75f, 0, 0 })); const auto was = p.play ({ 36 });
    on ([&] { p->setTrim (0, 1, { 0.6f, 0.75f, 0, 0 }); NEAR (p->value (0, "start"), 0, 0); NEAR (p->value (0, "end"), 100, 0); }); CHECK (close (of (0, 0), { 0.5f, 0.75f, 0, 0 })); CHECK (differ (was, p.play ({ 36 })) < 1.0e-4f);
    on ([&] { p->setTrim (0, 9, mine); p->setTrim (5, 0, mine); }); CHECK (p.count (5) == 0);       // nonsense
    // a kit that has been tampered with
    auto m = manifestOf (f); auto* spoiled = instrument (m, "kick")["samples"][0]["ext"]["octo-punch"]["trim"].getDynamicObject(); CHECK (spoiled != nullptr); if (spoiled != nullptr) { spoiled->setProperty ("start", 40); spoiled->setProperty ("end", "x"); spoiled->setProperty ("pitch", -1.0e30); }
    juce::ZipFile z (f); std::vector<std::pair<String, File>> files; for (int i = 0; i < z.getNumEntries(); ++i) if (const auto n = z.getEntry (i)->filename; n != "manifest.json") { z.uncompressEntry (i, room.getChildFile ("taken apart")); files.emplace_back (n, room.getChildFile ("taken apart/" + n)); }
    if (auto* o = m["kit"].getDynamicObject()) o->setProperty ("name", "Spoiled"); const auto bad = zipOf ("spoiled.kit.zip", "manifest.json", juce::JSON::toString (m), files); on ([&] { p->loadKitFile (bad); }); CHECK (until ([&] { return p->kitName() == "Spoiled"; })); const auto t = of (0, 0); CHECK (t.start < 1 && t.end > t.start && t.pitch == -24);
}
// The flags and numbers on the waveform, with a mouse that isn't there.
static void waveform()
{
    Plug p; const auto a = wav ("a.wav", 200, 1), b = wav ("b.wav", 400, 1); on ([&] { p->emptyKit(); p->load (0, { a, b }, false); }); CHECK (until ([&] { return p.count (0) == 2; }));
    on ([&]
    {
        look::Look worn; Wave w (*p.p); w.setLookAndFeel (&worn); w.setBounds (0, 0, 384, 136); w.look_(); const auto src = juce::Desktop::getInstance().getMainMouseSource();
        const auto mouse = [&] (float x, float y, float fromX, bool moved) { return juce::MouseEvent (src, { x, y }, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &w, &w, juce::Time(), { fromX, y }, juce::Time(), 1, moved); };
        const auto drag = [&] (float from, float to) { w.mouseDown (mouse (from, 50, from, false)); w.mouseDrag (mouse (to, 50, from, true)); w.mouseUp (mouse (to, 50, from, true)); };
        w.mouseDown (mouse (30, 120, 30, false)); NEAR (w.shown, 1, 0);        // the second one
        drag (8, 100); drag (376, 284); const auto t = p->trimOf (0, 1); NEAR (t.start, 0.25, 0.001); NEAR (t.end, 0.75, 0.001); CHECK (p->trimOf (0, 0) == Trim());
        p->engine.seen[0].take = 0; p->engine.seen[0].hits++; w.look_(); NEAR (w.shown, 1, 0);        // and the sequencer doesn't take it away again
        for (auto* c : w.getChildren()) if (auto* n = dynamic_cast<Nudge*> (c)) { CHECK (n->isVisible()); const juce::Slider::ScopedDragNotification held (*n); n->setValue (n->unit == "dB" ? -6 : 5, juce::sendNotificationSync); }
        NEAR (p->trimOf (0, 1).level, -6, 0.01); NEAR (p->trimOf (0, 1).pitch, 5, 0.01); CHECK (p->trimOf (0, 0) == Trim());
        p->goBack(); p->goBack(); CHECK (p->trimOf (0, 1) == t); p->goBack(); NEAR (p->trimOf (0, 1).end, 1, 0); p->goBack(); CHECK (p->trimOf (0, 1) == Trim());
        w.mouseDown (mouse (8, 50, 8, false)); w.mouseUp (mouse (8, 50, 8, false)); CHECK (p->trimOf (0, 1) == Trim()); w.setLookAndFeel (nullptr);
    });
}
// ---------- kits from elsewhere ----------
static String hashOf (const File& f) { return juce::SHA256 (f).toHexString(); }
static File zipOf (const String& name, const String& entry, const String& json, const std::vector<std::pair<String, File>>& more, const String& extra, const String& extraText)
{
    juce::ZipFile::Builder z; const auto text = [&] (const String& at, const String& t) { z.addEntry (new juce::MemoryInputStream (t.toRawUTF8(), t.getNumBytesAsUTF8(), true), 0, at, juce::Time (2026, 0, 1, 0, 0)); };
    text (entry, json); if (extra.isNotEmpty()) text (extra, extraText); for (auto& [at, file] : more) z.addFile (file, 0, at);
    const auto f = room.getChildFile (name); f.deleteFile(); juce::FileOutputStream o (f); z.writeToStream (o, nullptr); return f;
}
static juce::var manifestOf (const File& kit) { juce::ZipFile z (kit); const std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (z.getIndexOfFileName ("manifest.json"))); return in == nullptr ? juce::var() : juce::JSON::parse (in->readEntireStreamAsString()); }
static juce::var instrument (const juce::var& m, const String& role) { if (auto* l = m["kit"]["instruments"].getArray()) for (auto& i : *l) if (i["role"].toString() == role) return i; return {}; }

// A drum too many, and things in it that only The Breakery and DOWNBEAT understand. All of it has to come back out.
static void strangers()
{
    std::vector<std::pair<String, File>> files; String list; int n = 0;
    const auto sound = [&] (const char* name) { const auto f = wav ("strangers/" + String (name), 150 + 40 * ++n, 0.1); files.emplace_back ("samples/" + String (n) + ".wav", f); list << (n > 1 ? "," : "") << "{\"id\":\"" << hashOf (f) << "\",\"file\":\"samples/" << n << ".wav\",\"name\":\"" << name << "\"}"; return "\"sample\":\"" + hashOf (f) + "\",\"name\":\"" + name + "\""; };
    String ins; const auto add = [&] (const String& role, const String& samples, const String& more = {}) { ins << (ins.isEmpty() ? "" : ",") << "{\"role\":\"" << role << "\",\"samples\":[" << samples << "]" << more << "}"; };
    add ("kick", "{" + sound ("k1.wav") + ",\"weight\":3},{" + sound ("k2.wav") + "}", ",\"selection\":\"weighted\",\"label\":\"BOOM\",\"ext\":{\"downbeat\":{\"step\":7}}");
    add ("snare", "{" + sound ("s1.wav") + "},{" + sound ("s2.wav") + ",\"primary\":true},{" + sound ("s3.wav") + "}", ",\"selection\":\"fixed\"");
    add ("hat-closed", "{" + sound ("loud.wav") + ",\"velocity\":[64,127]},{" + sound ("soft.wav") + ",\"velocity\":[0,63]}", ",\"selection\":\"velocity\",\"choke\":{\"group\":\"hats\"}");
    add ("hat-open", "{" + sound ("open.wav") + "}", ",\"choke\":{\"group\":\"hats\"}");
    for (auto* r : { "tom-low", "tom-high", "fx", "clap" }) add (r, "{" + sound ((String (r) + ".wav").toRawUTF8()) + "}");
    add ("ride", "{" + sound ("ride.wav") + "}", ",\"ext\":{\"the-breakery\":{\"pan\":0.25}}"); add ("x:cow-bell", "{" + sound ("moo.wav") + "}");
    const auto f = zipOf ("strangers.kit.zip", "manifest.json", "{\"format\":\"slopfactory-kit\",\"version\":1,\"kit\":{\"name\":\"Strangers\",\"description\":\"From afar\",\"ext\":{\"downbeat\":{\"swing\":12}},\"instruments\":[" + ins + "]},\"samples\":[" + list + "]}", files);

    Plug p; on ([&] { p->loadKitFile (f); }); CHECK (until ([&] { return p->kitName() == "Strangers"; }));
    for (int i = 0; i < kDrums; ++i) CHECK ((p.count (i) > 0) == (i != kCrashDrum));        // there is no crash, and a cow bell isn't one
    CHECK (p.name (kRideDrum) == "ride.wav"); CHECK (p.count (0) == 2); CHECK (p.count (1) == 1); CHECK (p.name (1) == "s2.wav"); CHECK (p.name (2, 0) == "soft.wav"); CHECK (p.name (2, 1) == "loud.wav");
    on ([&] { NEAR (p->value (2, "pick"), 2, 0); CHECK (p->value (2, "choke") > 0); NEAR (p->value (2, "choke"), p->value (3, "choke"), 0); CHECK (p->news().contains ("spare")); });
    const auto names = [&] { juce::StringArray a; on ([&] { for (auto& x : p->baggage()->spares) for (auto* s : x.takes->list) a.add (s->name); }); a.sort (false); return a.joinIntoString (" "); };
    CHECK (names() == "moo.wav s1.wav s3.wav");
    on ([&] { bool bell = false; for (auto& x : p->baggage()->spares) bell |= x.name() == "COW BELL"; CHECK (bell); CHECK (p->baggage()->description == "From afar"); });

    // saved again, nothing of theirs has gone
    const auto again = OctoPunchProcessor::kitFile ("Strangers Too"); on ([&] { CHECK (p->saveKit (again, "Strangers Too")); }); const auto m = manifestOf (again); if (left != File()) { left.createDirectory(); again.copyFileTo (left.getChildFile ("strangers.kit.zip")); }
    CHECK ((int) m["kit"]["ext"]["downbeat"]["swing"] == 12); CHECK (m["kit"]["description"].toString() == "From afar"); CHECK (m["samples"].size() == n);
    const auto kick = instrument (m, "kick"); CHECK (kick["label"].toString() == "BOOM"); CHECK (kick["selection"].toString() == "weighted"); CHECK ((int) kick["ext"]["downbeat"]["step"] == 7); CHECK ((int) kick["samples"][0]["weight"] == 3);
    NEAR ((double) instrument (m, "ride")["ext"]["the-breakery"]["pan"], 0.25, 1e-6); CHECK (instrument (m, "x:cow-bell").isObject());
    // and opened again it is the same kit, with the same ones to one side
    on ([&] { p->emptyKit(); }); CHECK (names().isEmpty()); on ([&] { p->loadKitFile (again); }); CHECK (until ([&] { return p->kitName() == "Strangers Too"; })); CHECK (names() == "moo.wav s1.wav s3.wav"); CHECK (p.count (0) == 2);
    // a project remembers them as well
    juce::MemoryBlock saved; on ([&] { p->getStateInformation (saved); p->emptyKit(); p->setStateInformation (saved.getData(), (int) saved.getSize()); }); CHECK (names() == "moo.wav s1.wav s3.wav");
    // one of ours from when there were eight drums, with the ride and the crash to one side: now they are played. In a project they stay where they were
    {
        auto old = manifestOf (again); auto* mine = old["kit"]["ext"]["octo-punch"].getDynamicObject(); CHECK (mine != nullptr); if (mine != nullptr) mine->setProperty ("version", 1);
        for (auto* q : { instrument (old, "ride")["ext"]["octo-punch"].getDynamicObject() }) if (q != nullptr) { q->removeProperty ("arm"); q->setProperty ("spare", true); }
        old["kit"].getDynamicObject()->setProperty ("name", "Eight"); juce::ZipFile z (again); std::vector<std::pair<String, File>> own; for (int i = 0; i < z.getNumEntries(); ++i) if (const auto name = z.getEntry (i)->filename; name != "manifest.json") { z.uncompressEntry (i, room.getChildFile ("eight")); own.emplace_back (name, room.getChildFile ("eight/" + name)); }
        const auto was = zipOf ("eight.kit.zip", "manifest.json", juce::JSON::toString (old), own);
        Plug q; on ([&] { q->loadKitFile (was); }); CHECK (until ([&] { return q->kitName() == "Eight"; })); CHECK (q.name (kRideDrum) == "ride.wav"); CHECK (q.count (kCrashDrum) == 0);
        juce::MemoryBlock b; CHECK (was.loadFileAsData (b)); String why; const auto k = KitFile::read (b.getData(), b.getSize(), true, why); CHECK (k != nullptr); if (k != nullptr) CHECK (k->slots[kRideDrum].takes == nullptr);
    }
    // one that has been spoiled is refused, and changes nothing
    files[3].second.appendText ("x"); const auto bad = zipOf ("bad.kit.zip", "manifest.json", juce::JSON::toString (manifestOf (f)), files); on ([&] { p->loadKitFile (bad); }); CHECK (until ([&] { return p->news().contains ("damaged"); })); CHECK (p.count (0) == 2);
}
// The Breakery's first format.
static void oldBreakery()
{
    const auto a = wav ("old/kick.wav", 90), b = wav ("old/ride.wav", 700), c = wav ("old/kick b.wav", 95); const auto id = [] (const File& f) { return "\"" + hashOf (f) + "\""; };
    const auto manifest = "{\"format\":\"slopfactory-bundle\",\"version\":1,\"app\":\"the-breakery-kit\",\"project\":\"kit.json\",\"samples\":[{\"id\":" + id (a) + ",\"file\":\"samples/a.wav\",\"name\":\"kick.wav\"},{\"id\":" + id (b) + ",\"file\":\"samples/b.wav\",\"name\":\"ride.wav\"},{\"id\":" + id (c) + ",\"file\":\"samples/c.wav\",\"name\":\"kick b.wav\"}]}";
    const auto doc = "{\"format\":\"breakery-kit\",\"version\":1,\"name\":\"Old Loaf\",\"items\":[{\"id\":\"1\",\"name\":\"kick.wav\",\"cat\":\"kick\",\"audio\":" + id (a) + "},{\"id\":\"2\",\"name\":\"ride.wav\",\"cat\":\"ride\",\"audio\":" + id (b) + "},{\"id\":\"3\",\"name\":\"kick b.wav\",\"cat\":\"kick\",\"audio\":" + id (c) + "}],\"settings\":{\"kick\":{\"mode\":\"roundrobin\"}}}";
    const auto f = zipOf ("Old Loaf.breakery-kit", "manifest.json", manifest, { { "samples/a.wav", a }, { "samples/b.wav", b }, { "samples/c.wav", c } }, "kit.json", doc);
    Plug p; on ([&] { p->loadKitFile (f); }); CHECK (until ([&] { return p->kitName() == "Old Loaf"; })); CHECK (p.count (0) == 2); CHECK (p.name (0, 1) == "kick b.wav"); on ([&] { NEAR (p->value (0, "pick"), 0, 0); });
    bool ride = false; for (int i = 1; i < kDrums; ++i) ride |= p.name (i) == "ride.wav"; CHECK (ride);
}
// Moving sounds about, a step at a time, and back.
static void building()
{
    Plug p; const auto a = wav ("a.wav", 200), b = wav ("b.wav", 400), c = wav ("c.wav", 600);
    on ([&] { p->emptyKit(); p->load (0, { a, b, c }, false); }); CHECK (until ([&] { return p->takes (0) != nullptr && p->takes (0)->list.size() == 3; }));
    const auto row = [&] (int arm) { String s; for (int i = 0; i < p.count (arm); ++i) s << p.name (arm, i)[0]; return s; };
    on ([&] { p->moveTake (0, 0, 0); }); CHECK (row (0) == "bca"); on ([&] { p->moveTake (0, 2, 0, 0); }); CHECK (row (0) == "abc"); on ([&] { p->moveTake (0, 0, 0, 2); }); CHECK (row (0) == "bac" || row (0) == "bca"); on ([&] { p->goBack(); }); CHECK (row (0) == "abc");
    on ([&] { p->moveTake (0, 1, 5); }); CHECK (row (0) == "ac"); CHECK (row (5) == "b"); on ([&] { p->goBack(); }); CHECK (row (0) == "abc"); CHECK (p.count (5) == 0);
    const auto spares = [&] { int n = 0; on ([&] { for (auto& x : p->baggage()->spares) n += x.takes->list.size(); }); return n; };
    on ([&] { p->setAside (0, 0); }); CHECK (row (0) == "bc"); CHECK (spares() == 1); on ([&] { p->takeBack (0, 0, 3); }); CHECK (row (3) == "a"); CHECK (spares() == 0); on ([&] { p->goBack(); }); CHECK (spares() == 1); CHECK (p.count (3) == 0);
    on ([&] { p->dropSpare (0, 0); }); CHECK (spares() == 0); on ([&] { p->goBack(); }); CHECK (spares() == 1);
    on ([&] { p->moveTake (9, 0, 0); p->moveTake (0, 40, 1); p->setAside (4, 0); p->takeBack (7, 7, 0); p->dropSpare (-1, 0); }); CHECK (row (0) == "bc"); CHECK (spares() == 1);       // nonsense
    on ([&] { OctoPunchProcessor::Sounds s; for (int i = 0; i < 12; ++i) s.add (p->takes (0)->list[0]); CHECK (p->place (0, s, 0) <= kMaxTakes - 2); }); CHECK (p.count (0) <= kMaxTakes); CHECK (p.name (0, p.count (0) - 1) == "c.wav");
    // hearing one: it comes out, the kit is untouched, and it stops when told
    const auto hush = [&] (bool with) { on ([&] { p->reset(); if (with) p->audition (p->takes (0)->list[0]); else p->audition (nullptr); }); float m = 0; on ([&] { juce::AudioBuffer<float> x (2, 256); juce::MidiBuffer q; for (int i = 0; i < 8; ++i) { x.clear(); p->processBlock (x, q); if (i > 3) m = juce::jmax (m, x.getMagnitude (0, 256)); } }); return m; };
    CHECK (hush (true) > 0.05f); CHECK (hush (false) < 0.001f); on ([&] { p->auditionFile (a); }); juce::Thread::sleep (60); CHECK (until ([&] { juce::AudioBuffer<float> x (2, 256); x.clear(); juce::MidiBuffer q; p->processBlock (x, q); return x.getMagnitude (0, 256) > 0.05f; }, 2000));
}
static void builderWindow()
{
    Plug p; std::unique_ptr<juce::AudioProcessorEditor> e; const auto board = [&]() -> Board& { return static_cast<OctoPunchEditor*> (e.get())->board; };
    on ([&] { e.reset (p->createEditor()); p->emptyKit(); CHECK (! board().builder.isVisible()); });
    const auto dig = room.getChildFile ("dig"); for (auto* n : { "kick one.wav", "kick two.wav", "snare.wav" }) wav ("dig/" + String (n), 250, 0.05); on ([&] { p->openCrate (dig); board().build (true); }); CHECK (until ([&] { board().look_(); return board().builder.shownCount() == 3; }));
    on ([&] { auto& b = board().builder; b.search.setText ("ONE", true); }); CHECK (until ([&] { return board().builder.shownCount() == 1; })); on ([&] { auto& b = board().builder; CHECK (b.shownName (0) == "kick one.wav"); b.select (0); b.add (0); }); CHECK (until ([&] { return p->takes (0) != nullptr && p->takes (0)->list.size() == 1; })); CHECK (p.name (0) == "kick one.wav");
    on ([&] { auto& b = board().builder; b.search.setText ("", false); b.browseFactory (1); CHECK (b.shownCount() >= kDrums); b.select (0); b.add (0, 0); CHECK (p->takes (0)->list.size() == 2 && p->takes (0)->list[1]->name == "kick one.wav"); p->setAside (0, 0); });
    for (int skin = 0; skin < skins::kSkins; ++skin) on ([&]
    {
        board().wear (skin); board().look_(); CHECK (board().builder.isVisible()); CHECK (board().builder.isParentOf (board().getComponentAt (560, 600)));      // still on top
        const auto i = e->createComponentSnapshot (e->getLocalBounds()); CHECK (i.isValid()); board().build (false); CHECK (! board().builder.isVisible()); board().build (true);
    });
    on ([&] { auto& b = board().builder; b.name.setText ("Built Here"); b.about.setText ("By hand"); for (auto* c : b.getChildren()) if (auto* t = dynamic_cast<juce::TextButton*> (c); t != nullptr && t->getButtonText() == "SAVE") t->onClick(); });
    CHECK (OctoPunchProcessor::kitFile ("Built Here").existsAsFile()); CHECK (manifestOf (OctoPunchProcessor::kitFile ("Built Here"))["kit"]["description"].toString() == "By hand"); CHECK (p->kitName() == "Built Here");
    on ([&] { e.reset(); });
}
// A Launchpad that isn't there. The bytes are the ones in Novation's programmer's guide, not our own functions'.
static void launchpads()
{
    namespace lp = octo::launchpad; using Bytes = std::vector<uint8_t>; using juce::MidiMessage;
    CHECK (lp::modelForPortName ("Launchpad Mini MK3 LPMiniMK3 MIDI Out") == lp::Model::MiniMk3); CHECK (lp::modelForPortName ("Launchkey 49") == lp::Model::None);
    CHECK (lp::modelForPortName ("Launchpad Mini MK3 LPMiniMK3 DAW Out") == lp::Model::None);       // that one is for Live
    std::vector<Bytes> got; Plug p; on ([&] { CHECK (! LaunchpadHub::isOn()); p->launchpad->pretend (lp::Model::MiniMk3, [&] (const Bytes& b) { got.push_back (b); }); });
    CHECK (std::find (got.begin(), got.end(), Bytes { 0xF0, 0x00, 0x20, 0x29, 0x02, 0x0D, 0x0E, 0x01, 0xF7 }) != got.end());      // programmer mode
    auto& hub = *p->launchpad; const auto frame = [&] { on ([&] { hub.refresh(); }); };
    const auto pad = [&] (int id, bool down) { hub.receive (MidiMessage::noteOn (1, id, (juce::uint8) (down ? 127 : 0))); }; const auto button = [&] (int id, bool down) { hub.receive (MidiMessage::controllerEvent (1, id, down ? 127 : 0)); };
    const auto listen = [&] (int n = 2048) { float m = 0; on ([&] { juce::AudioBuffer<float> x (2, 256); juce::MidiBuffer q; for (int i = 0; i < n; i += 256) { x.clear(); p->processBlock (x, q); m = juce::jmax (m, x.getMagnitude (0, 256)); } }); return m; };
    got.clear(); frame(); size_t lights = 0; for (auto& b : got) { CHECK (b.size() > 8 && b[0] == 0xF0 && b[5] == 0x0D && b[6] == 0x03 && b.back() == 0xF7); for (auto x : Bytes (b.begin() + 1, b.end() - 1)) CHECK (x < 128); lights += (b.size() - 8) / 5; } CHECK (lights >= 80);      // the first frame lights everything
    juce::Thread::sleep (30); for (int i = 0; i < 400 && ! got.empty(); ++i) { got.clear(); frame(); juce::Thread::sleep (10); } CHECK (got.empty());       // and once the word has gone by and nothing changes, nothing is sent

    // PADS: KICK at the bottom left, harder to the right, and it is chosen
    const auto hits = [&] (int arm) { return p->engine.seen[(size_t) arm].hits.load(); }; const auto before = hits (0); p.play ({}, 256);
    pad (11, true); const float soft = listen(); CHECK (soft > 0.005f); CHECK (hits (0) == before + 1); pad (11, false); on ([&] { p->reset(); }); pad (14, true); const float loud = listen(); CHECK (loud > soft * 1.2f); pad (14, false);
    pad (15, true); listen(); frame(); CHECK (hits (1) > 0); CHECK (p->chosen == 1); pad (15, false); pad (88, true); listen(); frame(); CHECK (hits (9) > 0); CHECK (p->chosen == 9); pad (88, false); pad (81, true); listen(); frame(); CHECK (p->chosen == 8); pad (81, false); pad (78, true); listen(); frame(); CHECK (hits (7) > 0); CHECK (p->chosen == 7); pad (78, false);
    // a sound that lasts as long as it's held lasts as long as the pad is held
    const auto l = wav ("long.wav", 200, 3); on ([&] { p->load (0, { l }, false); }); CHECK (until ([&] { return p.count (0) == 1 && p.name (0) == "long.wav"; })); on ([&] { p->reset(); p->set (0, "play", 1); }); pad (13, true); CHECK (listen (24000) > 0.05f); CHECK (listen (4096) > 0.05f); pad (13, false); listen (9600); CHECK (listen (4096) < 0.001f);

    // TAKES: a row for each arm from the top, a pad for each variation, and none where there are none
    button (97, true); button (97, false); frame(); on ([&] { CHECK (hub.surface.getView() == PadSurface::viewTakes); p->loadFactory (0); }); frame();
    int many = -1; for (int i = 0; i < kDrums; ++i) if (p.count (i) == 3) many = i; CHECK (many >= 0); if (many >= 0) { const int row = (8 - many) * 10; const auto was = hits (many); pad (row + 3, true); listen(); CHECK (hits (many) == was + 1); CHECK (p->engine.seen[(size_t) many].take == 2); pad (row + 3, false); pad (row + 8, true); listen(); CHECK (hits (many) == was + 1); pad (row + 8, false); }
    // and the same button again turns to the last two; so does choosing one of them
    on ([&] { CHECK (hub.surface.getFirst() == 0); }); button (97, true); frame(); on ([&] { CHECK (hub.surface.getFirst() == 2); }); { const auto was = hits (kCrashDrum); pad (11, true); listen(); frame(); CHECK (hits (kCrashDrum) == was + 1); CHECK (p->chosen == kCrashDrum); pad (11, false); }
    button (94, true); frame(); on ([&] { CHECK (p->chosen == 0 && hub.surface.getFirst() == 0); }); button (93, true); frame(); on ([&] { CHECK (p->chosen == kCrashDrum && hub.surface.getFirst() == 2); });
    button (95, true); frame(); on ([&] { p->set (kRideDrum, "echo", 20); }); pad (47, true); frame(); on ([&] { NEAR (p->value (kRideDrum, "echo"), 100, 0.1); }); button (95, true); frame(); pad (47, false); frame(); on ([&] { NEAR (p->value (kRideDrum, "echo"), 20, 0.1); CHECK (hub.surface.getFirst() == 0); });      // turned while it was held
    // LEVEL
    button (98, true); frame(); pad (73, true); frame(); on ([&] { NEAR (p->value (2, "level"), 0, 0.1); }); pad (13, true); frame(); on ([&] { NEAR (p->value (2, "level"), -48, 0.1); });
    // MIX: mute is a switch, a throw goes back where it was, even if the view has changed in the meantime
    button (95, true); frame(); pad (82, true); frame(); pad (82, false); frame(); on ([&] { NEAR (p->value (1, "mute"), 1, 0); }); pad (82, true); frame(); on ([&] { NEAR (p->value (1, "mute"), 0, 0); });
    on ([&] { p->set (1, "echo", 20); }); pad (42, true); frame(); on ([&] { NEAR (p->value (1, "echo"), 100, 0.1); }); pad (42, false); frame(); on ([&] { NEAR (p->value (1, "echo"), 20, 0.1); });
    pad (42, true); frame(); button (96, true); frame(); pad (42, false); frame(); on ([&] { NEAR (p->value (1, "echo"), 20, 0.1); });
    // the column: hold INK, let go; stop; undo; next kit
    on ([&] { p->set (String ("ink"), 10); }); button (59, true); frame(); on ([&] { CHECK (p->value (String ("ink")) > 70); }); button (59, false); frame(); on ([&] { NEAR (p->value (String ("ink")), 10, 0.1); });
    const auto name = p->kitName(); button (92, true); frame(); CHECK (p->kitName() != name); button (69, true); frame(); CHECK (p->kitName() == name);
    on ([&] { p->set (0, "play", 0); }); pad (14, true); listen (512); button (19, true); frame(); listen (4096); CHECK (listen() < 0.001f);
    // anything at all may arrive
    juce::Random d (9); for (int i = 0; i < 4000; ++i) { hub.receive (d.nextBool() ? MidiMessage::noteOn (1 + d.nextInt (16), d.nextInt (128), (juce::uint8) d.nextInt (128)) : MidiMessage::controllerEvent (1, d.nextInt (128), d.nextInt (128))); if (i % 100 == 0) { frame(); listen (256); } }
    // unplugged with a throw still held: it lets go, and the device gets its own lights back
    button (95, true); frame(); on ([&] { p->set (1, "cave", 5); }); for (int i = 11; i < 89; ++i) if (lp::isGridPad (i)) pad (i, false); frame(); on ([&] { p->set (1, "cave", 5); }); pad (32, true); frame(); on ([&] { NEAR (p->value (1, "cave"), 100, 0.1); got.clear(); hub.pretend (lp::Model::None, nullptr); NEAR (p->value (1, "cave"), 5, 0.1); });
    CHECK (std::find (got.begin(), got.end(), Bytes { 0xF0, 0x00, 0x20, 0x29, 0x02, 0x0D, 0x0E, 0x00, 0xF7 }) != got.end()); on ([&] { CHECK (hub.connected().isEmpty()); });
    // every other model at least draws, and never sends a byte it shouldn't
    for (auto m : { lp::Model::ProMk3, lp::Model::X, lp::Model::ProMk1, lp::Model::Mk2, lp::Model::Legacy }) for (int v = 0; v < PadSurface::kViews; ++v) on ([&] { got.clear(); hub.pretend (m, [&] (const Bytes& b) { got.push_back (b); }); hub.surface.setView ((PadSurface::View) v); hub.refresh(); CHECK (! got.empty()); for (auto& b : got) for (size_t i = 1; i + (b[0] == 0xF0) < b.size(); ++i) CHECK (b[i] < 128); });
}
// A break whose hits are known: found to within a few milliseconds, sorted, dealt, and played back from its own MIDI as it was.
static File breakbeat (const String& name, std::vector<std::pair<double, int>> hits, double secs, double rate = 44100)       // 0 kick, 1 snare, 2 hat, 3 open, 4 a soft snare
{
    const auto f = room.getChildFile (name); f.deleteFile(); f.getParentDirectory().createDirectory(); const int n = (int) (rate * secs); juce::AudioBuffer<float> b (2, n); b.clear(); juce::Random d (4);
    for (auto [at, kind] : hits)
    {
        float last = 0; double phase = 0;
        for (int i = 0, a = (int) (at * rate); a + i < n && i < rate * 0.4; ++i)
        {
            const double t = i / rate; const float noise = d.nextFloat() * 2 - 1, hiss = noise - last; last = noise; phase += juce::MathConstants<double>::twoPi * (50 + 120 * std::exp (-t * 40)) / rate; float x = 0;
            if (kind == 0) x = 0.8f * (float) (std::sin (phase) * std::exp (-t * 14)); else if (kind == 1 || kind == 4) x = (kind == 4 ? 0.12f : 0.6f) * (float) (std::sin (juce::MathConstants<double>::twoPi * 200 * t) * 0.6 * std::exp (-t * 25) + noise * 0.5 * std::exp (-t * 18)); else x = 0.18f * hiss * (float) std::exp (-t * (kind == 2 ? 60 : 5));
            for (int c = 0; c < 2; ++c) b.addSample (c, a + i, x);
        }
    }
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.addSample (c, i, 0.0004f * (d.nextFloat() - 0.5f));
    std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (f); auto w = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)); w->writeFromAudioSampleBuffer (b, 0, n); return f;
}
static void chopping()
{
    const double e = 0.25; const std::vector<std::pair<double, int>> beat { { 0, 0 }, { e, 2 }, { 2 * e, 1 }, { 3 * e, 4 }, { 4 * e, 0 }, { 5 * e, 0 }, { 6 * e, 1 }, { 7 * e, 3 } };       // a bar at 120
    for (double rate : { 44100.0, 96000.0, 22050.0 })
    {
        String why; const auto s = Sample::fromFile (breakbeat ("rate.wav", beat, 2, rate), why); CHECK (s != nullptr); const auto cuts = chop::pick (chop::listen (*s), 0.6f); CHECK (cuts.size() == beat.size()); if (cuts.size() != beat.size()) { std::cout << "        " << cuts.size() << " at " << rate << "\n"; continue; }
        for (size_t i = 0; i < beat.size(); ++i) NEAR (cuts[i] / rate, beat[i].first, 0.004);
        const auto found = chop::slices (*s, cuts); const int want[] { 0, 2, 1, 1, 0, 0, 1, 3 }; for (size_t i = 0; i < 8; ++i) NEAR (found[i].drum, want[i], 0); CHECK (chop::bars (*s) == 1);
    }
    // more eager never means fewer, silence and a single tone are not a beat, and nonsense is survived
    String why; const auto f = breakbeat ("Funky break.wav", beat, 2); const auto s = Sample::fromFile (f, why); const auto hits = chop::listen (*s); size_t was = 0; for (int i = 0; i <= 10; ++i) { const auto n = chop::pick (hits, (float) i / 10).size(); CHECK (n >= was); was = n; }
    CHECK (chop::pick (chop::listen (*Sample::fromFile (wav ("still.wav", 200, 2), why)), 0.6f).size() <= 1); CHECK (chop::even (1000, 16).size() == 16); CHECK (chop::even (3, 16).size() == 3); CHECK (chop::even (0, 4).size() <= 1);
    for (auto [n, b] : { std::pair { "x 110 BPM.wav", 1 }, { "x_240bpm.wav", 2 }, { "bpm 60.wav", 1 }, { "480 BPM Drum.wav", 1 }, { "240 BPM Drum.wav", 2 } }) CHECK (chop::bars (*Sample::fromFile (breakbeat (n, beat, 2), why)) == b);
    // more than a drum can hold: eight are kept, the rest are spare, and each still has somebody to play it
    std::vector<Slice> many; for (int i = 0; i < 12; ++i) many.push_back ({ i * 10, i * 10 + 10, 1, (float) (12 - i) }); const auto d = chop::deal (many); CHECK (d.drums[1].size() == 8); CHECK (d.spare.size() == 4); CHECK (d.drums[1].front() == 11 && d.drums[1].back() == 0); for (float v : d.velocity) CHECK (v > 0 && v < 1);

    Plug p; on ([&] { p->loadFactory (0); p->set (3, "lock", 1); }); const auto tom = p.name (4), open = p.name (3), kick = p.name (0);
    std::shared_ptr<Break> b; on ([&] { p->takeApart (f, [&] (std::shared_ptr<Break> x, const String&) { b = x; }); }); CHECK (until ([&] { return b != nullptr; })); if (b == nullptr) return;
    auto pieces = chop::slices (*b->sample, chop::pick (b->hits, 0.6f)); on ([&] { p->chopUp (b->sample, pieces); }); CHECK (until ([&] { return p->kitName() == "Funky break"; }));
    CHECK (p.count (0) == 3); CHECK (p.count (1) == 3); CHECK (p.count (2) == 1); CHECK (p.name (3) == open); CHECK (p.name (4) == tom); CHECK (p.name (1).startsWith ("Funky break 04")); on ([&] { CHECK (p->baggage()->spares.size() == 1); CHECK (p->takes (1)->list[0]->loud < p->takes (1)->list[2]->loud); });
    // again: the spares are replaced, not piled up. A kit made of it opens again whole. And all of it is one step back
    int news = p->newsCount; on ([&] { p->chopUp (b->sample, pieces); }); CHECK (until ([&] { return p->newsCount != news; })); on ([&] { CHECK (p->baggage()->spares.size() == 1); const auto k = OctoPunchProcessor::kitFile ("Chopped"); CHECK (p->saveKit (k, "Chopped")); juce::MemoryBlock m; k.loadFileAsData (m); String w; const auto r = KitFile::read (m.getData(), m.getSize(), false, w); CHECK (r != nullptr); if (r != nullptr) { CHECK (r->slots[0].takes->list.size() == 3); CHECK (r->baggage->spares.size() == 1); } });
    on ([&] { p->goBack(); p->goBack(); }); CHECK (p.name (0) == kick); on ([&] { CHECK (p->baggage()->spares.empty()); });

    // played from its own MIDI, it's the break again
    Plug q; on ([&] { q->emptyKit(); q->chopUp (b->sample, pieces); }); CHECK (until ([&] { return q->kitName() == "Funky break"; }));
    std::array<int, kDrums> notes; for (int i = 0; i < kDrums; ++i) notes[(size_t) i] = arms()[(size_t) i].note; const auto deal = chop::deal (pieces); auto midi = chop::rhythm (*b->sample, pieces, deal, 1, notes); juce::MemoryOutputStream o; CHECK (midi.writeTo (o)); juce::MemoryInputStream in (o.getData(), o.getDataSize(), false); juce::MidiFile back; CHECK (back.readFrom (in)); back.convertTimestampTicksToSeconds();
    juce::AudioBuffer<float> all (2, 96000); all.clear(); on ([&]
    {
        q->reset(); q->set (String ("limit"), 0); int on_ = 0;
        for (int at = 0; at < 96000; at += 256) { juce::MidiBuffer m; for (const auto* x : *back.getTrack (0)) if (x->message.isNoteOnOrOff()) if (const int t = (int) std::lround (x->message.getTimeStamp() * 48000); t >= at && t < at + 256) { m.addEvent (x->message, t - at); on_ += x->message.isNoteOn(); } juce::AudioBuffer<float> x (all.getArrayOfWritePointers(), 2, at, juce::jmin (256, 96000 - at)); q->processBlock (x, m); }
        CHECK (on_ == 8);
    });
    // MIDI is only good to a quarter of a millisecond, which is a lot to a hi-hat, so it's how loud it is from moment to moment that is compared.
    double dot = 0, a2 = 0, b2 = 0, worst = 0; const float loudest = b->sample->audio.getMagnitude (0, b->sample->length());
    for (int i = 0; i + 480 < 96000; i += 480) { const double x = b->sample->audio.getRMSLevel (0, (int) (i * 0.91875), 441), y = all.getRMSLevel (0, i, 480); dot += x * y; a2 += x * x; b2 += y * y; worst = juce::jmax (worst, std::abs (x - y) / loudest); }
    CHECK (dot / std::sqrt (a2 * b2 + 1e-12) > 0.995); NEAR (std::sqrt (b2 / a2), 1, 0.05); CHECK (worst < 0.1);
    // hearing a part of something plays that part only
    on ([&] { q->reset(); q->audition (b->sample->with ({ 0.0f, 0.05f, 0, 0 })); juce::AudioBuffer<float> x (2, 256); juce::MidiBuffer m; for (int i = 0; i < 24; ++i) { x.clear(); q->processBlock (x, m); } CHECK (! q->engine.audition.playing()); });
}
static void chopWindow()
{
    Plug p; std::unique_ptr<juce::AudioProcessorEditor> e; const auto board = [&]() -> Board& { return static_cast<OctoPunchEditor*> (e.get())->board; }; const auto chopper = [&]() -> Chopper& { return board().chopper; };
    const auto f = breakbeat ("Window break.wav", { { 0, 0 }, { 0.25, 2 }, { 0.5, 1 }, { 1, 0 }, { 1.5, 1 } }, 2); on ([&] { e.reset (p->createEditor()); CHECK (! chopper().isVisible()); p->loadHeap ({ f }); board().look_(); CHECK (chopper().isVisible()); });
    CHECK (until ([&] { return chopper().any(); })); on ([&]
    {
        auto& c = chopper(); CHECK (c.slices().size() == 5); for (auto* b : c.getChildren()) if (auto* t = dynamic_cast<juce::TextButton*> (b)) CHECK (t->getToggleState() == (t->getButtonText() == "AT THE HITS")); const auto first = p->takes (0)->list[0];
        c.choose (1, true); c.give (1, 6); CHECK (c.slices()[1].drum == 6); const int at = c.slices()[2].from; c.moveCut (2, at - 400); CHECK (c.slices()[2].from == at - 400); CHECK (c.slices()[1].to == at - 400); c.moveCut (1, -99999); CHECK (c.slices()[1].from > 0); CHECK (c.slices()[1].drum == 6);
        const int n = c.addCut (55000); CHECK (n == 4); CHECK (c.slices().size() == 6); CHECK (c.addCut (55001) < 0); c.removeCut (4); CHECK (c.slices().size() == 5); c.removeCut (0); c.removeCut (99); CHECK (c.slices().size() == 5);
        c.byPieces (16); CHECK (c.slices().size() == 16); c.byHits (0.6f); CHECK (c.slices().size() == 5); c.setBars (2); CHECK (c.barsNow() == 2); CHECK (c.rhythm().getNumTracks() == 1);
        c.close(); CHECK (p->takes (0)->list[0] == first); CHECK (! p->canGoBack()); c.open(); CHECK (c.slices().size() == 5);      // nothing has happened to the kit
    });
    for (int skin = 0; skin < skins::kSkins; ++skin) on ([&] { board().wear (skin); board().look_(); CHECK (chopper().isVisible()); CHECK (chopper().isParentOf (board().getComponentAt (560, 300))); CHECK (e->createComponentSnapshot (e->getLocalBounds()).isValid()); });
    on ([&] { chopper().chopIt(); CHECK (! chopper().isVisible()); }); CHECK (until ([&] { return p->kitName() == "Window break"; }));
    // one that can't be read says so, and closing the window meanwhile is fine
    const auto bad = room.getChildFile ("bad loop.wav"); bad.replaceWithText ("no"); on ([&] { chopper().open (bad); }); CHECK (until ([&] { return ! p->isLoading(); })); on ([&] { CHECK (! chopper().any()); chopper().chopIt(); chopper().choose (3, true); chopper().byPieces (8); chopper().open (f); e.reset(); }); juce::Thread::sleep (100);
}
static std::atomic<bool> finished { false };
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    room = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("octopunch-tests", ""); room.createDirectory();
    Places::kits() = room.getChildFile ("kits"); Places::crate() = room.getChildFile ("crate.txt"); Places::skin() = room.getChildFile ("settings/skin.txt"); Places::launchpad() = room.getChildFile ("settings/launchpad.txt"); Places::gridTheory() = room.getChildFile ("Instruments");
    if (argc == 3 && String (argv[2]).endsWith (".zip")) { fromCore (File::getCurrentWorkingDirectory().getChildFile (argv[2])); std::cout << (failures == 0 ? "ok      a kit from slopfactory-core\n" : "BROKEN  a kit from slopfactory-core\n"); room.deleteRecursively(); return failures != 0; }
    const std::vector<Test> all { { "factory", factory }, { "loading", loading }, { "steps", steps }, { "trims", trims }, { "waveform", waveform }, { "projects", projects }, { "missing", missing }, { "kits", kits }, { "mixing", mixing }, { "outputs", outputs }, { "shuffling", shuffling }, { "midiControl", midiControl }, { "gridTheory", gridTheory }, { "window", window }, { "skins", skinsToo }, { "strangers", strangers }, { "oldBreakery", oldBreakery }, { "building", building }, { "builderWindow", builderWindow }, { "launchpads", launchpads }, { "chopping", chopping }, { "chopWindow", chopWindow } };
    std::vector<Test> these; for (int i = 1; i < argc; ++i) for (auto& t : all) if (String (argv[i]) == t.name) these.push_back (t);
    if (these.empty()) { these = all; if (argc > 1) left = File::getCurrentWorkingDirectory().getChildFile (argv[1]); }
    std::thread t ([&] { runAll (these);
        finished = true;
       #if ! JUCE_MAC
        juce::MessageManager::callAsync ([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
       #endif
    });
   #if JUCE_MAC
    while (! finished) CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.05, false);     // NSApp won't run a program that isn't an app
   #else
    juce::MessageManager::getInstance()->runDispatchLoop();
   #endif
    t.join();
    room.deleteRecursively();
    return failures != 0;
}
