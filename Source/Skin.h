// The whole window in another style. Every control there is lives in SkinView; a skin says where they go, page by page, and how they are drawn.
#pragma once
#include "PluginEditor.h"

namespace skins
{
enum { underTheSea, fightNight, sheetTangerine, sheetRed, sheetColours, kSkins };
const juce::StringArray& names();
int load();                 // the one that was chosen last, in any window; Fight Night until somebody chooses
void save (int);
std::unique_ptr<look::Look> look (int);             // what the shared controls wear
std::unique_ptr<SkinView> make (int, Board&);       // null for Under the Sea, which is the Board itself
juce::Path shape (const char* svg);                 // the d of an SVG path
}

// A name, a bar and a number. The skin draws the bar; double-click it for the usual setting, or the number to type one.
struct Ctl : juce::Component
{
    enum Kind { bar, level, dot, fader, block };
    Ctl (SkinView&, const juce::String& id, const juce::String& label, const juce::String& tip, Kind = bar);
    void attach (const juce::String& id);
    void place (juce::Rectangle<int> name, juce::Rectangle<int> bar, juce::Rectangle<int> value);      // in the parent's coordinates; an empty name isn't drawn
    void paint (juce::Graphics&) override;
    void refresh();
    float at() const { return (float) slider.valueToProportionOfLength (slider.getValue()); }
    float zero() const { return fromLeft ? 0.0f : (float) slider.valueToProportionOfLength (0); }
    mutable struct Bar : juce::Slider { explicit Bar (Ctl& c) : owner (c) {} void paint (juce::Graphics&) override; Ctl& owner; } slider { *this };
    juce::Label value;
    juce::String name; const Kind kind; bool fromLeft = true; int arm = -1;
    juce::Colour tint, words; float nameSize = 16, valueSize = 15; juce::Justification nameJust = juce::Justification::centredLeft;
    float ghost = -1, meter = 0;        // where a MIDI controller has it, if elsewhere; how loud, for a level
private:
    SkinView& skin; juce::Rectangle<int> nameAt; std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

// A drummer: notices hits, gets excited, gets bored. How it looks is up to the skin.
class Scene : public Painted, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    Scene (Board&, int w, int h);
    void tick (double) final;
    bool anythingNew() const override;
    bool asleep() const override { return drowsy > 0.95f; }
    float energy() const override { return heat; }
    juce::String newsNow() const { return now - newsAt < 6 ? news : juce::String(); }
    virtual int drumAt (juce::Point<float>) const = 0; virtual float middle (int, juce::Point<float>) const { return 0.9f; }      // how near the middle of it: 0..1
    void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { over = -1; }
    juce::String getTooltip() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragMove (const juce::StringArray&, int x, int y) override { over = drumAt ({ (float) x, (float) y }); }
    void fileDragExit (const juce::StringArray&) override { over = -1; }
    void filesDropped (const juce::StringArray&, int, int) override;
protected:
    struct Limb { juce::uint32 seen = 0; double last = -100, gap = 0, gapBefore = 0; float power = 0, flash = 0; bool muted = false, empty = false; };
    virtual void strike (int arm, float velocity) = 0; virtual void move (float dt) = 0;
    float due (int arm) const;          // seconds until the next hit, if this arm is keeping time; otherwise 99
    float since (int arm) const { return (float) juce::jmin (99.0, now - limbs[(size_t) arm].last); }
    Board& board; OctoPunchProcessor& proc; std::array<Limb, octo::kDrums> limbs; juce::Random dice { 8 };
    double now = 0, hitLast = -100, blinkAt = 2; float heat = 0, frenzy = 0, drowsy = 0, blink = 0; std::atomic<int> over { -1 };
private:
    int newsSeen = 0, strayShown = octo::kNoNote; double newsAt = -100; juce::String news;
};

class SkinView : public juce::Component
{
public:
    explicit SkinView (Board&); ~SkinView() override { setLookAndFeel (nullptr); }
    virtual void look_();               // everything that has to keep up with the processor
    virtual Scene& scene() = 0; virtual int opening() const { return 0; }        // the page to start on
    virtual void drawBar (juce::Graphics&, juce::Rectangle<float>, const Ctl&) = 0;
    void turnTo (int page); int page = 0;
    void mouseDown (const juce::MouseEvent&) override { board.grabKeyboardFocus(); }
    Board& board; OctoPunchProcessor& proc;
protected:
    virtual void layOut() = 0;          // puts whatever belongs on this page where it goes, with put()
    virtual void chosenChanged() {}
    void put (juce::Component& c, int x, int y, int w, int h) { c.setBounds (x, y, w, h); c.setVisible (true); }
    void put (Ctl& c, juce::Rectangle<int> name, juce::Rectangle<int> bar, juce::Rectangle<int> value) { c.place (name, bar, value); c.setVisible (true); }
    juce::TextButton& tab (const juce::String& name, const juce::String& tip, int page);
    juce::OwnedArray<Ctl> knobs, macros, effects; juce::OwnedArray<Picker> pickers;      // knobs and pickers in the order of armSpecs() and armChoices(); effects by effectIds
    Wave wave; NotePicker note, also; StageMenu armThrough, through; Picker channel, time;
    Switch reverse, limit, lock, mute, solo, match;
    juce::TextButton load { "LOAD" }, roll { "ANOTHER" }, save { "SAVE" }, folder { "FOLDER" }, shuffle { "SHUFFLE" }, undo { "UNDO" }, prev { "<" }, next { ">" }, skin { "SKIN" }, build { "BUILD" }, more { "MORE" };
    MenuBox kit; juce::OwnedArray<juce::TextButton> tabs;
    int chosenSeen = -1, soundsSeen = -1;
};
