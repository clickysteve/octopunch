// A Novation Launchpad as Octo Punch's own controller. LaunchpadProtocol.h has the bytes, PadSurface decides what each pad
// means and how it is lit, and LaunchpadHub looks after the device. Laid out for the Mini [MK3]; every other one works too.
//
// The device is opened directly and not through the DAW, as Grid Theory does it: programmer mode on its "MIDI" port.
#pragma once
#include "Arms.h"
#include "PadText.h"

class OctoPunchProcessor;

namespace octo
{
// What the pads need to know about the kit, gathered once a frame.
struct PadState
{
    struct One { int takes = 0, last = 0; float loud = 0, level = 0; bool mute = false, solo = false, lock = false, reverse = false; };
    std::array<One, kDrums> arm;
    int chosen = 0; bool canGoBack = false;
};

struct PadCommand
{
    enum What { none, choose, toggle, level, hold, letGo, shuffle, another, undo, kit, stop };
    What what = none; int arm = -1; const char* id = nullptr; float value = 0;      // hold and letGo: a parameter pushed up for as long as a button is down
};

class PadSurface
{
public:
    enum View { viewPads, viewTakes, viewLevels, viewMix, kViews };
    static const char* viewName (View);

    void setModel (launchpad::Model m) { model = m; }
    void setView (View v) { view = v; }
    // TAKES, LEVEL and MIX have eight rows or columns for ten drums: this is the first one showing, 0 or 2. The view's own button turns it.
    int getFirst() const { return first; }
    static constexpr int kTurn = kDrums - 8;
    View getView() const { return view; }
    PadCommand handle (int id, bool down, const PadState&);         // everything but the hit itself, which can't wait for the window
    launchpad::Frame render (const PadState&) const;

    // Which drum a pad hits in a view, and how hard. Safe on any thread. arm -1: none.
    struct Strike { int arm = -1; float velocity = 0; int take = -1; };
    static Strike strike (View, int id, bool hasVelocity, float velocity, int first = 0);
    static int onPads (int row, int col);        // whose pad it is, in PADS

    enum Button { nothing, up, down, left, right, toPads, toTakes, toLevels, toMix, doShuffle, doAnother, doUndo, holdInk, holdDive, holdSqueeze, holdSnip, doStop };
    static Button buttonAt (launchpad::Model, int id);
    static constexpr std::array<float, 8> kSteps { -48, -24, -18, -12, -6, -3, 0, 6 };     // LEVELS, from the bottom, in dB
private:
    launchpad::Model model = launchpad::Model::MiniMk3; View view = viewPads; int first = 0;
    std::array<PadCommand, launchpad::kNumIds> pushed;       // what each held pad is holding up, whatever the view does meanwhile
};
} // namespace octo

class LaunchpadHub : private juce::Timer, private juce::MidiInputCallback
{
public:
    explicit LaunchpadHub (OctoPunchProcessor&);
    ~LaunchpadHub() override;

    // One switch for this computer, off until somebody asks: Grid Theory may be using the same Launchpad.
    static bool isOn(); static void setOn (bool);
    void claim();                       // several Octo Punches, one Launchpad: whoever's window was opened last
    juce::String connected() const { return out == nullptr && ! send ? juce::String() : juce::String (octo::launchpad::modelName (model)); }

    // For the tests: a Launchpad that isn't there.
    using Send = std::function<void (const std::vector<uint8_t>&)>;
    void pretend (octo::launchpad::Model, Send); void receive (const juce::MidiMessage&); void refresh();
    octo::PadSurface surface;
private:
    void timerCallback() override; void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override { receive (m); }
    void look(); void open (const juce::MidiDeviceInfo&, octo::launchpad::Model); void begin (octo::launchpad::Model); void close();
    void raw (const std::vector<uint8_t>&); void carryOut (const octo::PadCommand&); octo::PadState gather() const;
    juce::String idOf (const octo::PadCommand&) const;

    OctoPunchProcessor& proc;
    std::unique_ptr<juce::MidiInput> in; std::unique_ptr<juce::MidiOutput> out; juce::String port; Send send;
    octo::launchpad::Model model = octo::launchpad::Model::None; std::atomic<octo::launchpad::Model> heard { octo::launchpad::Model::None };
    octo::launchpad::Frame sent {}; bool everything = true; int tick = 0;
    std::string word; double wordAt = 0;                                    // the view's name, crossing the pads
    std::map<juce::String, float> held;                                     // what each held-up parameter goes back to
    std::atomic<int> view { 0 }, first { 0 }; std::array<std::atomic<int>, octo::kDrums> counts;      // for the MIDI thread
    struct Event { int id; bool down; }; std::array<Event, 256> events; juce::AbstractFifo queue { 256 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LaunchpadHub)
};
