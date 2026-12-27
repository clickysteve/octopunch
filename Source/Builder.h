// The kit builder: sounds on the left, from your folder or out of other kits, and the kit you're making on the right.
// It lies over the whole window and wears whatever skin that has. What it builds is the kit that is playing, so a
// sequencer can keep going meanwhile.
#pragma once
#include "Controls.h"

class Board;
class Builder : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::ListBoxModel
{
public:
    explicit Builder (Board&);
    ~Builder() override { sounds.setModel (nullptr); }
    void open(); void close();
    void look_();                       // everything that has to keep up with the processor
    void paint (juce::Graphics&) override; void resized() override; void lookAndFeelChanged() override; void visibilityChanged() override {}
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray&, int, int) override;

    // A sound that could go in: a file, or one from inside a kit.
    struct Found { juce::String name, note; octo::Kind kind = octo::kOther; juce::File file; octo::Sample::Ptr sample; };
    void browse (const juce::File& kit);                    // what's in a kit
    void browseFactory (int); void browseFolder();
    void add (int arm, int at = -1);                        // whatever is selected on the left
    int shownCount() const { return (int) shown.size(); } juce::String shownName (int i) const { return shown[(size_t) i].name; } void select (int row) { sounds.selectRow (row); }

    juce::TextEditor name, about, search;
private:
    // What is being dragged around in here.
    struct Load { enum { list, arm, spare } from = list; int a = 0, b = 0; };
    static juce::var pack (Load); static bool unpack (const juce::var&, Load&);

    struct Row : juce::Component, juce::DragAndDropTarget, juce::FileDragAndDropTarget, juce::SettableTooltipClient
    {
        Row (Builder&, int arm);
        void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        bool isInterestedInDragSource (const SourceDetails&) override { return true; }
        void itemDragMove (const SourceDetails& d) override { over (slotAt (d.localPosition)); } void itemDragExit (const SourceDetails&) override { over (-1); } void itemDropped (const SourceDetails&) override;
        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void fileDragMove (const juce::StringArray&, int x, int y) override { over (slotAt ({ x, y })); } void fileDragExit (const juce::StringArray&) override { over (-1); } void filesDropped (const juce::StringArray&, int, int) override;
        void over (int slot) { if (slot != aim) { aim = slot; repaint(); } }
        juce::Rectangle<int> tile (int) const; juce::Rectangle<int> cross (int i) const { return tile (i).removeFromTop (17).removeFromRight (17); } juce::Rectangle<int> picks() const { return { 8, getHeight() - 20, 96, 16 }; }
        int slotAt (juce::Point<int>) const;        // 0..7, or -1 for none
        Builder& b; const int arm; int aim = -1; bool dragging = false; juce::uint32 hits = 0; int lit = 0;
    };
    struct Aside : juce::Component, juce::DragAndDropTarget, juce::SettableTooltipClient
    {
        explicit Aside (Builder& x) : b (x) { setTitle ("Spare sounds"); }
        void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override { dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;
        bool isInterestedInDragSource (const SourceDetails& d) override { Load l; return unpack (d.description, l) && l.from == Load::arm; }
        void itemDragEnter (const SourceDetails&) override { aim = true; repaint(); } void itemDragExit (const SourceDetails&) override { aim = false; repaint(); } void itemDropped (const SourceDetails&) override;
        struct Tile { int spare, sound; juce::Rectangle<int> r; }; std::vector<Tile> tiles() const; const Tile* at (juce::Point<int>, std::vector<Tile>&) const;
        Builder& b; bool aim = false, dragging = false; int scroll = 0;
    };

    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int, juce::Graphics&, int w, int h, bool on) override;
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override; void returnKeyPressed (int) override; void listBoxItemClicked (int, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override;
    juce::var getDragSourceDescription (const juce::SparseSet<int>&) override { return pack ({}); }
    juce::String getNameForRow (int i) override { return juce::isPositiveAndBelow (i, (int) shown.size()) ? shown[(size_t) i].name : juce::String(); }

    void hear (const Found&); void filter(); void place (const std::vector<Found>&, int arm, int at); void drop (const Load&, int arm, int at);
    void fromKit (const octo::Kit&); void save (bool toShare); juce::PopupMenu places();
    Board& board; OctoPunchProcessor& proc;
    enum { folder, kit } source = folder; juce::String sourceName; int asked = 0, crateSize = -1; bool crateBusy = false; juce::String cratePath;
    std::vector<Found> all, shown; int heard = -1;
    MenuBox from; juce::ListBox sounds { "Sounds" }; juce::OwnedArray<Row> rows; Aside aside { *this };
    juce::TextButton fits { "FITS KICK" }, put { "ADD" }, chop { "CHOP" }, fresh { "NEW" }, import { "IMPORT" }, keep { "SAVE" }, share { "EXPORT" }, undo { "UNDO" }, done { "DONE" };
    juce::String nameWas; juce::String aboutWas; int soundsSeen = -1, chosenSeen = -1, newsSeen = 0; juce::uint32 newsAt = 0; juce::String news;
};
