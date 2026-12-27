// The drummer. Everything here runs on the message thread and only looks at what the engine leaves out for it.
#pragma once
#include "PluginProcessor.h"
#include "Look.h"
#include "Painted.h"

class Stage : public Painted, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    static constexpr int W = 1120, H = 452;
    explicit Stage (OctoPunchProcessor&);
    ~Stage() override;
    void tick (double seconds) override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { over = -1; }
    juce::String getTooltip() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int x, int y) override { fileDragMove ({}, x, y); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { dragging = true; dropOn = drumAt ({ (float) x, (float) y }); }
    void fileDragExit (const juce::StringArray&) override { dragging = false; dropOn = -1; }
    void filesDropped (const juce::StringArray&, int x, int y) override;

    std::function<void (int)> onChoose;
    void soundsChanged();               // which drums have anything on them
    double time() const { return now; }
    float energy() const override { return heat; }
    bool anythingNew() const override;
    bool asleep() const override { return drowsy > 0.95f; }
    static constexpr int kHead = 100;
    int drumAt (juce::Point<float>) const;      // -1 for nobody's, kHead for the drummer's own

private:
    static bool cymbal (int drum) { return drum == 2 || drum == 3 || drum >= octo::kArms; }
    struct Limb
    {
        juce::uint32 seen = 0;
        Spring lift, wobble, sagX, sagY;         // lift: 0 on the drum, 1 up. wobble: the drum's own shaking. sag: the arm trailing behind its hand
        juce::Point<float> hand, bead, lag, lagV;
        float hold = 0, power = 0, flash = 0;    // flash: 1 at a hit, falling
        double lastHit = -100, gap = 0, gapBefore = 0;
        bool empty = false, muted = false; float asleep = 0;
        Spring go; int toward = octo::kRideDrum; double struck = -100;       // the arm's: how far it is on its way from its own drum to a cymbal, and when it last hit anything
    };
    struct Bubble { juce::Point<float> at, v; float r = 0, age = 0, life = 0; juce::Colour c; };
    struct Ring { juce::Point<float> at; float age = 1, power = 0; juce::Colour c; bool big = false; };

    void strike (int arm, float velocity);
    void bubbles (juce::Point<float>, juce::Colour, int count, float power);
    void draw (juce::Graphics&) override; void drawWords (juce::Graphics&) override;
    void place (int arm, float dt);      // works out where the hand and what it is holding are
    void paintSet (juce::Graphics&);                              // whatever never moves
    void paintLights (juce::Graphics&); void paintCrab (juce::Graphics&); void paintBody (juce::Graphics&); void paintFace (juce::Graphics&);
    void paintDrum (juce::Graphics&, int arm); void paintArm (juce::Graphics&, int arm); void paintHeld (juce::Graphics&, int arm);
    juce::Point<float> shoulder (int arm) const;
    juce::AffineTransform bodyMove() const;

    OctoPunchProcessor& proc;
    std::array<Limb, octo::kDrums> limbs;        // the first eight are arms as well as drums
    octo::Reach arms;
    std::array<Bubble, 70> froth; size_t nextBubble = 0;
    std::array<Ring, 16> rings; size_t nextRing = 0;
    juce::Random dice { 8 };
    double now = 0, blinkAt = 2, hitLast = -100;
    float heat = 0, frenzy = 0, drowsy = 0, rays = 0, thump = 0, lids = 0, shadesDown = 0, pant = 0;
    Spring bob, tilt, gazeX, gazeY, crab;
    juce::Point<float> gaze; std::atomic<int> over { -1 }, dropOn { -1 }; std::atomic<bool> dragging { false };
    juce::Image set; float setScale = 0;
    int newsSeen = 0; double newsAt = -100; juce::String news; int strayShown = octo::kNoNote;
    juce::Image kit; juce::SpinLock wordsLock;
};
