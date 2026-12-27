// The other half of the window: a fader for every drum, three effects to share, and what it is all played through.
#pragma once
#include "Controls.h"

// How loud something is, on the same scale as the fader beside it. The line is the loudest it has been lately; red means over the top.
struct Meter : juce::Component
{
    void show (float gain, const juce::NormalisableRange<double>& scale);       // called now and then
    void paint (juce::Graphics&) override;
    juce::Colour colour { look::mustard };
private:
    float now = 0, top = 0; int wait = 0, over = 0;
};

// A menu of Loop Saboteur's output stages, saying what each one does.
struct StageMenu : MenuBox
{
    StageMenu (OctoPunchProcessor&, const juce::String& id, const juce::String& tip);
    void show(); void attach (const juce::String& id);
private:
    OctoPunchProcessor& proc; juce::RangedAudioParameter* param;
};

struct Fader : juce::Slider
{
    Fader (OctoPunchProcessor&, const juce::String& id, juce::Colour);
    juce::NormalisableRange<double> scale;
private:
    juce::SliderParameterAttachment attachment;
};

struct Strip : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    Strip (OctoPunchProcessor&, int arm);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    void look_();
    std::function<void (int)> onChoose, onMenu;
private:
    OctoPunchProcessor& proc; const int arm; bool dropping = false, chosen = false; float glow = 0; juce::String db;
    Knob echo, cave, smash, pan; Fader fader; Meter meter; StageMenu through;
    Switch mute { "Mute", "M", look::red }, solo { "Solo", "S", look::mustard };
};

struct Mixer : juce::Component
{
    static constexpr int W = 1120, H = 348;
    explicit Mixer (OctoPunchProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void look_();
    juce::OwnedArray<Strip> strips;
private:
    static juce::Rectangle<int> plate (int effect) { return { 814, 8 + effect * 76, 70, 68 }; }
    OctoPunchProcessor& proc;
    Picker time; Knob repeats, echoLevel, caveSize, caveTone, caveLevel, pump, grit, smashLevel, amount;
    StageMenu through; Fader fader; Meter left, right; Switch limit { "Soft limit", "SOFT LIMIT", look::mustard };
    std::array<float, octo::kEffects> glow {}; juce::String db;
};
