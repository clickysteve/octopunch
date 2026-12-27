#include "Mixer.h"
using namespace look;
using juce::String;

static const std::array<juce::Colour, octo::kEffects> effectColours { juce::Colour (0xff63d3c8), juce::Colour (0xffc9a2f2), coralLight };
static String idOf (int arm, const char* s) { return OctoPunchProcessor::armId (arm, s); }

// ---------- meters, faders, menus ----------
void Meter::show (float gain, const juce::NormalisableRange<double>& scale)
{
    const auto at = [&] (float g) { return (float) scale.convertTo0to1 (scale.getRange().clipValue (juce::Decibels::gainToDecibels ((double) g, -100.0))); };
    const float n = at (gain); float t = top;
    if (n >= t) { t = n; wait = 30; } else if (--wait < 0) t = juce::jmax (n, t - 0.02f);
    const int o = gain > 1.0f ? 45 : juce::jmax (0, over - 1);
    if (std::abs (n - now) > 0.004f || std::abs (t - top) > 0.004f || (o > 0) != (over > 0)) repaint();
    now = n; top = t; over = o;
}
void Meter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); const auto in = r.reduced (2);
    g.setColour (ink); g.fillRoundedRectangle (r, 3);
    g.setColour (over > 0 ? red : colour); g.fillRect (in.withTop (in.getBottom() - in.getHeight() * now));
    if (top > 0.01f) { g.setColour (over > 0 ? red : cream); g.fillRect (in.getX(), juce::jmin (in.getBottom() - 2, in.getBottom() - in.getHeight() * top), in.getWidth(), 2.0f); }
}

StageMenu::StageMenu (OctoPunchProcessor& p, const String& id, const String& tip) : proc (p), param (p.apvts.getParameter (id))
{
    setTitle ("Played through"); setTooltip (tip);
    menu = [this]
    {
        juce::PopupMenu m; const auto names = param->getAllValueStrings(); const int now = juce::roundToInt (param->convertFrom0to1 (param->getValue()));
        for (int i = 0; i < names.size(); ++i)
            m.addItem (i == 0 ? names[i] : names[i] + ":  " + String::fromUTF8 (loopsab::outputStageDescription (i)), true, i == now,
                       [this, i] { param->beginChangeGesture(); param->setValueNotifyingHost (param->convertTo0to1 ((float) i)); param->endChangeGesture(); });
        return m;
    };
    show();
}
void StageMenu::attach (const String& id) { param = proc.apvts.getParameter (id); show(); }
void StageMenu::show() { if (const auto t = param->getCurrentValueAsText(); t != getText()) setText (t, juce::dontSendNotification); }

Fader::Fader (OctoPunchProcessor& p, const String& id, juce::Colour c) : juce::Slider (LinearVertical, NoTextBox), attachment (*p.apvts.getParameter (id), *this)
{
    const auto& r = p.apvts.getParameter (id)->getNormalisableRange(); scale = { r.start, r.end, 0, r.skew };
    setColour (trackColourId, c); setDoubleClickReturnValue (true, 0); setSliderSnapsToMousePosition (false); setTitle ("Level"); setWantsKeyboardFocus (true);
    setTooltip ("How loud. Double-click for 0 dB.");
}

// ---------- one arm ----------
Strip::Strip (OctoPunchProcessor& p, int a) : proc (p), arm (a),
    echo (p, idOf (a, "echo"), "ECHO", "How much goes to the echo"), cave (p, idOf (a, "cave"), "CAVE", "How much goes to the cave"), smash (p, idOf (a, "smash"), "SMASH", "How much goes to the smasher, which puts a flattened copy underneath"), pan (p, idOf (a, "pan"), "PAN", "Left or right"),
    fader (p, idOf (a, "level"), octo::armColour (a)), through (p, idOf (a, "through"), "What this drum alone is played through")
{
    setTitle (octo::arms()[(size_t) a].name);
    echo.tint (effectColours[0]); cave.tint (effectColours[1]); smash.tint (effectColours[2]); pan.tint (octo::armColour (a)); meter.colour = octo::armColour (a);
    for (auto [s, id] : { std::pair { &mute, "mute" }, { &solo, "solo" } }) { s->attach (*p.apvts.getParameter (idOf (a, id))); s->setTooltip (s->getName()); }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &echo, &cave, &smash, &pan, &fader, &meter, &through, &mute, &solo }) addAndMakeVisible (c);
}
void Strip::resized()
{
    echo.setBounds (1, 34, 39, 74); cave.setBounds (39, 34, 39, 74); smash.setBounds (1, 110, 39, 74); pan.setBounds (39, 110, 39, 74);
    fader.setBounds (3, 190, 28, 114); meter.setBounds (32, 196, 9, 102);
    mute.setBounds (44, 194, 31, 29); solo.setBounds (44, 226, 31, 29);
    through.setBounds (4, 309, 71, 28);
}
void Strip::look_()
{
    const float loud = proc.engine.seen[(size_t) arm].loud.load(), l = juce::jmin (1.0f, loud);
    meter.show (loud, fader.scale); through.show();
    const auto t = fader.getTextFromValue (fader.getValue()).upToFirstOccurrenceOf (" ", false, false);
    if (t != db || chosen != (proc.chosen == arm) || std::abs (l - glow) > 0.02f) { db = t; chosen = proc.chosen == arm; glow = l; repaint(); }
}
void Strip::paint (juce::Graphics& g)
{
    const auto col = octo::armColour (arm); const auto r = getLocalBounds().toFloat().reduced (2);
    g.setColour (dropping ? sea : panelLight); g.fillRoundedRectangle (r, 6);
    g.setColour (chosen ? cream : ink); g.drawRoundedRectangle (r, 6, chosen ? 2.5f : 2.0f);
    const juce::Rectangle<float> top (r.getX() + 4, r.getY() + 4, r.getWidth() - 8, 24);
    g.setColour (col.interpolatedWith (juce::Colours::white, 0.35f * glow)); g.fillRoundedRectangle (top, 4); g.setColour (ink); g.drawRoundedRectangle (top, 4, 1.5f);
    g.setColour (col.getPerceivedBrightness() > 0.60f ? ink : juce::Colours::white); g.setFont (font (16, true)); g.drawText (dropping ? String ("drop it!") : String (octo::arms()[(size_t) arm].name), top, juce::Justification::centred);
    g.setColour (cream); g.setFont (font (15, true)); g.drawText (db, 41, 262, 37, 20, juce::Justification::centred, false);
    g.setFont (font (13)); if (db != "Off") g.drawText ("dB", 41, 280, 37, 16, juce::Justification::centred, false);
}
void Strip::mouseDown (const juce::MouseEvent& e)
{
    if (onChoose) onChoose (arm);
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu (arm); return; }
    if (e.y < 34) proc.engine.tap (arm, 0.85f);
}
void Strip::filesDropped (const juce::StringArray& s, int, int)
{
    dropping = false; repaint(); if (onChoose) onChoose (arm);
    const auto f = asFiles (s); if (anySound (f)) proc.load (arm, f, false); else proc.loadHeap (f);
}

// ---------- the whole desk ----------
Mixer::Mixer (OctoPunchProcessor& p) : proc (p),
    time (p, "echoTime", "TIME", "How long between echoes, in time with your DAW"), repeats (p, "echoRepeats", "REPEATS", "How many times it comes back"), echoLevel (p, "echoLevel", "LEVEL", "How loud the echo is"),
    caveSize (p, "caveSize", "SIZE", "Cupboard to cathedral"), caveTone (p, "caveTone", "TONE", "Left: muffled. Right: bright and splashy."), caveLevel (p, "caveLevel", "LEVEL", "How loud the cave is"),
    pump (p, "smashPump", "PUMP", "How quickly it swells back up between hits"), grit (p, "smashGrit", "GRIT", "Distortion on the flattened copy"), smashLevel (p, "smashLevel", "LEVEL", "How loud the flattened copy is"),
    amount (p, "amount", "AMOUNT", "How much of it"), through (p, "through", "What the whole kit is played through"), fader (p, "level", cream)
{
    setTitle ("Mixer"); setOpaque (true);
    for (int i = 0; i < octo::kDrums; ++i) addAndMakeVisible (strips.add (new Strip (p, i)));
    int e = 0; for (const auto& row : { std::array<Knob*, 3> { &repeats, &echoLevel, nullptr }, { &caveSize, &caveTone, &caveLevel }, { &pump, &grit, &smashLevel } }) { for (auto* k : row) if (k != nullptr) k->tint (effectColours[(size_t) e]); ++e; }
    limit.attach (*p.apvts.getParameter ("limit")); limit.setTooltip ("Rounds off peaks so the kit can't clip"); left.colour = right.colour = mustard;
    fader.setTooltip ("Master volume. Double-click for 0 dB.");
    for (juce::Component* c : std::initializer_list<juce::Component*> { &time, &repeats, &echoLevel, &caveSize, &caveTone, &caveLevel, &pump, &grit, &smashLevel, &amount, &through, &fader, &left, &right, &limit }) addAndMakeVisible (c);
}
void Mixer::resized()
{
    for (int i = 0; i < octo::kDrums; ++i) strips[i]->setBounds (3 + i * 80, 4, 79, H - 8);
    const auto cell = [] (int row, int col) { return juce::Rectangle<int> (888 + col * 74, 5 + row * 76, 74, 74); };
    time.setBounds (cell (0, 0).withTrimmedTop (12).withHeight (45).reduced (2, 0)); repeats.setBounds (cell (0, 1)); echoLevel.setBounds (cell (0, 2));
    caveSize.setBounds (cell (1, 0)); caveTone.setBounds (cell (1, 1)); caveLevel.setBounds (cell (1, 2)); pump.setBounds (cell (2, 0)); grit.setBounds (cell (2, 1)); smashLevel.setBounds (cell (2, 2));
    through.setBounds (816, 261, 132, 30); limit.setBounds (816, 302, 132, 30); amount.setBounds (950, 243, 72, 94);
    fader.setBounds (1023, 240, 34, 104); left.setBounds (1058, 246, 9, 92); right.setBounds (1068, 246, 9, 92);
}
void Mixer::look_()
{
    for (auto* s : strips) s->look_();
    left.show (proc.engine.loudL.load(), fader.scale); right.show (proc.engine.loudR.load(), fader.scale); through.show();
    for (size_t e = 0; e < glow.size(); ++e) if (const float l = juce::jmin (1.0f, 1.6f * proc.engine.effectLoud[e].load()); std::abs (l - glow[e]) > 0.02f) { glow[e] = l; repaint (plate ((int) e)); }
    // what it really is, with whatever a MIDI controller has done to it
    const auto* p = proc.apvts.getParameter ("level"); const float now = p->convertTo0to1 (proc.macroNow (octo::kMacros - 1)); const bool moved = std::abs (now - p->getValue()) > 0.004f;
    if (const float g = moved ? now : -1.0f; std::abs ((float) fader.getProperties().getWithDefault ("ghost", -1.0f) - g) > 0.002f) { fader.getProperties().set ("ghost", g); fader.repaint(); }
    if (const auto t = p->getText (now, 0).upToFirstOccurrenceOf (" ", false, false); t != db) { db = t; repaint (1078, 230, 42, 118); }
}
void Mixer::paint (juce::Graphics& g)
{
    g.fillAll (ink);
    g.setColour (panel); g.fillRect (808, 0, W - 808, H);
    static constexpr const char* names[] { "ECHO", "CAVE", "SMASH" };
    for (int e = 0; e < octo::kEffects; ++e)
    {
        const auto r = plate (e).toFloat().reduced (1); const auto c = r.getCentre().translated (0, -9); const float on = glow[(size_t) e];
        g.setColour (effectColours[(size_t) e].interpolatedWith (juce::Colours::white, 0.45f * on)); g.fillRoundedRectangle (r, 6); g.setColour (ink); g.drawRoundedRectangle (r, 6, 2);
        juce::Path p;
        if (e == octo::kEcho) for (int i = 0; i < 3; ++i) p.addCentredArc (c.x - 13, c.y, 7.0f + 8 * (float) i, 7.0f + 8 * (float) i, 0, 0.9f, 2.24f, true);       // ripples
        else if (e == octo::kCave) { p.addCentredArc (c.x, c.y + 8, 17, 21, 0, -1.571f, 1.571f, true); p.closeSubPath(); }                                               // its mouth
        else { p.startNewSubPath (c.x - 19, c.y - 12); p.lineTo (c.x + 19, c.y - 12); p.startNewSubPath (c.x - 19, c.y + 11); p.lineTo (c.x + 19, c.y + 11); }        // the press
        if (e == octo::kCave) g.fillPath (p); else g.strokePath (p, pen (4));
        if (e == octo::kEcho) g.fillEllipse (disc ({ c.x - 13, c.y }, 3.5f));
        if (e == octo::kCave) { g.setColour (cream); for (float x : { -6.0f, 6.0f }) g.fillEllipse (disc ({ c.x + x, c.y }, 3 + on)); }
        if (e == octo::kSmash) g.fillEllipse (juce::Rectangle<float> (26 + 8 * on, 13 - 5 * on).withCentre (c));
        g.setColour (ink); g.setFont (font (15, true)); g.drawText (names[e], r.withTop (r.getBottom() - 23), juce::Justification::centred, false);
    }
    g.setColour (ink); g.fillRect (808, 236, W - 808, 3); g.fillRect (805, 0, 4, H);
    g.setColour (mustard); g.setFont (font (13, true)); g.drawText ("PLAYED THROUGH", 817, 243, 134, 17, juce::Justification::centredLeft, false);
    g.setColour (cream); g.setFont (font (15, true)); g.drawText (db, 1077, 274, 42, 20, juce::Justification::centred, false);
    g.setFont (font (13)); if (db != "Off") g.drawText ("dB", 1077, 292, 42, 16, juce::Justification::centred, false);
}
