// A picture that is drawn on a thread of its own, one frame ahead, because it takes longer than a host should have to wait.
// While it is being drawn nothing else touches what it reads: things only move when it has finished.
#pragma once
#include <JuceHeader.h>

struct Spring
{
    float x = 0, v = 0;
    void step (float to, float stiff, float damp, float dt) { v += (stiff * stiff * (to - x) - 2 * damp * stiff * v) * dt; x += v * dt; }
};

class Painted : public juce::Component, private juce::Thread
{
public:
    Painted (int w, int h) : juce::Thread ("Octo Punch painter"), wide (w), high (h) { setOpaque (true); }
    ~Painted() override { stopPainting(); }
    bool advance (double seconds)       // tick, and have the next frame drawn. False if the last one isn't finished: keep the time and come back
    {
        if (drawing.load()) return false;
        std::swap (front, back); tick (seconds);
        if (! isThreadRunning()) startThread (juce::Thread::Priority::normal);
        drawing = true; go.signal(); return true;
    }
    float finestScale() const { return finest; }
    virtual void tick (double seconds) = 0;         // moves everything along, and asks for a repaint
    virtual bool anythingNew() const = 0;           // hit since the last tick
    virtual bool asleep() const = 0;
    virtual float energy() const = 0;
    void paint (juce::Graphics& g) override
    {
        wanted = juce::jlimit (0.5f, finest, g.getInternalContext().getPhysicalPixelScaleFactor()); g.setOpacity (1);
        if (front.isValid()) g.drawImageTransformed (front, juce::AffineTransform::scale ((float) wide / (float) front.getWidth(), (float) high / (float) front.getHeight()));
        else if (! drawing.load()) { juce::Graphics::ScopedSaveState s (g); draw (g); }
        else g.fillAll (blank);
        drawWords (g);
    }
protected:
    virtual void draw (juce::Graphics&) = 0;        // on the painter's thread: no words in here
    virtual void drawWords (juce::Graphics&) {}
    void stopPainting() { signalThreadShouldExit(); go.signal(); stopThread (4000); }      // first thing in every destructor
    std::atomic<float> wanted { 2 }; juce::Colour blank;
    float finest = 4;       // pixels to a point, at most: a busy picture is better a little soft than late
private:
    void run() override
    {
        while (! threadShouldExit())
        {
            go.wait (-1); if (threadShouldExit() || ! drawing.load()) continue;
            const float s = wanted.load(); const int w = juce::roundToInt ((float) wide * s), h = juce::roundToInt ((float) high * s);
            if (back.getWidth() != w || back.getHeight() != h) back = juce::Image (juce::Image::ARGB, w, h, false);
            { juce::Graphics g (back); g.addTransform (juce::AffineTransform::scale (s)); draw (g); }
            drawing = false;
        }
    }
    const int wide, high; juce::Image front, back; std::atomic<bool> drawing { false }; juce::WaitableEvent go;
};
