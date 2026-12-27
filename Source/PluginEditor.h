#pragma once
#include "Stage.h"
#include "Mixer.h"
#include "Builder.h"
#include "Chopper.h"

struct NotePicker : juce::Component
{
    NotePicker (OctoPunchProcessor&, bool second);
    void resized() override { box.setBounds (0, 17, getWidth(), getHeight() - 17); }
    void paint (juce::Graphics&) override;
    void show();                // called now and then: what it is, and whether the note it was waiting for has come
    MenuBox box;
private:
    juce::String id() const { return OctoPunchProcessor::armId (proc.chosen, also ? "also" : "note"); }
    OctoPunchProcessor& proc; const bool also; int learning = -1;
};

// A question, asked inside the plugin's own window: hosts do not always cope with a second one.
struct Asker : juce::Component
{
    Asker();
    using Done = std::function<void (const juce::String&)>;
    void ask (const juce::String& title, const juce::String& button, Done);                       // yes or no
    void askName (const juce::String& title, const juce::String& start, Done,
                  std::function<std::pair<juce::String, juce::String> (const juce::String&)> look); // what to say about it, and the button's words (none: not allowed)
    void tell (const juce::String& title);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { if (! card().contains (e.getPosition())) close(); }
    bool keyPressed (const juce::KeyPress&) override;
    void close() { setVisible (false); }
    juce::TextEditor field; juce::TextButton yes, no { "CANCEL" };
private:
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (430, 178); }
    void open (const juce::String& title, Done); void looked();
    juce::String title_, note; Done done; std::function<std::pair<juce::String, juce::String> (const juce::String&)> look_;
};

// One arm at a glance: what it's holding, how loud, and whether it may.
struct Card : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    Card (OctoPunchProcessor&, int arm);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void look_();               // called now and then
    std::function<void (int)> onChoose, onMenu;
private:
    OctoPunchProcessor& proc; const int arm; bool dropping = false, chosen = false;
    juce::String sound, notes; float glow = 0;
    Switch mute { "Mute", "M", look::red }, solo { "Solo", "S", look::mustard }, lock { "Lock", "lock", look::mustard };
    juce::Slider level { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox }; juce::SliderParameterAttachment levelAttachment;
};

// A number to drag, on the waveform: something the variation in view has to itself. Double-click for none.
struct Nudge : juce::Slider
{
    Nudge (const juce::String& name, const juce::String& unit, double most, const juce::String& tip);
    void paint (juce::Graphics&) override;
    const juce::String unit;
};

// The chosen arm's sound, with handles for where it starts and ends, and its variations underneath.
struct Wave : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    explicit Wave (OctoPunchProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void look_();
    void resized() override;
    void start() { shown = 0; picked = false; }       // another arm
    int shown = 0;              // which variation. It follows what is playing until somebody picks one to work on
    std::function<void (bool alongside)> onBrowse;
private:
    static constexpr int kChips = 30;
    juce::Rectangle<int> picture() const { return getLocalBounds().withTrimmedBottom (kChips + 6); }
    juce::Rectangle<int> chip (int) const;          // 0..7 the variations, then "+"
    juce::Rectangle<int> bin() const { return juce::Rectangle<int> (24, 24).withPosition (picture().getRight() - 30, 6); }
    float xOf (float percent) const { return 8 + percent * 0.01f * (float) (picture().getWidth() - 16); }
    int handleAt (juce::Point<int>) const;          // 0 start, 1 end, -1 neither
    juce::Rectangle<int> number (int i) const { return juce::Rectangle<int> (60, 22).withPosition (bin().getX() - 128 + i * 63, 7); }      // 0 level, 1 pitch
    Nudge level { "Variation level", "dB", octo::Trim::kLevel, "How loud this variation is, on top of LEVEL. Drag it; double-click for none." },
          pitch { "Variation pitch", "st", octo::Trim::kPitch, "This variation's own tuning, on top of PITCH. Drag it; double-click for none." };
    bool picked = false, byHand = false; int arm = 0, take = 0;     // whose numbers or flags are being moved
    juce::String word (const char* what) const { return "take " + juce::String (arm) + " " + juce::String (take) + " " + what; }
    OctoPunchProcessor& proc; bool dropping = false; int holding = -1; juce::uint32 hitsWere = 0; float headWas = -2;
};

class SkinView;
class Board : public juce::Component
{
public:
    static constexpr int W = 1120, H = 800, kCards = 452, kPanel = 552;
    explicit Board (OctoPunchProcessor&); ~Board() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); }
    void choose (int arm);
    void askToSave();
    void showMixer (bool);      // or the chosen arm's sound
    void look_();               // everything that has to keep up with the processor
    void wear (int skin); int wearing = 0;                  // one of skins::names()
    std::function<void (std::unique_ptr<look::Look>)> onLook;
    Painted& drummer();         // whoever is playing just now
    OctoPunchProcessor& proc; Stage stage; Asker asker; Mixer mixer; Builder builder { *this }; Chopper chopper { *this };
    juce::PopupMenu kitMenu(); juce::PopupMenu armMenu (int arm); juce::PopupMenu skinMenu();
    void turnKit (int by); void reroll (int arm);           // -1: the whole kit
    void browse (int arm, bool alongside); void browseFolder(); void browseKit(); void exportKit (const juce::String& name);
    using Chosen = std::function<void (const juce::File&)>; void pickFolder (Chosen); void pickKit (Chosen);
    void build (bool);          // open or close the kit builder
    void pickLoop(); void pickMidi (const juce::String& name, std::function<void (const juce::File&)>);
    void show (juce::PopupMenu, juce::Component&);
    std::unique_ptr<SkinView> view;                         // null when it's Under the Sea
private:
    void frame(); juce::VBlankAttachment screen { this, [this] { frame(); } };
    juce::OwnedArray<Card> cards; juce::OwnedArray<Knob> armKnobs, macros; juce::OwnedArray<Picker> armPickers;
    Wave wave; NotePicker note, also;
    Switch reverse { "Reverse", "REVERSE", look::mustard }, limit { "Soft limit", "SOFT LIMIT", look::mustard }, match { "Match loudness", "MATCH", look::mustard };
    juce::TextButton load { "LOAD" }, roll { "ANOTHER" };
    Picker through, channel;
    MenuBox kit; juce::TextButton prev { "<" }, next { ">" }, save { "SAVE" }, folder { "FOLDER" }, shuffle { "SHUFFLE" }, undo { "UNDO" };
    juce::TextButton soundTab { "SOUND" }, mixerTab { "MIXER" }, buildTab { "BUILD" }, skin { "SKIN" }; std::vector<juce::Component*> soundParts;
    int soundsSeen = -1, chosenSeen = -1, loopsSeen = 0; double last = 0, slow = 0, owed = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};

class OctoPunchEditor : public juce::AudioProcessorEditor
{
public:
    explicit OctoPunchEditor (OctoPunchProcessor&);
    ~OctoPunchEditor() override { setLookAndFeel (nullptr); }
    void resized() override { board.setTransform (juce::AffineTransform::scale ((float) getWidth() / Board::W)); board.setBounds (0, 0, Board::W, Board::H); }
    void paint (juce::Graphics& g) override { g.fillAll (look::panel); }
    std::unique_ptr<look::Look> laf;
    Board board;
private:
    juce::TooltipWindow tips { this, 700 };
};
