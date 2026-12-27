#pragma once
#include <JuceHeader.h>
#include "Engine.h"
#include "KitFile.h"
#include "FactoryKits.h"
#include "Crate.h"
#include "Chop.h"
#include "Launchpad.h"

// Where things are kept on disk. The tests point these somewhere else.
struct Places
{
    static juce::File& kits();          // one .kit.zip per saved kit
    static juce::File& crate();         // remembers the last sample folder
    static juce::File& skin();          // remembers which skin the window wears
    static juce::File& launchpad();     // remembers whether to use one
    static juce::File& gridTheory();    // Grid Theory's Instruments folder
};

class OctoPunchProcessor : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorParameter::Listener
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
    void load (int arm, const juce::Array<juce::File>&, bool alongside, int at = -1);    // alongside: keep what is there and add variations, at the end unless told where
    void loadHeap (const juce::Array<juce::File>&);                         // a pile of files, or a folder: sorted out by name
    void removeTake (int arm, int take);                                    // -1: all of them
    octo::Trim trimOf (int arm, int take) const;                            // which part of it plays, tuning and level: its own, within its arm's start and end
    void setTrim (int arm, int take, const octo::Trim&);                    // not a step for UNDO by itself: see touch()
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
    void turnKit (int by);              // the next one along, made for you or your own
    using Opened = std::function<void (std::shared_ptr<octo::Kit>, juce::String why)>;
    void lookInside (const juce::File&, Opened);        // reads a kit and changes nothing

    // Building one, a sound at a time. Each of these is one step for UNDO.
    using Sounds = juce::ReferenceCountedArray<octo::Sample>;
    int place (int arm, const Sounds&, int at = -1);                    // before that variation, or at the end; says how many there was room for
    void moveTake (int from, int take, int to, int at = -1);            // to another arm, or to another place on the same one
    void setAside (int arm, int take);                                  // still in the kit, but nobody plays it
    void takeBack (int spare, int sound, int arm, int at = -1);         // and the other way
    void dropSpare (int spare, int sound);
    std::shared_ptr<const octo::Baggage> baggage() const { const juce::ScopedLock sl (words); return baggage_; }     // never null
    void describe (const juce::String&);
    void audition (octo::Sample::Ptr);                                  // hear it without putting it in the kit
    void auditionFile (const juce::File&);

    // Chopping. Listening to it takes a moment, so what was found comes back later. The kit only changes with chopUp(), which is one step for UNDO.
    using TakenApart = std::function<void (std::shared_ptr<octo::Break>, juce::String why)>;
    void takeApart (const juce::File&, TakenApart); void takeApart (octo::Sample::Ptr, TakenApart);
    void chopUp (octo::Sample::Ptr, const std::vector<octo::Slice>&);       // drums with no slices, and locked ones, stay as they are
    juce::File loopDropped() const { return loop_; } std::atomic<int> loopsDropped { 0 };       // one loop by itself, for the window to ask about

    // The crate
    octo::Crate crate;
    void openCrate (const juce::File&);
    juce::File crateFolder() const;
    void shuffle (int arm = -1);        // new sounds for that arm, or for everyone who isn't locked
    // One step back for each thing done. Whoever turns a knob calls touch() first and settle() when they let go, with the same word for the
    // same knob; for parameters it happens by itself. Turning it again straight away is still the same step, and turning it nowhere is none.
    void touch (const juce::String& what); void settle (const juce::String& what);
    void setInPassing (const juce::String& id, float plain) { const Quietly q (*this); set (id, plain); }        // and nobody needs to go back to it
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
    std::unique_ptr<LaunchpadHub> launchpad;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    static BusesProperties outputs();
    static const juce::StringArray& kitIds();       // the arm parameters that belong to a kit; the rest belong to the project
    octo::Settings read();
    octo::Kit collect() const;
    void apply (const octo::Kit&, bool respectLocks);
    void work (std::function<std::function<void()> ()> job);      // off the message thread, then what it returns back on it
    void setBaggage (std::shared_ptr<const octo::Baggage>);
    void setTakes (int arm, octo::Takes::Ptr, bool wholeThing);
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override;
    struct Quietly { explicit Quietly (OctoPunchProcessor& o) : p (o) { ++p.quiet; } ~Quietly() { --p.quiet; } OctoPunchProcessor& p; };      // what the plugin does by itself is no step
    std::atomic<int> quiet { 0 };
    void timerCallback() override { engine.shelf.tidy(); engine.audition.tidy(); }

    struct Raw
    {
        std::atomic<float> *level, *pan, *pitch, *start, *end, *attack, *decay, *tone, *peak, *drive, *crush, *velocity, *wander, *stumble,
                           *reverse, *play, *overlap, *choke, *pick, *mute, *solo, *out, *note, *also,
                           *echo, *cave, *smash, *through;
    };
    std::array<Raw, octo::kDrums> raw;
    std::array<juce::RangedAudioParameter*, octo::kMacros> macro {};
    std::array<float, octo::kMacros> macroWas {};
    std::atomic<float> *through_ = nullptr, *limit_ = nullptr, *channel_ = nullptr;
    std::array<std::atomic<float>*, 12> mix_ {};      // in the order of mixIds()
    double bpm = 120;

    struct Moment { std::map<juce::String, float> values; std::array<octo::Takes::Ptr, octo::kDrums> takes; juce::String name; std::shared_ptr<const octo::Baggage> baggage; };
    Moment present() const; static bool same (const Moment&, const Moment&);
    static constexpr int kMostSteps = 200, kMostSounds = 30;        // changes of sound are fewer, because each may hold on to eight samples
    std::vector<Moment> moments; juce::uint32 stamp = 0;            // stamp: changes whenever moments does
    struct { juce::String what; juce::uint32 stamp = 0, at = 0; bool added = false; } touched;
    juce::CriticalSection words; juce::String kitName_, news_; std::shared_ptr<const octo::Baggage> baggage_ { std::make_shared<octo::Baggage>() };
    juce::File crateFolder_, loop_; bool shuffleWhenReady = false;
    std::array<int, octo::kDrums> asked {};      // so a slow load can't land on top of a newer one
    int listening = 0; juce::Random dice;
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Octo Punch loader").withNumberOfThreads (1) };
    JUCE_DECLARE_WEAK_REFERENCEABLE (OctoPunchProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OctoPunchProcessor)
};
