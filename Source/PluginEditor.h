#pragma once
#include "Stage.h"

struct Knob : juce::Component
{
    Knob (OctoPunchProcessor&, const juce::String& id, const juce::String& label, const juce::String& tip);
    void attach (const juce::String& id);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tint (juce::Colour);
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    float ghost = -1;       // where a MIDI controller has taken it, 0..1, when that isn't where the knob is
private:
    OctoPunchProcessor& proc; juce::String label;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

struct Picker : juce::Component
{
    Picker (OctoPunchProcessor&, const juce::String& id, const juce::String& label, const juce::String& tip);
    void resized() override { box.setBounds (0, 17, getWidth(), getHeight() - 17); }
    void paint (juce::Graphics&) override;
    void attach (const juce::String& id);
    juce::ComboBox box;
private:
    OctoPunchProcessor& proc; juce::String label; std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

// A combo box whose list is made when it is opened, with whatever is wanted in it.
struct MenuBox : juce::ComboBox
{
    std::function<juce::PopupMenu()> menu;
    void showPopup() override;
};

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

// Mute, solo, lock and reverse: a letter or a padlock that lights up.
struct Switch : juce::Button
{
    Switch (const juce::String& name, const juce::String& face_, juce::Colour lit_) : juce::Button (name), face (face_), lit (lit_) { setClickingTogglesState (true); }
    void attach (juce::RangedAudioParameter& p) { attachment.reset(); attachment = std::make_unique<juce::ButtonParameterAttachment> (p, *this); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String face; juce::Colour lit; std::unique_ptr<juce::ButtonParameterAttachment> attachment;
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
    int shown = 0;              // which variation
    std::function<void (bool alongside)> onBrowse;
private:
    static constexpr int kChips = 30;
    juce::Rectangle<int> picture() const { return getLocalBounds().withTrimmedBottom (kChips + 6); }
    juce::Rectangle<int> chip (int) const;          // 0..7 the variations, then "+"
    juce::Rectangle<int> bin() const { return juce::Rectangle<int> (24, 24).withPosition (picture().getRight() - 30, 6); }
    float xOf (float percent) const { return 8 + percent * 0.01f * (float) (picture().getWidth() - 16); }
    int handleAt (juce::Point<int>) const;          // 0 start, 1 end, -1 neither
    OctoPunchProcessor& proc; bool dropping = false; int holding = -1; juce::uint32 hitsWere = 0; float headWas = -2;
};

class Board : public juce::Component
{
public:
    static constexpr int W = 1120, H = 800, kCards = 452, kPanel = 552;
    explicit Board (OctoPunchProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); }
    void choose (int arm);
    void askToSave();
    void look_();               // everything that has to keep up with the processor
    Stage stage; Asker asker;
    juce::PopupMenu kitMenu(); juce::PopupMenu armMenu (int arm);
private:
    void frame(); juce::VBlankAttachment screen { this, [this] { frame(); } };
    void turnKit (int by);
    void browse (int arm, bool alongside); void browseFolder(); void browseKit(); void exportKit();
    void show (juce::PopupMenu, juce::Component&);
    OctoPunchProcessor& proc;
    juce::OwnedArray<Card> cards; juce::OwnedArray<Knob> armKnobs, macros; juce::OwnedArray<Picker> armPickers;
    Wave wave; NotePicker note, also;
    Switch reverse { "Reverse", "REVERSE", look::mustard }, limit { "Soft limit", "SOFT LIMIT", look::mustard };
    juce::TextButton load { "LOAD" }, roll { "ANOTHER" };
    Picker through, channel;
    MenuBox kit; juce::TextButton prev { "<" }, next { ">" }, save { "SAVE" }, folder { "FOLDER" }, shuffle { "SHUFFLE" }, undo { "UNDO" };
    int soundsSeen = -1, chosenSeen = -1; double last = 0, slow = 0, owed = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};

class OctoPunchEditor : public juce::AudioProcessorEditor
{
public:
    explicit OctoPunchEditor (OctoPunchProcessor&);
    ~OctoPunchEditor() override { setLookAndFeel (nullptr); }
    void resized() override { board.setTransform (juce::AffineTransform::scale ((float) getWidth() / Board::W)); board.setBounds (0, 0, Board::W, Board::H); }
    void paint (juce::Graphics& g) override { g.fillAll (look::panel); }
    look::Look laf;
    Board board;
private:
    juce::TooltipWindow tips { this, 700 };
};
