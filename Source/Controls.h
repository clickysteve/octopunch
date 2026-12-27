// Knobs, menus and switches, for both halves of the window.
#pragma once
#include "Look.h"
#include "PluginProcessor.h"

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

// Mute, solo, lock and reverse: a letter or a padlock that lights up.
struct Switch : juce::Button
{
    Switch (const juce::String& name, const juce::String& face_, juce::Colour lit_) : juce::Button (name), face (face_), lit (lit_) { setClickingTogglesState (true); }
    void attach (juce::RangedAudioParameter& p) { attachment.reset(); attachment = std::make_unique<juce::ButtonParameterAttachment> (p, *this); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String face; juce::Colour lit; std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

struct KnobSpec { const char *id, *label, *tip; };
const std::array<KnobSpec, 12>& armSpecs();             // what is done to one arm's sound
const std::array<KnobSpec, 5>& armChoices();
extern const char* const matchTip;
const std::array<KnobSpec, octo::kMacros>& macroSpecs();
juce::Array<juce::File> asFiles (const juce::StringArray&);
bool anySound (const juce::Array<juce::File>&);
