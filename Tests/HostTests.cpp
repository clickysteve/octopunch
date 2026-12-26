// The finished VST3, opened from outside as a DAW opens it: found, played at odd rates and block sizes, saved, restored, all its outputs switched on.
#include "Check.h"
int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init; if (argc < 2) { std::cout << "HostTests <Octo Punch.vst3>\n"; return 2; }
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    CHECK (found.size() == 1); if (found.isEmpty()) return 1;
    std::cout << found[0]->name << ", " << found[0]->manufacturerName << ", " << found[0]->category << ", " << found[0]->version << "\n"; CHECK (found[0]->isInstrument);
    const auto open = [&] { juce::String why; auto p = format.createInstanceFromDescription (*found[0], 48000, 256, why); if (p == nullptr) std::cout << why << "\n"; return p; };
    auto p = open(); CHECK (p != nullptr); if (p == nullptr) return 1;
    CHECK (p->acceptsMidi()); CHECK (p->getBusCount (false) == 9); CHECK (p->getMainBusNumOutputChannels() == 2);
    const auto play = [] (juce::AudioPluginInstance& q, int note, int block, int n = 12000)
    {
        juce::AudioBuffer<float> all (juce::jmax (2, q.getTotalNumOutputChannels()), n); all.clear();
        for (int at = 0; at < n; at += block) { juce::MidiBuffer m; if (at == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 1.0f), 0); juce::AudioBuffer<float> b (all.getArrayOfWritePointers(), all.getNumChannels(), at, juce::jmin (block, n - at)); q.processBlock (b, m); }
        return all;
    };
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int block : { 1, 33, 512, 4096 })
    { p->releaseResources(); p->setRateAndBufferSizeDetails (rate, block); p->prepareToPlay (rate, block); const auto b = play (*p, 36, block); CHECK (b.getMagnitude (0, b.getNumSamples()) > 0.05f); CHECK (b.getMagnitude (0, b.getNumSamples()) <= 1.01f); }
    // a parameter, through the project and back into a fresh one
    juce::AudioProcessorParameter* ink = nullptr; for (auto* q : p->getParameters()) if (q->getName (50) == "Ink") ink = q;
    CHECK (ink != nullptr); if (ink != nullptr) { ink->setValue (0.61f); play (*p, 36, 4096); juce::MemoryBlock s; p->getStateInformation (s); CHECK (s.getSize() > 1000); auto q = open(); q->setStateInformation (s.getData(), (int) s.getSize()); for (auto* x : q->getParameters()) if (x->getName (50) == "Ink") NEAR (x->getValue(), 0.61, 0.002); }
    // every output on
    p->releaseResources(); CHECK (p->enableAllBuses()); CHECK (p->getTotalNumOutputChannels() == 18); p->setRateAndBufferSizeDetails (48000, 256); p->prepareToPlay (48000, 256);
    for (auto* q : p->getParameters()) if (q->getName (50) == "SNARE Output") q->setValue (1);
    play (*p, 100, 256); const auto b = play (*p, 38, 256); CHECK (b.getMagnitude (4, 0, b.getNumSamples()) > 0.03f);
    { const std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditor()); CHECK (e != nullptr); if (e != nullptr) CHECK (e->getWidth() == 1120 || e->getWidth() > 400); }
    std::cout << checks << " checks, " << failures << " failed\n"; return failures != 0;
}
