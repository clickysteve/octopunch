// Fight night: the drummer is a boxer, the drums are ringside, and every hit is a punch.
#pragma once
#include "Skin.h"

struct FightLook : look::Look
{
    FightLook();
    juce::Font words (float size, bool bold) const override;
    static juce::Font title (float size);
    float small() const override { return 16; } float menuSize() const override { return 18; } float toggleSize() const override { return 18; }
    juce::Colour arm (int) const override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};

struct Sprite { juce::Image im; juce::Rectangle<float> box; float scale = 1; void draw (juce::Graphics&, juce::AffineTransform = {}, float alpha = 1) const; };

class Ring : public Scene
{
public:
    static constexpr int W = 1120, H = 492, kTop = 100;
    enum Mode { fight, sound, mixer };
    explicit Ring (Board&);
    ~Ring() override { stopPainting(); }
    void setMode (Mode m) { mode = m; }
    int drumAt (juce::Point<float>) const override; float middle (int, juce::Point<float>) const override;
    static float drumX (int i) { return 78.0f + (float) i * 138; }                                       // the eight barrels
    static int channelX (int i) { return i == octo::kRideDrum ? 10 : i == octo::kCrashDrum ? 1000 : 120 + i * 110; }      // on the mixer, the cymbals are at the ends, as they hang
    static void poster (juce::Graphics&);         // flexing, for the bill
private:
    struct Fist { Spring lift, whip, reach; float hold = 0; int toward = octo::kRideDrum; };        // reach: from its own drum, 0, up to a cymbal, 1
    struct Spark { juce::Point<float> at, v; float age = 1, life = 1, size = 0, turn = 0; int kind = 0; };       // 0 a chip of light, 1 a drop of sweat
    struct Flash { juce::Point<float> at; float age = 1; };
    void strike (int, float) override; void move (float) override; void draw (juce::Graphics&) override;
    void words();                                 // the lettering on the drums, as shapes: made here, on the message thread, for the painter to fill in
    void sprites (float scale); void arena (juce::Graphics&); void drums (juce::Graphics&); void cymbals (juce::Graphics&); void bursts (juce::Graphics&); void crab (juce::Graphics&);
    void limb (juce::Graphics&, int arm, bool gloveOnly); juce::Point<float> glove (int arm, float& size, float& turn, float& flat) const;
    float gloveX (int arm) const { return drawnMode == mixer ? (float) channelX (arm) + 55 : drumX (arm); }
    static juce::Point<float> hung (int drum, int mode, float* size = nullptr); juce::Point<float> spot (int drum, int mode) const;       // where a cymbal is; where any drum is
    juce::AffineTransform body() const;
    std::array<Fist, octo::kArms> fists; std::array<Spring, octo::kDrums> dips; std::array<float, octo::kDrums> spins {}; octo::Reach arms; std::array<Spark, 90> sparks; size_t nextSpark = 0; std::array<Flash, 14> flashes; size_t nextFlash = 0;
    Spring duck, sideways, roll, squash, jump, gazeX, gazeY, crabby; float lookX = 0, lookY = 6, shake = 0, wince = 0, spin = 0, flashOwed = 0; double shakeSeed = 0;
    std::atomic<int> mode { fight }; int drawnMode = fight, chosen = 0;
    std::array<int, octo::kDrums> notes {}; std::array<juce::Path, octo::kDrums> names, noteNames; int lettering = 0, lettered = -1;
    float spriteScale = 0; std::array<Sprite, 4> calm; Sprite crowdRed, matHot, head, gloveDown, gloveUp, chosenDrum, screen; std::array<Sprite, octo::kDrums> barrels;
};

struct Channel : juce::Component, juce::FileDragAndDropTarget, juce::SettableTooltipClient
{
    Channel (SkinView&, int arm);
    void paint (juce::Graphics&) override; void look_(); void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); } void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
private:
    SkinView& view; const int arm; juce::OwnedArray<Ctl> ctls; StageMenu through; Switch mute { "Mute", "MUTE", look::red }, solo { "Solo", "SOLO", look::mustard }; bool chosen = false, dropping = false;
};

// Tonight's card: every kit there is, and who's fighting.
struct Bill : juce::Component
{
    explicit Bill (SkinView&);
    void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override; void resized() override; void look_();
    struct Poster : juce::Component { Poster() { setBufferedToImage (true); setInterceptsMouseClicks (false, false); setOpaque (true); } void paint (juce::Graphics&) override; } poster;
    struct Row : juce::Button { Row (const juce::String& n, const juce::String& w) : juce::Button (n), what (w) {} void paintButton (juce::Graphics&, bool, bool) override; juce::String what; bool on = false; };
    SkinView& view; juce::OwnedArray<Row> rows; juce::Component list; juce::Viewport port; juce::TextButton open { "OPEN A KIT" }, empty { "EMPTY KIT" }, back { "BACK TO THE RING" }; juce::String now; int sounds = -1, saved = -1;
};

class Fight : public SkinView
{
public:
    enum { ringPage, soundPage, mixerPage, effectsPage, kitPage, billPage };
    explicit Fight (Board&);
    void look_() override; Scene& scene() override { return ring; } int opening() const override { return proc.mixing ? mixerPage : ringPage; }
    void drawBar (juce::Graphics&, juce::Rectangle<float>, const Ctl&) override;
    void paint (juce::Graphics&) override;
private:
    void layOut() override; void chosenChanged() override;
    void health (juce::Graphics&, bool right);
    struct Press : juce::Button { Press() : juce::Button ("Work on this sound") {} void paintButton (juce::Graphics&, bool, bool) override {} } press;
    Ring ring; juce::OwnedArray<Channel> channels; Bill bill; std::array<float, 2> loud {}, bruise {}; std::array<int, 2> wait {}; juce::String news; juce::TextButton name;       // the kit, which opens the bill
};
