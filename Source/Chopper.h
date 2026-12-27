// Chopping a break: the whole of it, with a line at every cut and a colour for the drum each slice is going to. It lies over
// the window as the kit builder does, and changes nothing in the kit until CHOP is pressed.
#pragma once
#include "Controls.h"
#include "Chop.h"

class Board;
class Chopper : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget
{
public:
    explicit Chopper (Board&);
    void open (const juce::File&); void open (octo::Sample::Ptr); void open();      // the last: what was here before
    void close(); void look_();
    bool any() const { return sample != nullptr; } juce::String title() const;
    void paint (juce::Graphics&) override; void resized() override; bool keyPressed (const juce::KeyPress&) override; void lookAndFeelChanged() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; } void filesDropped (const juce::StringArray&, int, int) override;

    // What the controls do.
    void byHits (float eagerness); void byPieces (int); void setBars (int);
    int addCut (int at); void moveCut (int slice, int at); void removeCut (int slice);        // slice: the one that starts there
    void choose (int slice, bool hear); void give (int slice, int drum); void chopIt();
    juce::MidiFile rhythm() const; const std::vector<octo::Slice>& slices() const { return pieces; } int barsNow() const { return bars; } int chosenNow() const { return chosen; }
private:
    struct Picture : juce::Component, juce::SettableTooltipClient
    {
        explicit Picture (Chopper& c) : o (c) { setTitle ("The break"); }
        void paint (juce::Graphics&) override; void resized() override { measure(); }
        void mouseMove (const juce::MouseEvent&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override { holding = -1; }
        void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; void mouseMagnify (const juce::MouseEvent&, float) override;
        void show (double a, double b); void measure();
        float xOf (double at) const { return (float) ((at - from) / (to - from) * getWidth()); } double sampleAt (float x) const { return from + (to - from) * x / juce::jmax (1, getWidth()); }
        int cutAt (float x) const, sliceAt (float x) const;
        Chopper& o; double from = 0, to = 1; std::vector<juce::Range<float>> columns; int holding = -1; float headWas = -1;
    };
    struct Rhythm : juce::TextButton        // a click saves it, a drag takes it straight to the DAW
    {
        explicit Rhythm (Chopper& c) : juce::TextButton ("MIDI"), o (c) {} Chopper& o; bool gone = false;
        void mouseDown (const juce::MouseEvent& e) override { gone = false; juce::TextButton::mouseDown (e); } void mouseDrag (const juce::MouseEvent&) override; void clicked() override;
    };
    struct Seat : juce::Button { Seat (Chopper& c, int d) : juce::Button (d >= 0 ? octo::arms()[(size_t) d].name : d == octo::kSpareSlice ? "SPARE" : "LEAVE OUT"), o (c), drum (d) {} void paintButton (juce::Graphics&, bool, bool) override; Chopper& o; const int drum; };
    void waitFor (const juce::String&); void got (std::shared_ptr<octo::Break>, const juce::String& why, int ticket); void cutAgain(); void sorted(); bool write (const juce::File&) const; void hearAll();
    Board& board; OctoPunchProcessor& proc;
    octo::Sample::Ptr sample; std::vector<octo::Hit> hits; std::vector<int> cuts; std::vector<octo::Slice> pieces; octo::chop::Deal dealt;
    std::map<int, int> said;            // where a slice starts, and the drum that somebody chose for it
    bool evenly = false, whole = false; int number = 16, bars = 1, chosen = 0, ticket = 0; juce::String waiting;
    Picture picture { *this }; juce::OwnedArray<Seat> seats; juce::Slider eager { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox }; MenuBox count, length; Rhythm midi { *this };
    juce::TextButton atHits { "AT THE HITS" }, inPieces { "EVENLY" }, play { "PLAY" }, go { "CHOP" }, cancel { "CLOSE" }, less { "JOIN" };
};
