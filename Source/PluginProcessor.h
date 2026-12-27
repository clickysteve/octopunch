#pragma once
#include <JuceHeader.h>
#include "Engine.h"
#include "KitFile.h"
#include "FactoryKits.h"
#include "Crate.h"

// Where things are kept on disk. The tests point these somewhere else.
struct Places
{
    static juce::File& kits();          // one .kit.zip per saved kit
    static juce::File& crate();         // remembers the last sample folder
    static juce::File& skin();          // remembers which skin the window wears
    static juce::File& gridTheory();    // Grid Theory's Instruments folder
};

class OctoPunchProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    OctoPunchProcessor();
    ~OctoPunchProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    // Kits live in the plugin's own menu: hosts that restore a "program" on load would otherwise overwrite the saved settings.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Parameters. "a1_level" is the first arm's level; the macros have no prefix.
    static juce::String armId (int arm, const juce::String& id) { return "a" + juce::String (arm + 1) + "_" + id; }
    static const std::array<const char*, octo::kMacros>& macroIds();
    static const juce::StringArray& mixIds();       // the output stage and the shared effects: they belong to the kit too
    float value (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    float value (int arm, const char* id) const { return value (armId (arm, id)); }
    void set (const juce::String& id, float plain);
    void set (int arm, const char* id, float plain) { set (armId (arm, id), plain); }
    float macroNow (int macro) const;       // where it is, with whatever a MIDI controller has done to it

    // Sounds. All from the message thread; reading and decoding happen on another one.
    void load (int arm, const juce::Array<juce::File>&, bool alongside);    // alongside: keep what is there and add variations
    void loadHeap (const juce::Array<juce::File>&);                         // a pile of files, or a folder: sorted out by name
    void removeTake (int arm, int take);                                    // -1: all of them
    octo::Takes::Ptr takes (int arm) const { return engine.shelf.get (arm); }
    bool isLoading() const { return pool.getNumJobs() > 0; }

    // Kits
    juce::StringArray savedKits() const;
    static juce::File kitFile (const juce::String& name) { return Places::kits().getChildFile (name + octo::KitFile::kEnding); }
    juce::String kitName() const { const juce::ScopedLock sl (words); return kitName_; }
    void loadFactory (int index);
    void loadKitFile (const juce::File&);
    bool saveKit (const juce::File&, const juce::String& name);
    void emptyKit();

    // The crate
    octo::Crate crate;
    void openCrate (const juce::File&);
    juce::File crateFolder() const;
    void shuffle (int arm = -1);        // new sounds for that arm, or for everyone who isn't locked
    void remember(); bool goBack(); bool canGoBack() const { return ! moments.empty(); }

    // Puts a profile of this kit's notes and macros where Grid Theory looks for them.
    juce::Result tellGridTheory() const;
    static juce::String gridTheoryProfile (const std::function<int (int arm, bool also)>& note, int channel);
    void gridTheoryNotes();             // back to the notes of Grid Theory's default lanes

    // A line of news for the window. Changes `newsCount` each time.
    void say (const juce::String&);
    juce::String news() const { const juce::ScopedLock sl (words); return news_; }
    std::atomic<int> newsCount { 0 }, soundsChanged { 0 };

    // What the window is showing, kept with the project.
    std::atomic<int> chosen { 0 }; std::atomic<bool> shades { false }, mixing { false };

    juce::AudioProcessorValueTreeState apvts;
    octo::Engine engine;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static BusesProperties outputs();
    static const juce::StringArray& kitIds();       // the arm parameters that belong to a kit; the rest belong to the project
    octo::Settings read();
    octo::Kit collect() const;
    void apply (const octo::Kit&, bool respectLocks);
    void work (std::function<std::function<void()> ()> job);      // off the message thread, then what it returns back on it
    void setTakes (int arm, octo::Takes::Ptr, bool wholeThing);
    void timerCallback() override { engine.shelf.tidy(); }

    struct Raw
    {
        std::atomic<float> *level, *pan, *pitch, *start, *end, *attack, *decay, *tone, *peak, *drive, *crush, *velocity, *wander, *stumble,
                           *reverse, *play, *overlap, *choke, *pick, *mute, *solo, *out, *note, *also,
                           *echo, *cave, *smash, *through;
    };
    std::array<Raw, octo::kArms> raw;
    std::array<juce::RangedAudioParameter*, octo::kMacros> macro {};
    std::array<float, octo::kMacros> macroWas {};
    std::atomic<float> *through_ = nullptr, *limit_ = nullptr, *channel_ = nullptr;
    std::array<std::atomic<float>*, 11> mix_ {};      // in the order of mixIds()
    double bpm = 120;

    struct Moment { std::map<juce::String, float> values; std::array<octo::Takes::Ptr, octo::kArms> takes; juce::String name; };
    std::vector<Moment> moments;
    juce::CriticalSection words; juce::String kitName_, news_;
    juce::File crateFolder_; bool shuffleWhenReady = false;
    std::array<int, octo::kArms> asked {};      // so a slow load can't land on top of a newer one
    juce::Random dice;
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Octo Punch loader").withNumberOfThreads (1) };
    JUCE_DECLARE_WEAK_REFERENCEABLE (OctoPunchProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OctoPunchProcessor)
};
