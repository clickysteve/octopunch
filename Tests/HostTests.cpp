// The finished VST3, opened from outside as a DAW opens it: found, played at odd rates and block sizes, saved, restored, all its outputs switched on.
// HostTests <Octo Punch.vst3> save <file>  leaves a project made by whichever version that is.
// HostTests <Octo Punch.vst3> hear <project> <file>  plays one, note by note, into a file of floats, to compare one version with another.
#include "Check.h"
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init; if (argc < 2) { std::cout << "HostTests <Octo Punch.vst3>\n"; return 2; }
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    CHECK (found.size() == 1); if (found.isEmpty()) return 1;
    std::cout << found[0]->name << ", " << found[0]->manufacturerName << ", " << found[0]->category << ", " << found[0]->version << "\n"; CHECK (found[0]->isInstrument);
    const auto open = [&] { juce::String why; auto p = format.createInstanceFromDescription (*found[0], 48000, 256, why); if (p == nullptr) std::cout << why << "\n"; return p; };
    auto p = open(); CHECK (p != nullptr); if (p == nullptr) return 1;
    CHECK (p->acceptsMidi()); CHECK (p->getBusCount (false) == 11); CHECK (p->getMainBusNumOutputChannels() == 2);
    const auto play = [] (juce::AudioPluginInstance& q, int note, int block, int n = 12000)
    {
        juce::AudioBuffer<float> all (juce::jmax (2, q.getTotalNumOutputChannels()), n); all.clear();
        for (int at = 0; at < n; at += block) { juce::MidiBuffer m; if (at == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 1.0f), 0); juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), all.getNumChannels(), at, juce::jmin (block, n - at)); q.processBlock (b, m); }
        return all;
    };
    if (argc > 3)
    {
        const auto at = [&] (int i) { return juce::File::getCurrentWorkingDirectory().getChildFile (argv[i]); }; juce::MemoryBlock s; p->prepareToPlay (48000, 256);
        if (juce::String (argv[2]) == "save")
        {
            for (auto* q : p->getParameters()) { const auto n = q->getName (50); if (n == "OPEN Pitch") q->setValue (0.6f); if (n == "FX Level") q->setValue (0.7f); if (n == "TOM L Echo") q->setValue (0.4f); }
            play (*p, 100, 256); p->getStateInformation (s); at (3).replaceWithData (s.getData(), s.getSize()); for (auto* q : p->getParameters()) std::cout << q->getName (50) << "\n"; return 0;
        }
        at (3).loadFileAsData (s); p->setStateInformation (s.getData(), (int) s.getSize()); juce::FileOutputStream o (at (4)); o.setPosition (0); o.truncate();
        for (int note = 30; note < 65; ++note) { play (*p, 100, 256, 96000); const auto b = play (*p, note, 256, 24000); for (int c = 0; c < 2; ++c) o.write (b.getReadPointer (c), 24000 * sizeof (float)); } return 0;
    }
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int block : { 1, 33, 512, 4096 })
    { p->releaseResources(); p->setRateAndBufferSizeDetails (rate, block); p->prepareToPlay (rate, block); const auto b = play (*p, 36, block); CHECK (b.getMagnitude (0, b.getNumSamples()) > 0.05f); CHECK (b.getMagnitude (0, b.getNumSamples()) <= 1.01f); }
    // a parameter, through the project and back into a fresh one
    juce::AudioProcessorParameter* ink = nullptr; for (auto* q : p->getParameters()) if (q->getName (50) == "Ink") ink = q;
    CHECK (ink != nullptr); if (ink != nullptr) { ink->setValue (0.61f); play (*p, 36, 4096); juce::MemoryBlock s; p->getStateInformation (s); CHECK (s.getSize() > 1000); auto q = open(); q->setStateInformation (s.getData(), (int) s.getSize()); for (auto* x : q->getParameters()) if (x->getName (50) == "Ink") NEAR (x->getValue(), 0.61, 0.002); }
    // every output on
    p->releaseResources(); CHECK (p->enableAllBuses()); CHECK (p->getTotalNumOutputChannels() == 22); p->setRateAndBufferSizeDetails (48000, 256); p->prepareToPlay (48000, 256);
    for (auto* q : p->getParameters()) if (q->getName (50) == "SNARE Output") q->setValue (1);
    play (*p, 100, 256); const auto b = play (*p, 38, 256); CHECK (b.getMagnitude (4, 0, b.getNumSamples()) > 0.03f);
    // the ride and the crash came later, so they come after everything that automation may know by number
    { int firstNew = -1, lastOld = -1, i = 0; for (auto* q : p->getParameters()) { const auto n = q->getName (50); if (n.startsWith ("RIDE") || n.startsWith ("CRASH")) { if (firstNew < 0) firstNew = i; } else if (n.startsWith ("CLAP") || n == "Ink" || n == "MIDI Channel") lastOld = i; ++i; } CHECK (lastOld > 0 && firstNew == lastOld + 1); }
    { const std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor()); CHECK (e != nullptr); if (e != nullptr) CHECK (e->getWidth() == 1120 || e->getWidth() > 400); }
    std::cout << checks << " checks, " << failures << " failed\n"; return failures != 0;
}
