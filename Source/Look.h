// Colours, lettering and controls. Flat inks and thick outlines, like the rest of Slop Factory: this one is a gig poster from the sea bed.
#pragma once
#include <JuceHeader.h>
#include "Arms.h"

namespace look
{
using C = juce::Colour;
const C ink { 0xff14202e }, cream { 0xfffdf0d5 }, sea { 0xff14606a }, seaLight { 0xff1b727b }, seaDeep { 0xff0f4c58 }, floorA { 0xffe9b44c }, floorB { 0xffd99a35 },
        coral { 0xfff2603f }, coralDark { 0xffcf4330 }, coralLight { 0xffff8a63 }, sucker { 0xffffd3b8 }, mustard { 0xfff4b63f }, panel { 0xff1d2f45 }, panelLight { 0xff2a4260 }, chrome { 0xffc3ccd2 }, brass { 0xffeebb45 }, red { 0xffe5402f };

inline juce::Font font (float size, bool bold = false)
{
   #if JUCE_MAC
    const juce::String face = "Futura";
   #else
    const juce::String face = juce::Font::getDefaultSansSerifFontName();
   #endif
    return juce::Font (juce::FontOptions (face, size, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::PathStrokeType pen (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); }
inline juce::Rectangle<float> disc (juce::Point<float> c, float r) { return juce::Rectangle<float> (2 * r, 2 * r).withCentre (c); }

// Letters drawn as one line each, so they can be made of tentacle. Units: 1 high, about 0.7 wide.
inline juce::Path letter (char c)
{
    juce::Path p;
    const auto arc = [&] (float x, float y, float rx, float ry, float a, float b, bool start)
    { p.addCentredArc (x, y, rx, ry, 0, a * juce::MathConstants<float>::pi, b * juce::MathConstants<float>::pi, start); };
    switch (c)
    {
        case 'O': p.addEllipse (0, 0, 0.84f, 1); break;
        case 'C': arc (0.42f, 0.5f, 0.42f, 0.5f, 0.28f, -1.28f, true); break;
        case 'T': p.startNewSubPath (0, 0); p.lineTo (0.7f, 0); p.startNewSubPath (0.35f, 0); p.lineTo (0.35f, 1); break;
        case 'P': p.startNewSubPath (0, 1); p.lineTo (0, 0); p.lineTo (0.3f, 0); arc (0.3f, 0.29f, 0.32f, 0.29f, 0, 1, false); p.lineTo (0, 0.58f); break;
        case 'U': p.startNewSubPath (0, 0); p.lineTo (0, 0.62f); arc (0.34f, 0.62f, 0.34f, 0.38f, -0.5f, -1.5f, false); p.lineTo (0.68f, 0); break;
        case 'N': p.startNewSubPath (0, 1); p.lineTo (0, 0); p.lineTo (0.66f, 1); p.lineTo (0.66f, 0); break;
        case 'H': p.startNewSubPath (0, 0); p.lineTo (0, 1); p.startNewSubPath (0.64f, 0); p.lineTo (0.64f, 1); p.startNewSubPath (0, 0.5f); p.lineTo (0.64f, 0.5f); break;
        default: break;
    }
    return p;
}

// The letters are cut from the same animal. `jolt` is how hard each one has just been hit, 0..1.
inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> area, const std::array<float, 9>& jolt)
{
    const juce::String text = "OCTO PUNCH";
    const float size = area.getHeight();
    juce::Path all;
    float x = area.getX(); size_t n = 0;
    for (int i = 0; i < text.length(); ++i)
    {
        if (text[i] == ' ') { x += size * 0.40f; continue; }
        const auto l = letter ((char) text[i]).createPathWithRoundedCorners (0.16f);
        const float w = l.getBounds().getRight(), j = jolt[n++];
        const float lean = 0.05f * std::sin ((float) i * 2.3f) + 0.16f * j * ((i & 1) != 0 ? 1.0f : -1.0f);
        all.addPath (l, juce::AffineTransform::rotation (lean, w * 0.5f, 0.5f).translated (0, 0.05f * std::cos ((float) i * 1.7f) - 0.14f * j).scaled (size).translated (x, area.getY()));
        x += (w + 0.37f) * size;
    }
    g.setColour (ink);        g.strokePath (all, pen (size * 0.37f), juce::AffineTransform::translation (size * 0.03f, size * 0.07f));
    g.setColour (coral);      g.strokePath (all, pen (size * 0.25f));
    g.setColour (coralLight); g.strokePath (all, pen (size * 0.05f), juce::AffineTransform::translation (-size * 0.055f, -size * 0.055f));
    // a row of suckers
    const float gap = size * 0.155f; float since = 0; juce::Point<float> last; juce::Path cups, dents;      // all at once: one at a time takes ten times as long
    for (juce::PathFlatteningIterator it (all, {}, 0.3f); it.next();)
    {
        const juce::Line<float> s (it.x1, it.y1, it.x2, it.y2);
        if (s.getStart() != last) since = gap * 0.5f;       // a new stroke
        last = s.getEnd();
        const float len = s.getLength();
        for (float at = gap - since; at <= len; at += gap)
        {
            const auto c = s.getPointAlongLine (at).translated (size * 0.03f, size * 0.03f);
            cups.addEllipse (disc (c, size * 0.042f)); dents.addEllipse (disc (c, size * 0.017f));
        }
        since = std::fmod (since + len, gap);
    }
    g.setColour (sucker); g.fillPath (cups); g.setColour (coralDark); g.fillPath (dents);
}

// What a skin may change about the controls that every skin shares. As they stand, these are Under the Sea's.
struct Paint
{
    C label = mustard, value = cream, face = cream, faceOver = juce::Colours::white, faceOn = mustard, words = ink, edge = ink, alarm = red,
      well = ink, wellLit = panelLight, wellWords = cream, handle = mustard, chip = cream, chipOn = mustard, chipMore = panelLight, chipMoreWords = cream;
    float round = 4, line = 1.5f;
};

class Look : public juce::LookAndFeel_V4
{
public:
    explicit Look (Paint p = {}) : paint (p)
    {
        setColour (juce::ComboBox::backgroundColourId, p.face);
        setColour (juce::ComboBox::textColourId, p.words);
        setColour (juce::PopupMenu::backgroundColourId, p.face);
        setColour (juce::PopupMenu::textColourId, p.words);
        setColour (juce::PopupMenu::headerTextColourId, p.alarm);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, p.alarm);
        setColour (juce::PopupMenu::highlightedTextColourId, p.alarm.getPerceivedBrightness() > 0.62f ? p.words : juce::Colours::white);
        setColour (juce::Slider::textBoxTextColourId, cream);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, red);
        setColour (juce::TextEditor::backgroundColourId, ink);
        setColour (juce::TextEditor::textColourId, cream);
        setColour (juce::TextEditor::focusedOutlineColourId, mustard);
        setColour (juce::CaretComponent::caretColourId, mustard);
    }
    const Paint paint;
    virtual juce::Font words (float size, bool bold) const { return font (size, bold); }
    virtual float menuSize() const { return 15; }
    virtual float small() const { return 13; }                 // the size of the words above a control
    virtual float toggleSize() const { return 14; }
    virtual C toggleColour (C usual) const { return usual; }
    virtual C arm (int i) const { return octo::armColour (i); }
    virtual void drawToggle (juce::Graphics& g, juce::Button& b, const juce::String& face, C lit, bool over)      // mute, solo, lock and reverse
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1); const bool on = b.getToggleState();
        g.setColour (on ? lit : over ? paint.faceOver : paint.face); g.fillRoundedRectangle (r, paint.round);
        g.setColour (paint.edge); g.drawRoundedRectangle (r, paint.round, b.hasKeyboardFocus (true) ? paint.line + 1 : paint.line);
        const auto inkOn = on && lit.getPerceivedBrightness() < 0.55f ? juce::Colours::white : paint.words;
        if (face == "lock")
        {
            const auto c = r.getCentre(); juce::Path hoop; const float lift = on ? 0 : -2.5f; g.setColour (inkOn);
            hoop.startNewSubPath (c.x - 3.6f, c.y + 1); hoop.lineTo (c.x - 3.6f, c.y - 3 + lift); hoop.addCentredArc (c.x, c.y - 3 + lift, 3.6f, 4, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi); if (on) hoop.lineTo (c.x + 3.6f, c.y + 1);
            g.strokePath (hoop, pen (2)); g.fillRoundedRectangle (c.x - 6, c.y - 0.5f, 12, 8.5f, 2);
            return;
        }
        g.setColour (inkOn); g.setFont (words (b.getHeight() > 24 ? toggleSize() : 15.0f, true)); g.drawFittedText (face, b.getLocalBounds().reduced (2, 0), juce::Justification::centred, 1, 0.8f);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return words (menuSize(), false); }
    juce::Font getPopupMenuFont() override { return words (menuSize() + 1, false); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getProperties().contains ("own") ? l.getFont() : words (14, false); }      // a skin's own numbers choose their own size

    // A sucker. It squashes when you get hold of it.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float from, float to, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2);
        const auto c = area.getCentre();
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f, angle = from + pos * (to - from);
        const bool on = s.isMouseOverOrDragging() || s.hasKeyboardFocus (true), held = s.isMouseButtonDown();
        const auto tint = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("tint", (juce::int64) mustard.getARGB()));

        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, from, to, true);
        const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 && ! s.getProperties().contains ("fromLeft") ? from + (float) s.valueToProportionOfLength (0) * (to - from) : from;
        value.addCentredArc (c.x, c.y, r - 2, r - 2, 0, zero, angle, true);
        g.setColour (ink); g.strokePath (track, juce::PathStrokeType (4.5f));
        g.setColour (tint); g.strokePath (value, juce::PathStrokeType (4.5f));

        const float body = r - 6, cup = body * (held ? 0.70f : 0.60f), dent = body * (held ? 0.46f : 0.34f);
        g.setColour (ink);        g.fillEllipse (disc (c, body + 1.5f));
        g.setColour (on ? coralLight : coral); g.fillEllipse (disc (c, body));
        g.setColour (ink.withAlpha (0.35f)); g.fillEllipse (disc (c.translated (0, body * 0.06f), cup + 1));
        g.setColour (sucker);     g.fillEllipse (disc (c, cup));
        g.setColour (coralDark);  g.fillEllipse (disc (c, dent));
        g.setColour (ink.withAlpha (0.45f)); g.fillEllipse (disc (c.translated (0, -dent * 0.18f), dent * 0.72f));
        g.setColour (ink);
        g.drawLine ({ c.getPointOnCircumference (body * 0.50f, angle), c.getPointOnCircumference (body * 1.0f, angle) }, 5.5f);
        g.setColour (cream);
        g.drawLine ({ c.getPointOnCircumference (body * 0.54f, angle), c.getPointOnCircumference (body * 0.97f, angle) }, 3.0f);
    }

    // Faders: a slot with a mark at 0 dB, and a sucker to hold on to.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float lo, float hi, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, lo, hi, style, s); return; }
        const float cx = (float) x + (float) w * 0.5f, top = (float) y, bottom = (float) (y + h), zero = bottom - (float) s.valueToProportionOfLength (0) * (float) h;
        g.setColour (ink); g.drawLine (cx, top, cx, bottom, 9);
        g.setColour (cream); g.fillRect (cx - 14, zero - 1, 6.0f, 2.0f); g.fillRect (cx + 8, zero - 1, 6.0f, 2.0f);
        g.setColour (s.findColour (juce::Slider::trackColourId)); g.drawLine (cx, pos, cx, bottom, 5);
        if (const float ghost = s.getProperties().getWithDefault ("ghost", -1.0f); ghost >= 0) { g.setColour (cream); g.fillEllipse (disc ({ cx, bottom - ghost * (float) h }, 4)); }
        const bool on = s.isMouseOverOrDragging() || s.hasKeyboardFocus (true);
        const juce::Rectangle<float> cap (cx - 13, pos - 8, 26, 16);
        g.setColour (ink); g.fillRoundedRectangle (cap.expanded (1.5f), 7); g.setColour (on ? coralLight : coral); g.fillRoundedRectangle (cap, 6);
        g.setColour (sucker); g.fillEllipse (cap.reduced (6, 3)); g.setColour (ink); g.fillRect (cap.getX() + 2, pos - 1, cap.getWidth() - 4, 2.0f);
    }
    int getSliderThumbRadius (juce::Slider& s) override { return s.getSliderStyle() == juce::Slider::LinearVertical ? 9 : LookAndFeel_V4::getSliderThumbRadius (s); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (1);
        g.setColour (b.isMouseOver (true) || b.hasKeyboardFocus (true) ? paint.faceOver : paint.face); g.fillRoundedRectangle (r, paint.round);
        g.setColour (paint.edge); g.drawRoundedRectangle (r, paint.round, paint.line);
        juce::Path t; const float cx = (float) w - 11, cy = (float) h * 0.5f;
        t.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 4);
        g.setColour (paint.alarm); g.fillPath (t);
    }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (3, 1, b.getWidth() - 20, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); l.setMinimumHorizontalScale (0.8f); }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1);
        g.setColour (! b.isEnabled() ? paint.face.withAlpha (0.35f) : down || b.getToggleState() ? paint.faceOn : over ? paint.faceOver : paint.face); g.fillRoundedRectangle (r, paint.round);
        g.setColour (paint.edge); g.drawRoundedRectangle (r, paint.round, b.hasKeyboardFocus (true) ? paint.line + 1 : paint.line);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour (paint.words.withAlpha (b.isEnabled() ? 1.0f : 0.5f)); g.setFont (words (15, true));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 2, 0.85f);
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> at, juce::Rectangle<int> parent) override
    {
        const auto l = tip (text);
        const int w = (int) l.getWidth() + 20, h = (int) l.getHeight() + 14;
        return juce::Rectangle<int> (at.x > parent.getCentreX() ? at.x - w - 12 : at.x + 20, at.y > parent.getCentreY() ? at.y - h - 8 : at.y + 16, w, h).constrainedWithin (parent);
    }
    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        g.fillAll (paint.face); g.setColour (paint.edge); g.drawRect (0, 0, w, h, 2);
        tip (text).draw (g, juce::Rectangle<int> (w, h).toFloat().reduced (9, 7));
    }
private:
    juce::TextLayout tip (const juce::String& text) const
    {
        juce::AttributedString s; s.setWordWrap (juce::AttributedString::byWord); s.append (text, words (15, false), paint.words);
        juce::TextLayout l; l.createLayout (s, 290); return l;
    }
};

// What a component is wearing, wherever it is.
inline const Look* wornBy (const juce::Component& c) { return dynamic_cast<const Look*> (&c.getLookAndFeel()); }
inline const Paint& paintOf (const juce::Component& c) { static const Paint sea; const auto* l = wornBy (c); return l != nullptr ? l->paint : sea; }
inline juce::Font wordsOf (const juce::Component& c, float size, bool bold = false) { const auto* l = wornBy (c); return l != nullptr ? l->words (size, bold) : font (size, bold); }
inline C armOf (const juce::Component& c, int arm) { const auto* l = wornBy (c); return l != nullptr ? l->arm (arm) : octo::armColour (arm); }
} // namespace look
