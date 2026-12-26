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

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::ComboBox::backgroundColourId, cream);
        setColour (juce::ComboBox::textColourId, ink);
        setColour (juce::PopupMenu::backgroundColourId, cream);
        setColour (juce::PopupMenu::textColourId, ink);
        setColour (juce::PopupMenu::headerTextColourId, red);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, red);
        setColour (juce::PopupMenu::highlightedTextColourId, cream);
        setColour (juce::Slider::textBoxTextColourId, cream);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, red);
        setColour (juce::TextEditor::backgroundColourId, ink);
        setColour (juce::TextEditor::textColourId, cream);
        setColour (juce::TextEditor::focusedOutlineColourId, mustard);
        setColour (juce::CaretComponent::caretColourId, mustard);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (15); }
    juce::Font getPopupMenuFont() override { return font (16); }
    juce::Font getLabelFont (juce::Label&) override { return font (14); }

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

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (1);
        g.setColour (b.isMouseOver (true) || b.hasKeyboardFocus (true) ? juce::Colours::white : cream); g.fillRoundedRectangle (r, 4);
        g.setColour (ink); g.drawRoundedRectangle (r, 4, 1.5f);
        juce::Path t; const float cx = (float) w - 11, cy = (float) h * 0.5f;
        t.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 4);
        g.setColour (red); g.fillPath (t);
    }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (3, 1, b.getWidth() - 20, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); l.setMinimumHorizontalScale (0.8f); }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1);
        g.setColour (! b.isEnabled() ? cream.withAlpha (0.35f) : down || b.getToggleState() ? mustard : over ? juce::Colours::white : cream); g.fillRoundedRectangle (r, 4);
        g.setColour (ink); g.drawRoundedRectangle (r, 4, b.hasKeyboardFocus (true) ? 2.5f : 1.5f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour (ink.withAlpha (b.isEnabled() ? 1.0f : 0.5f)); g.setFont (font (15, true));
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
        g.fillAll (cream); g.setColour (ink); g.drawRect (0, 0, w, h, 2);
        tip (text).draw (g, juce::Rectangle<int> (w, h).toFloat().reduced (9, 7));
    }
private:
    static juce::TextLayout tip (const juce::String& text)
    {
        juce::AttributedString s; s.setWordWrap (juce::AttributedString::byWord); s.append (text, font (15), ink);
        juce::TextLayout l; l.createLayout (s, 290); return l;
    }
};
} // namespace look
