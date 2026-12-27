// Draws the real editor to PNGs without a window:  Snapshot <folder> [scene ...]
// Scenes: rest, groove, fill (all at once), cymbals, frenzy, asleep, muted, empty, save, small, live, mixer, mixersmall, build, buildkit, chop; bench times the drawing instead
// In another skin, on another page:  <skin>:<scene>[:<page>], such as 1:groove:2
#include "Skin.h"
#include <iostream>
#if JUCE_MAC
 #define Point MacPoint      // it has its own
 #define Component MacComponent
 #include <CoreFoundation/CoreFoundation.h>
 #undef Point
 #undef Component
 static void breathe() { CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.01, false); }     // let messages through
#else
 static void breathe() { juce::Thread::sleep (10); }      // so the build scenes are only full on a Mac
#endif
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "."); dir.createDirectory();
    juce::StringArray scenes; for (int i = 2; i < argc; ++i) scenes.add (argv[i]);
    if (scenes.isEmpty()) scenes = { "rest", "groove", "fill", "frenzy", "asleep", "muted", "empty", "save", "small", "mixer", "mixersmall" };
    Places::skin() = dir.getChildFile ("no-such-file"); Places::launchpad() = dir.getChildFile ("no-such-pad");       // not whatever this computer's owner has chosen
    for (const auto& whole : scenes)
    {
        const auto bits = juce::StringArray::fromTokens (whole, ":", ""); const bool other = bits.size() > 1; const int skin = other ? bits[0].getIntValue() : 0, page = bits[2].getIntValue(); const auto s = other ? bits[1] : whole;
        if (s.startsWith ("bench"))       // how long a frame of a busy drummer takes, at retina size
        {
            OctoPunchProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); OctoPunchEditor e (p); e.board.wear (skin); if (e.board.view != nullptr) e.board.view->turnTo (page); auto& stage = e.board.drummer();
            const float fine = juce::jmin (2.0f, stage.finestScale()); juce::Image im (juce::Image::ARGB, juce::roundToInt ((float) stage.getWidth() * fine), juce::roundToInt ((float) stage.getHeight() * fine), true); constexpr int n = 150; const double t = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < n; ++i) { if (i % (s == "benchwild" ? 3 : s == "benchidle" ? 9999 : 9) == 0) { auto& e = p.engine.seen[(size_t) (i / 3 % octo::kDrums)]; e.velocity = 0.9f; e.hits++; } stage.tick (1.0 / 60); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (fine)); stage.paint (g); }
            std::cout << (juce::Time::getMillisecondCounterHiRes() - t) / n << " ms a frame\n"; continue;
        }
        OctoPunchProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); p.prepareToPlay (48000, 256);
        if (s == "muted") for (int i : { 0, 3, 7, 4 }) p.set (i, "mute", 1);
        if (s == "empty") p.emptyKit();
        if (s == "groove") p.chosen = 1;
        if (s == "small") { p.chosen = 6; p.shades = true; }
        if (s.startsWith ("mixer"))
        {
            p.mixing = true; p.chosen = 1; p.set (1, "cave", 45); p.set (1, "through", 10); p.set (2, "through", 4); p.set (7, "echo", 60); p.set (6, "echo", 70); p.set (6, "cave", 30); p.set (0, "smash", 55); p.set (1, "smash", 40); p.set (4, "mute", 1);
            p.set (3, "level", -13.5f); p.set (0, "level", 2.5f); p.set (juce::String ("through"), 2); p.set (juce::String ("caveLevel"), -4.5f);
        }
        OctoPunchEditor e (p); e.board.wear (skin); if (page > 0 && e.board.view != nullptr) e.board.view->turnTo (page); if (s.endsWith ("small")) e.setSize (840, 600);
        juce::AudioBuffer<float> a (2, 256); int frames = 0;
        const auto run = [&] (double seconds, std::vector<std::pair<int, float>> hits)
        {
            juce::MidiBuffer m; for (auto [arm, v] : hits) m.addEvent (juce::MidiMessage::noteOn (1, octo::arms()[(size_t) arm].note, v), 0);
            for (double t = 0; t < seconds; t += 256.0 / 48000) { a.clear(); p.processBlock (a, m); m.clear(); e.board.drummer().tick (256.0 / 48000); e.board.look_(); ++frames; }
        };
        run (1.5, {});
        if (s == "groove" || s.startsWith ("mixer") || s == "small" || s == "muted") for (int i = 0; i < 9; ++i) run (i == 8 ? 0.03 : 0.125, i % 8 == 0 ? std::vector<std::pair<int, float>> { { 0, 1.0f }, { 2, 0.7f } } : i % 8 == 4 ? std::vector<std::pair<int, float>> { { 1, 0.9f }, { 2, 0.7f }, { 7, 0.8f } } : std::vector<std::pair<int, float>> { { i == 6 ? 3 : 2, 0.5f } });
        if (s == "fill") run (0.012, { { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 }, { 6, 1 }, { 7, 1 }, { 8, 1 }, { 9, 1 } });
        if (s == "cymbals") { run (0.25, { { 8, 0.8f } }); run (0.25, { { 0, 0.9f } }); run (0.03, { { 8, 0.8f }, { 9, 1 } }); }      // both at once, and who reaches for them
        if (s == "frenzy") for (int i = 0; i < 60; ++i) run (0.04, { { (i * 3) % octo::kDrums, 0.9f } });
        if (s == "asleep") run (12, {});
        if (s == "live") for (int i = 0; i < 40; ++i) { if (i % 10 == 0) p.engine.seen[(size_t) (i / 10)].hits++; while (! e.board.drummer().advance (1.0 / 60)) juce::Thread::sleep (1); if (i % 20 == 0) e.createComponentSnapshot (e.getLocalBounds(), true, 1.5f); }     // through the painter's thread, as in a window
        if (s == "strip")       // one hit, frame by frame, from the wind-up on
        {
            for (int i = 0; i < 3; ++i) run (0.5, { { 1, 0.95f } }); run (0.0, {}); { juce::ignoreUnused (frames); } juce::Image all (juce::Image::ARGB, 1120 * 2, 400 * 5, true); juce::Graphics g (all);
            for (int i = 0; i < 10; ++i) { if (i == 0) { run (0.34, { { 1, 0.95f } }); } else run (i < 3 ? 0.055 : i == 3 ? 0.028 : 0.034, i == 3 ? std::vector<std::pair<int, float>> { { 1, 0.95f } } : std::vector<std::pair<int, float>> {}); g.drawImageAt (e.createComponentSnapshot ({ 0, 100, 1120, 400 }), (i % 2) * 1120, (i / 2) * 400); }
            const auto f = dir.getChildFile (whole.replaceCharacter (':', '-') + ".png"); f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (all, out); continue;
        }
        if (s == "save") { e.board.askToSave(); e.board.asker.field.setText ("Wet Cement"); }
        if (s.startsWith ("build"))      // an argument of its own: OP_KIT, a kit to open, and OP_CRATE, a folder to dig in
        {
            const auto wait = [&] { for (int i = 0; i < 200; ++i) { breathe(); if (i > 20 && ! p.isLoading() && ! p.crate.digging()) break; } };
            if (const auto f = juce::SystemStats::getEnvironmentVariable ("OP_CRATE", {}); f.isNotEmpty()) { Places::crate() = dir.getChildFile ("no-such-crate"); p.openCrate (juce::File (f)); }
            if (const auto f = juce::SystemStats::getEnvironmentVariable ("OP_KIT", {}); f.isNotEmpty()) p.loadKitFile (juce::File (f));
            wait(); e.board.build (true); if (s == "buildkit") e.board.builder.browseFactory (1); wait(); e.board.look_(); e.board.builder.select (2);
        }
        if (s.startsWith ("chop"))       // OP_LOOP: the break to take apart. Says what it found
        {
            e.board.chopper.open (juce::File (juce::SystemStats::getEnvironmentVariable ("OP_LOOP", {}))); for (int i = 0; i < 1000 && ! e.board.chopper.any(); ++i) breathe();
            std::cout << e.board.chopper.title() << ": " << e.board.chopper.barsNow() << " bars\n"; for (const auto& x : e.board.chopper.slices()) std::cout << "  " << x.from << " to " << x.to << "  " << (x.drum >= 0 ? octo::arms()[(size_t) x.drum].name : "-") << "  " << juce::String (10 * std::log10 (x.loud + 1e-9f), 1) << " dB\n";
        }
        e.board.look_();
        const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, s.endsWith ("small") ? 1.0f : 1.5f);
        const auto f = dir.getChildFile (whole.replaceCharacter (':', '-') + ".png"); f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (img, out);
    }
    return 0;
}
