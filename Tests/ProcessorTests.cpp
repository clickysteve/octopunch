// The whole plugin, short of a DAW: loading, kits, projects, outputs, shuffling. Run with a folder to leave a kit in it for tools/check-kit.mjs.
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
    Plug p; for (int k = 0; k < factoryKitNames().size(); ++k) { on ([&] { p->loadFactory (k); }); for (int i = 0; i < kArms; ++i) { CHECK (p.count (i) > 0); const float m = p.play ({ arms()[(size_t) i].note }).getMagnitude (0, 9600); CHECK (m > 0.02f); CHECK (m <= 1.0f); } }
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
    // eight files at once find their own places
    juce::Array<File> heap; for (auto* n : { "Kick 808.wav", "SD tight.wav", "Closed Hat.wav", "OH long.wav", "Low Tom.wav", "Hi Tom.wav", "Zap FX.wav", "Clap room.wav" }) heap.add (wav (n, 300));
    on ([&] { p->loadHeap (heap); }); CHECK (until ([&] { const auto t = p->takes (0); return t != nullptr && t->list[0]->name == "Kick 808.wav"; }));
    for (int i = 0; i < kArms; ++i) { CHECK (p.count (i) == 1); CHECK (p.name (i) == heap[i].getFileName()); }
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
    Plug p; CHECK (p->getBusCount (false) == 9);
    on ([&] { p->releaseResources(); auto l = p->getBusesLayout(); for (int i = 1; i <= 8; ++i) l.outputBuses.set (i, juce::AudioChannelSet::stereo()); CHECK (p->setBusesLayout (l)); p->prepareToPlay (48000, 256); p->set (1, "out", 1); });
    CHECK (p->getTotalNumOutputChannels() == 18);
    auto b = p.play ({ 38 }); CHECK (b.getMagnitude (0, 0, 9600) < 0.001f); CHECK (b.getMagnitude (4, 0, 9600) > 0.05f); b = p.play ({ 36 }); CHECK (b.getMagnitude (0, 0, 9600) > 0.05f); CHECK (b.getMagnitude (2, 0, 9600) < 0.001f);
    on ([&] { p->set (0, "solo", 1); p->set (1, "out", 0); }); CHECK (p.play ({ 38 }).getMagnitude (0, 0, 9600) < 0.001f); on ([&] { p->set (0, "solo", 0); p->set (1, "mute", 1); }); CHECK (p.play ({ 38 }).getMagnitude (0, 0, 9600) < 0.001f);
}
static void shuffling()
{
    const auto dig = room.getChildFile ("crate");
    for (int i = 0; i < 6; ++i) for (auto* n : { "kicks/kick", "snares/snare", "hats/closed hat", "hats/open hat", "toms/tom", "fx/zap", "claps/clap" }) wav ("crate/" + String (n) + " " + String (i) + ".wav", 100 + 50 * i, 0.05);
    Plug p; on ([&] { p->set (7, "lock", 1); p->loadHeap ({ dig }); }); const auto clap = p.name (7);
    CHECK (until ([&] { return p->kitName() == "Lucky dip"; })); CHECK (p.name (0).startsWith ("kick")); CHECK (p.name (1).startsWith ("snare")); CHECK (p.name (2).startsWith ("closed hat")); CHECK (p.name (3).startsWith ("open hat")); CHECK (p.name (4).startsWith ("tom")); CHECK (p.name (6).startsWith ("zap")); CHECK (p.name (7) == clap);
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
    on ([&] { p->set (0, "note", 1); p->gridTheoryNotes(); for (int i = 0; i < kArms; ++i) NEAR (p->value (i, "note"), arms()[(size_t) i].note, 0); });
}
static void window()
{
    Plug p; std::unique_ptr<juce::AudioProcessorEditor> e; on ([&] { e.reset (p->createEditor()); });
    const auto shot = [&] (bool still = true) { on ([&] { auto* o = static_cast<OctoPunchEditor*> (e.get()); if (still) o->board.stage.tick (0.016); o->board.look_(); const auto i = o->createComponentSnapshot (o->getLocalBounds()); CHECK (i.isValid()); }); };
    shot(); for (int i = 0; i < kArms; ++i) { on ([&] { static_cast<OctoPunchEditor*> (e.get())->board.choose (i); p->engine.tap (i, 1); }); p.play ({ 36 + i }, 512); shot(); }
    on ([&] { p->emptyKit(); }); shot();
    // the mixer: opened by the switch or by a project, and its controls are the same ones
    on ([&] { auto& b = static_cast<OctoPunchEditor*> (e.get())->board; CHECK (! b.mixer.isVisible()); b.showMixer (true); CHECK (p->mixing && b.mixer.isVisible()); }); p->loadFactory (2); for (int i = 0; i < kArms; ++i) { on ([&] { p->engine.tap (i, 1); }); p.play ({ 36 + i }, 512); shot(); }
    on ([&] { auto& b = static_cast<OctoPunchEditor*> (e.get())->board; p->set (3, "level", -20); for (auto* c : b.mixer.strips[3]->getChildren()) if (auto* f = dynamic_cast<Fader*> (c)) { NEAR (f->getValue(), -20, 0.11); f->setValue (-6, juce::sendNotificationSync); } NEAR (p->value (3, "level"), -6, 0.11);
                p->mixing = false; b.look_(); CHECK (! b.mixer.isVisible()); });
    // choosing another arm must not move anything
    on ([&] { p->set (0, "pitch", 5); p->set (1, "pitch", -5); auto& b = static_cast<OctoPunchEditor*> (e.get())->board; b.choose (0); b.choose (1); b.choose (0); NEAR (p->value (0, "pitch"), 5, 0.01); NEAR (p->value (1, "pitch"), -5, 0.01); });
    // and the same with the painter on its own thread, while everything it might look at is changing
    int drawn = 0; for (int i = 0; i < 250; ++i) { on ([&] { auto& s = static_cast<OctoPunchEditor*> (e.get())->board.stage; p->engine.seen[(size_t) (i % 8)].hits++; drawn += s.advance (0.016); if (i % 9 == 0) p->loadFactory (i % 5); if (i % 11 == 0) s.soundsChanged(); }); juce::Thread::sleep (4); if (i % 25 == 0) shot (false); }
    CHECK (drawn > 20); on ([&] { e.reset(); e.reset (p->createEditor()); static_cast<OctoPunchEditor*> (e.get())->board.stage.advance (0.016); });     // closed in the middle of a frame
    on ([&] { e.reset(); });
}
static void skinsToo()
{
    Plug p; std::unique_ptr<juce::AudioProcessorEditor> e; const auto board = [&]() -> Board& { return static_cast<OctoPunchEditor*> (e.get())->board; };
    on ([&] { e.reset (p->createEditor()); CHECK (board().wearing == skins::underTheSea && board().view == nullptr); });        // nobody has chosen yet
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
            for (int i = 0; i < kArms; ++i) { on ([&] { p->engine.tap (i, 1); }); p.play ({ 36 + i }, 512); shot(); }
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
    on ([&] { Places::skin().replaceWithText ("Plaid"); CHECK (skins::load() == skins::underTheSea); });
    // the painter on its own thread, with the kit, the page and the skin changing under it
    int drawn = 0; for (int i = 0; i < 300; ++i)
    {
        on ([&] { p->engine.seen[(size_t) (i % 8)].hits++; drawn += board().drummer().advance (0.016); if (i % 9 == 0) p->loadFactory (i % 5); if (i % 13 == 0 && board().view != nullptr) board().view->turnTo (i / 13 % 3); if (i % 40 == 39) board().wear (i / 40 % skins::kSkins); board().look_(); });
        juce::Thread::sleep (4);
    }
    CHECK (drawn > 20);
    for (int skin = 0; skin < skins::kSkins; ++skin) on ([&] { board().wear (skin); board().drummer().advance (0.016); e.reset(); e.reset (p->createEditor()); });       // closed in the middle of a frame
    on ([&] { e.reset(); });
}
static std::atomic<bool> finished { false };
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    room = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("octopunch-tests", ""); room.createDirectory();
    Places::kits() = room.getChildFile ("kits"); Places::crate() = room.getChildFile ("crate.txt"); Places::skin() = room.getChildFile ("settings/skin.txt"); Places::gridTheory() = room.getChildFile ("Instruments");
    if (argc > 2) { fromCore (File::getCurrentWorkingDirectory().getChildFile (argv[2])); std::cout << (failures == 0 ? "ok      a kit from slopfactory-core\n" : "BROKEN  a kit from slopfactory-core\n"); room.deleteRecursively(); return failures != 0; }
    if (argc > 1) left = File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    std::thread t ([] { runAll ({ { "factory", factory }, { "loading", loading }, { "projects", projects }, { "missing", missing }, { "kits", kits }, { "mixing", mixing }, { "outputs", outputs }, { "shuffling", shuffling }, { "midiControl", midiControl }, { "gridTheory", gridTheory }, { "window", window }, { "skins", skinsToo } });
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
