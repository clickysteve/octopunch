// Draws the real editor to PNGs without a window:  Snapshot <folder> [scene ...]
// Scenes: rest, groove, fill (all at once), frenzy, asleep, muted, empty, save, small, live; bench times the drawing instead
#include "PluginEditor.h"
#include <iostream>
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "."); dir.createDirectory();
    juce::StringArray scenes; for (int i = 2; i < argc; ++i) scenes.add (argv[i]);
    if (scenes.isEmpty()) scenes = { "rest", "groove", "fill", "frenzy", "asleep", "muted", "empty", "save", "small" };
    for (const auto& s : scenes)
    {
        if (s == "bench")       // how long a frame of a busy drummer takes, at retina size
        {
            OctoPunchProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); Stage stage (p); stage.setBounds (0, 0, Stage::W, Stage::H);
            juce::Image im (juce::Image::ARGB, Stage::W * 2, Stage::H * 2, true); constexpr int n = 150; const double t = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < n; ++i) { if (i % 6 == 0) { auto& e = p.engine.seen[(size_t) (i / 6 % 8)]; e.velocity = 0.9f; e.hits++; } stage.tick (1.0 / 60); juce::Graphics g (im); g.addTransform (juce::AffineTransform::scale (2)); stage.paint (g); }
            std::cout << (juce::Time::getMillisecondCounterHiRes() - t) / n << " ms a frame\n"; continue;
        }
        OctoPunchProcessor p; p.setPlayConfigDetails (0, 2, 48000, 256); p.prepareToPlay (48000, 256);
        if (s == "muted") for (int i : { 0, 3, 7, 4 }) p.set (i, "mute", 1);
        if (s == "empty") p.emptyKit();
        if (s == "groove") p.chosen = 1;
        if (s == "small") { p.chosen = 6; p.shades = true; }
        OctoPunchEditor e (p); if (s == "small") e.setSize (840, 600);
        juce::AudioBuffer<float> a (2, 256); int frames = 0;
        const auto run = [&] (double seconds, std::vector<std::pair<int, float>> hits)
        {
            juce::MidiBuffer m; for (auto [arm, v] : hits) m.addEvent (juce::MidiMessage::noteOn (1, octo::arms()[(size_t) arm].note, v), 0);
            for (double t = 0; t < seconds; t += 256.0 / 48000) { a.clear(); p.processBlock (a, m); m.clear(); e.board.stage.tick (256.0 / 48000); ++frames; }
        };
        run (1.5, {});
        if (s == "groove" || s == "small" || s == "muted") for (int i = 0; i < 9; ++i) run (i == 8 ? 0.03 : 0.125, i % 8 == 0 ? std::vector<std::pair<int, float>> { { 0, 1.0f }, { 2, 0.7f } } : i % 8 == 4 ? std::vector<std::pair<int, float>> { { 1, 0.9f }, { 2, 0.7f }, { 7, 0.8f } } : std::vector<std::pair<int, float>> { { i == 6 ? 3 : 2, 0.5f } });
        if (s == "fill") run (0.012, { { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 }, { 6, 1 }, { 7, 1 } });
        if (s == "frenzy") for (int i = 0; i < 60; ++i) run (0.04, { { (i * 3) % 8, 0.9f } });
        if (s == "asleep") run (12, {});
        if (s == "live") for (int i = 0; i < 40; ++i) { if (i % 10 == 0) p.engine.seen[(size_t) (i / 10)].hits++; while (! e.board.stage.advance (1.0 / 60)) juce::Thread::sleep (1); if (i % 20 == 0) e.createComponentSnapshot (e.getLocalBounds(), true, 1.5f); }     // through the painter's thread, as in a window
        if (s == "save") { e.board.askToSave(); e.board.asker.field.setText ("Wet Cement"); }
        e.board.look_();
        const auto img = e.createComponentSnapshot (e.getLocalBounds(), true, s == "small" ? 1.0f : 1.5f);
        const auto f = dir.getChildFile (s + ".png"); f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (img, out);
    }
    return 0;
}
