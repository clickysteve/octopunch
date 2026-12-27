// The print sheet: two inks on white paper, and every drum in a row of its own.
#pragma once
#include "Skin.h"

struct Inks
{
    juce::Colour ink, skin, second, row, halo, shade, master, alarm, press;
    std::array<juce::Colour, octo::kDrums> arms; bool eight = false;       // a colour per drum, or all of them the drummer's own
    juce::Colour arm (int i) const { return eight ? arms[(size_t) i] : skin; }
    juce::Colour drum (int i) const { return eight ? arms[(size_t) i] : ink; }
};
const Inks& sheetInks (int skin);

struct SheetLook : look::Look
{
    explicit SheetLook (const Inks&);
    juce::Font words (float size, bool bold) const override;
    static juce::Font title (float size);
    float small() const override { return 16; } float menuSize() const override { return 16; } float toggleSize() const override { return 16; }
    juce::Colour arm (int i) const override { return inks.eight ? inks.arms[(size_t) i] : inks.second; }
    juce::Colour toggleColour (juce::Colour usual) const override { return usual == look::red ? inks.alarm : inks.press; }
    const Inks& inks;
};

class SheetScene : public Scene
{
public:
    static constexpr int W = 398, H = 560, kTop = 104, kRow = 55, kTable = 112;
    SheetScene (Board&, const Inks&);
    ~SheetScene() override { stopPainting(); }
    int drumAt (juce::Point<float>) const override; float middle (int, juce::Point<float>) const override;
private:
    void strike (int, float) override; void move (float) override; void draw (juce::Graphics&) override; void drawWords (juce::Graphics&) override;
    const Inks& inks; std::array<Spring, octo::kDrums> dip; std::array<Spring, octo::kArms> sway, reach; octo::Reach arms; /* reach: the height each arm is at */ Spring nod, lean, gazeY; float lookAt = 0; int chosen = 0;
    juce::Path head, dots;
};

struct SheetRow : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    SheetRow (SkinView&, const Inks&, int arm);
    void paint (juce::Graphics&) override; void look_(); void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); } void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
private:
    SkinView& view; const Inks& inks; const int arm; juce::OwnedArray<Ctl> ctls; Switch mute { "Mute", "M", look::red }, solo { "Solo", "S", look::mustard };
    bool chosen = false, dropping = false; juce::String sound; int seen = -1;
};

class Sheet : public SkinView
{
public:
    enum { table, sound, effectsPage };
    Sheet (Board&, const Inks&);
    void look_() override; Scene& scene() override { return drummer; }
    void drawBar (juce::Graphics&, juce::Rectangle<float>, const Ctl&) override;
    void paint (juce::Graphics&) override;
private:
    void layOut() override; void chosenChanged() override;
    const Inks& inks; SheetScene drummer; juce::OwnedArray<SheetRow> rows; float left = 0, right = 0; juce::String news;
};
