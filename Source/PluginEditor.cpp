#include "PluginEditor.h"
#include "Skin.h"
using namespace look;
using juce::String;

static juce::RangedAudioParameter& param (OctoPunchProcessor& p, const String& id) { auto* q = p.apvts.getParameter (id); jassert (q != nullptr); return *q; }
static String bare (const String& n) { const auto e = n.fromLastOccurrenceOf (".", false, false); return n.contains (".") && e.length() <= 4 ? n.upToLastOccurrenceOf (".", false, false) : n; }   // without the .wav
static void smallCaps (juce::Graphics& g, const juce::Component& c, const String& s, juce::Rectangle<int> r, juce::Justification j) { g.setColour (paintOf (c).label); g.setFont (wordsOf (c, wornBy (c) != nullptr ? wornBy (c)->small() : 13, true)); g.drawText (s, r, j, false); }

Knob::Knob (OctoPunchProcessor& p, const String& id, const String& l, const String& tip) : proc (p), label (l)
{
    addAndMakeVisible (slider);
    slider.setTooltip (tip); slider.setTitle (l); slider.setWantsKeyboardFocus (true);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
    attach (id);
}
void Knob::attach (const String& id)
{
    attachment.reset();
    auto& p = param (proc, id);
    attachment = std::make_unique<juce::SliderParameterAttachment> (p, slider);
    slider.setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()));
    slider.updateText();
}
void Knob::tint (juce::Colour c) { slider.getProperties().set ("tint", (juce::int64) c.getARGB()); slider.repaint(); }
void Knob::resized() { slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, getWidth(), 19); slider.setBounds (getLocalBounds().withTrimmedTop (17)); }
void Knob::paint (juce::Graphics& g)
{
    if (getWidth() < 45) { g.setColour (look::paintOf (*this).label); g.setFont (look::wordsOf (*this, 12, true)); g.drawFittedText (label, getLocalBounds().removeFromTop (17).reduced (3, 0), juce::Justification::centred, 1, 0.7f); }
    else smallCaps (g, *this, label, getLocalBounds().removeFromTop (17), juce::Justification::centred);
    if (ghost >= 0)
    {
        const auto a = slider.getBounds().withTrimmedBottom (19).toFloat(); const float r = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f + 1, at = juce::MathConstants<float>::pi * (1.22f + 1.56f * ghost);
        g.setColour (cream); g.fillEllipse (disc (a.getCentre().getPointOnCircumference (r, at), 4));
    }
}

Picker::Picker (OctoPunchProcessor& p, const String& id, const String& l, const String& tip) : proc (p), label (l)
{
    box.addItemList (param (p, id).getAllValueStrings(), 1); box.setTooltip (tip); box.setTitle (l);
    addAndMakeVisible (box); attach (id);
}
void Picker::attach (const String& id) { attachment.reset(); attachment = std::make_unique<juce::ComboBoxParameterAttachment> (param (proc, id), box); }
void Picker::paint (juce::Graphics& g) { smallCaps (g, *this, label, { 1, 0, getWidth(), 16 }, juce::Justification::centredLeft); }

void MenuBox::showPopup()
{
    auto m = menu(); m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()), [safe = juce::Component::SafePointer<MenuBox> (this)] (int) { if (safe != nullptr) safe->hidePopup(); });
}

NotePicker::NotePicker (OctoPunchProcessor& p, bool second) : proc (p), also (second)
{
    addAndMakeVisible (box); box.setTitle (also ? "Second note" : "Note");
    box.setTooltip (also ? "A second note that plays this drum too. OPEN fills in for RIDE and FX for CRASH, but only while those are empty." : "The MIDI note that plays this drum.");
    box.menu = [this]
    {
        juce::PopupMenu m; const int now = juce::roundToInt (proc.value (id())), arm = proc.chosen; const auto& a = octo::arms()[(size_t) arm]; const int home = also ? a.also : a.note;
        m.addItem ("Learn: play me a note", [this, arm] { learning = arm; proc.engine.lastNote = octo::kNoNote; });
        m.addItem ("Grid Theory's: " + octo::noteName (home), true, now == home, [this, home] { proc.set (id(), (float) home); });
        m.addItem ("None", true, now < 0, [this] { proc.set (id(), -1); });
        m.addSeparator();
        for (int o = 0; o * 12 < 128; ++o)
        {
            juce::PopupMenu sub; for (int n = o * 12; n < juce::jmin (128, o * 12 + 12); ++n) sub.addItem (octo::noteName (n), true, n == now, [this, n] { proc.set (id(), (float) n); });
            m.addSubMenu ("Octave " + String (o - 2), sub, true, nullptr, now >= 0 && now / 12 == o);
        }
        return m;
    };
}
void NotePicker::paint (juce::Graphics& g) { smallCaps (g, *this, also ? "ALSO" : "NOTE", { 1, 0, getWidth(), 16 }, juce::Justification::centredLeft); }
void NotePicker::show()
{
    if (learning >= 0 && learning != proc.chosen) learning = -1;
    if (learning >= 0) if (const int n = proc.engine.lastNote.load(); n != octo::kNoNote) { learning = -1; proc.set (id(), (float) n); }
    const auto s = learning >= 0 ? String ("Play it...") : octo::noteName (juce::roundToInt (proc.value (id())));
    if (box.getText() != s) box.setText (s, juce::dontSendNotification);
}

Asker::Asker()
{
    setTitle ("Question"); setWantsKeyboardFocus (true); setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    addChildComponent (field); addAndMakeVisible (yes); addAndMakeVisible (no);
    field.setFont (font (18)); field.setTitle ("Name"); field.setInputRestrictions (60); field.setJustification (juce::Justification::centredLeft);
    field.onTextChange = [this] { looked(); };
    field.onReturnKey = [this] { looked(); if (yes.isEnabled()) yes.onClick(); };
    field.onEscapeKey = [this] { close(); };
    no.onClick = [this] { close(); };
    yes.onClick = [this] { const auto d = done; const auto text = field.getText(); close(); if (d) d (text); };
    setVisible (false);
}
void Asker::open (const juce::String& t, Done d)
{
    title_ = t; done = std::move (d); note = {}; look_ = nullptr;
    yes.setEnabled (true); no.setVisible (true); field.setVisible (false);
    setVisible (true); toFront (false); resized(); repaint();
    if (isShowing()) grabKeyboardFocus();
}
void Asker::ask (const juce::String& t, const juce::String& button, Done d) { open (t, std::move (d)); yes.setButtonText (button); }
void Asker::tell (const juce::String& t) { open (t, nullptr); yes.setButtonText ("OK"); no.setVisible (false); }
void Asker::askName (const juce::String& t, const juce::String& start, Done d, std::function<std::pair<juce::String, juce::String> (const juce::String&)> look)
{
    open (t, std::move (d)); look_ = std::move (look);
    field.setVisible (true); field.setText (start, juce::dontSendNotification); field.selectAll(); looked();
    if (field.isShowing()) field.grabKeyboardFocus();
}
void Asker::looked()
{
    if (! look_) return;
    const auto [words, button] = look_ (field.getText());
    note = words; yes.setEnabled (button.isNotEmpty()); yes.setButtonText (button.isEmpty() ? "SAVE" : button); yes.setAlpha (button.isEmpty() ? 0.45f : 1.0f); repaint();
}
bool Asker::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (k == juce::KeyPress::returnKey && yes.isEnabled()) { yes.onClick(); return true; }
    return false;
}
void Asker::resized()
{
    auto c = card().reduced (22, 16);
    auto buttons = c.removeFromBottom (32);
    yes.setBounds (buttons.removeFromRight (104)); buttons.removeFromRight (10); no.setBounds (buttons.removeFromRight (104));
    c.removeFromTop (34); field.setBounds (c.removeFromTop (32));
}
void Asker::paint (juce::Graphics& g)
{
    g.fillAll (ink.withAlpha (0.6f));
    const auto c = card().toFloat();
    const auto& p = paintOf (*this); g.setColour (p.face); g.fillRoundedRectangle (c, 7); g.setColour (p.edge); g.drawRoundedRectangle (c, 7, 3);
    auto t = card().reduced (22, 16);
    g.setColour (p.words); g.setFont (wordsOf (*this, 19, true)); g.drawFittedText (title_, field.isVisible() ? t.removeFromTop (28) : t.withTrimmedBottom (40), juce::Justification::centredLeft, 3);
    if (note.isNotEmpty()) { g.setColour (yes.isEnabled() && yes.getButtonText() == "SAVE" ? p.words : p.alarm.darker (0.25f)); g.setFont (wordsOf (*this, 15)); g.drawFittedText (note, field.getBounds().translated (0, 34).withHeight (20), juce::Justification::centredLeft, 1); }
}

void Switch::paintButton (juce::Graphics& g, bool over, bool down)
{
    if (auto* l = dynamic_cast<Look*> (&getLookAndFeel())) l->drawToggle (g, *this, face, l->toggleColour (lit), over || down);
}

// ---------- cards ----------
Card::Card (OctoPunchProcessor& p, int a) : proc (p), arm (a), levelAttachment (param (p, OctoPunchProcessor::armId (a, "level")), level)
{
    setTitle (octo::arms()[(size_t) a].name);
    for (auto [s, id, tip] : { std::tuple { &mute, "mute", "Mute" }, { &solo, "solo", "Solo" }, { &lock, "lock", "Keep this drum as it is when SHUFFLE or another kit comes along" } })
    { addAndMakeVisible (s); s->attach (param (p, OctoPunchProcessor::armId (a, id))); s->setTooltip (tip); }
    addAndMakeVisible (level); level.setTitle ("Level"); level.setColour (juce::Slider::trackColourId, octo::armColour (a)); level.setColour (juce::Slider::backgroundColourId, ink); level.setColour (juce::Slider::thumbColourId, coral);
    level.setPopupDisplayEnabled (true, true, nullptr); level.setDoubleClickReturnValue (true, 0); level.setSliderSnapsToMousePosition (false);
}
void Card::resized()
{
    auto r = getLocalBounds().reduced (6, 7); auto b = r.removeFromBottom (23);
    for (auto* s : { &mute, &solo, &lock }) { s->setBounds (b.removeFromLeft (20)); b.removeFromLeft (1); }
    level.setBounds (b.withTrimmedRight (-4));
}
void Card::look_()
{
    const auto t = proc.takes (arm); String s = t == nullptr ? String ("empty") : bare (t->list[0]->name);
    if (t != nullptr && t->list.size() > 1) s = String (t->list.size()) + " x " + s;
    if (t != nullptr && t->list[0]->missing()) s = "missing: " + t->list[0]->name;
    const int n = juce::roundToInt (proc.value (arm, "note")); const String ns = n < 0 ? "-" : juce::MidiMessage::getMidiNoteName (n, true, true, 3);
    const bool c = proc.chosen == arm; const float l = juce::jmin (1.0f, proc.engine.seen[(size_t) arm].loud.load());
    if (s != sound || ns != notes || c != chosen || std::abs (l - glow) > 0.02f) { sound = s; notes = ns; chosen = c; glow = l; setTooltip (sound); repaint(); }
}
void Card::paint (juce::Graphics& g)
{
    const auto col = octo::armColour (arm); auto r = getLocalBounds().toFloat().reduced (2);
    if (chosen) r = r.withBottom ((float) getHeight() + 8);
    g.setColour (dropping ? mustard : chosen ? cream : panelLight); g.fillRoundedRectangle (r, 6);
    g.setColour (ink); g.drawRoundedRectangle (r, 6, 2);
    // the name, on the arm's colour, with how loud it is
    const auto top = juce::Rectangle<float> (r.getX() + 5, r.getY() + 5, r.getWidth() - 10, 22);
    g.setColour (col.interpolatedWith (juce::Colours::white, 0.35f * glow)); g.fillRoundedRectangle (top, 4); g.setColour (ink); g.drawRoundedRectangle (top, 4, 1.5f);
    const auto words = col.getPerceivedBrightness() > 0.60f ? ink : juce::Colours::white;
    g.setColour (words); g.setFont (font (16, true)); g.drawText (octo::arms()[(size_t) arm].name, top.reduced (7, 0), juce::Justification::centredLeft);
    g.setFont (font (14, true)); g.drawText (notes, top.reduced (7, 0), juce::Justification::centredRight);
    g.setColour (dropping || chosen ? ink : cream); g.setFont (font (15)); g.drawFittedText (dropping ? String ("drop it!") : sound, getLocalBounds().reduced (9, 0).withTop (32).withHeight (24), juce::Justification::centredLeft, 1, 0.8f);
}
void Card::mouseDown (const juce::MouseEvent& e)
{
    if (onChoose) onChoose (arm);
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu (arm); return; }
    proc.engine.tap (arm, 0.85f);
}
juce::Array<juce::File> asFiles (const juce::StringArray& s) { juce::Array<juce::File> f; for (auto& n : s) f.add (juce::File (n)); return f; }
bool anySound (const juce::Array<juce::File>& a) { return std::any_of (a.begin(), a.end(), [] (auto& f) { return ! f.isDirectory() && octo::Sample::looksReadable (f); }); }
void Card::filesDropped (const juce::StringArray& s, int, int)
{
    dropping = false; repaint(); if (onChoose) onChoose (arm);
    const auto f = asFiles (s); if (anySound (f)) proc.load (arm, f, false); else proc.loadHeap (f);
}

// ---------- the waveform ----------
Nudge::Nudge (const String& name, const String& u, double most, const String& tip) : unit (u)
{
    setTitle (name); setTooltip (tip); setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, true, 0, 0); setRange (-most, most, 0.1);
    setMouseDragSensitivity (300); setDoubleClickReturnValue (true, 0); setRepaintsOnMouseActivity (true); setWantsKeyboardFocus (true); setTextValueSuffix (" " + u);
}
void Nudge::paint (juce::Graphics& g)
{
    const auto& p = paintOf (*this); const auto r = getLocalBounds().toFloat().reduced (1); const double v = getValue();
    g.setColour (isMouseOverOrDragging() ? p.faceOver : std::abs (v) > 0.04 ? p.chipOn : p.chip); g.fillRoundedRectangle (r, p.round);
    g.setColour (p.words); g.drawRoundedRectangle (r, p.round, hasKeyboardFocus (true) ? p.line + 1 : p.line);
    g.setFont (wordsOf (*this, 14, true)); g.drawFittedText ((v > 0.04 ? "+" : "") + String (std::abs (v) < 0.04 ? 0.0 : v, std::abs (v - std::round (v)) < 0.04 ? 0 : 1) + " " + unit, getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
}

Wave::Wave (OctoPunchProcessor& p) : proc (p)
{
    setTitle ("Sample");
    for (auto* n : { &level, &pitch })
    {
        addChildComponent (n); const char* what = n == &level ? "level" : "pitch";
        n->onDragStart = [this, what] { arm = proc.chosen; take = shown; picked = true; byHand = juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown(); proc.touch (word (what)); };
        n->onValueChange = [this, n] { auto t = proc.trimOf (arm, take); (n == &level ? t.level : t.pitch) = (float) n->getValue(); proc.setTrim (arm, take, t); };
        n->onDragEnd = [this, what] { proc.settle (word (what)); if (byHand) proc.engine.tap (arm, 0.85f, take); };
    }
}
void Wave::resized() { level.setBounds (number (0)); pitch.setBounds (number (1)); }
juce::Rectangle<int> Wave::chip (int i) const { return { i * 28, getHeight() - kChips, 27, kChips }; }
int Wave::handleAt (juce::Point<int> p) const
{
    if (! picture().contains (p) || proc.takes (proc.chosen) == nullptr) return -1;
    const float s = std::abs ((float) p.x - xOf (100 * proc.trimOf (proc.chosen, shown).start)), e = std::abs ((float) p.x - xOf (100 * proc.trimOf (proc.chosen, shown).end));
    return juce::jmin (s, e) > 9 ? -1 : s < e ? 0 : 1;
}
void Wave::look_()
{
    const auto& s = proc.engine.seen[(size_t) proc.chosen.load()]; const auto t = proc.takes (proc.chosen); const int n = t == nullptr ? 0 : t->list.size();
    if (const auto h = s.hits.load(); h != hitsWere) { hitsWere = h; if (holding < 0 && ! picked && ! level.isMouseOverOrDragging() && ! pitch.isMouseOverOrDragging()) shown = s.take.load(); repaint(); }
    shown = juce::jlimit (0, juce::jmax (0, n - 1), shown);
    const auto own = proc.trimOf (proc.chosen, shown);
    for (auto [c, v] : { std::pair { &level, own.level }, { &pitch, own.pitch } }) { c->setVisible (n > 0); if (! c->isMouseButtonDown() && std::abs (c->getValue() - v) > 0.001) c->setValue (v, juce::dontSendNotification); }
    const float head = s.head.load(); if (head != headWas) { headWas = head; repaint(); }
}
void Wave::paint (juce::Graphics& g)
{
    const int arm = proc.chosen; const auto t = proc.takes (arm); const auto col = armOf (*this, arm); const auto& p = paintOf (*this);
    const auto r = picture().toFloat().reduced (1);
    g.setColour (dropping ? p.wellLit : p.well); g.fillRoundedRectangle (r, p.round > 0 ? 6.0f : 0.0f);
    if (t == nullptr) { g.setColour (p.wellWords); g.setFont (wordsOf (*this, 18, true)); g.drawFittedText ("Drop a sample here,\nor click to find one", picture().reduced (20), juce::Justification::centred, 2); g.setColour (p.handle); g.drawRoundedRectangle (r, p.round > 0 ? 6.0f : 0.0f, 2); }
    else
    {
        const octo::Sample::Ptr s = t->list[juce::jlimit (0, t->list.size() - 1, shown)];
        const auto own = proc.trimOf (arm, juce::jlimit (0, t->list.size() - 1, shown)); const float from = xOf (own.start * 100), to = xOf (own.end * 100), mid = r.getCentreY() + 9, tall = r.getHeight() * 0.5f - 13;
        const float a = juce::jmin (from, to), b = juce::jmax (from, to); const int n = (int) s->shape.size();
        const auto bright = col.interpolatedWith (p.wellWords, 0.25f);
        const bool back = proc.value (arm, "reverse") > 0.5f;
        float hi = mid, lo = mid;
        g.setColour (p.wellLit); g.fillRect (juce::Rectangle<float> (a, r.getY() + 2, b - a, r.getHeight() - 4));
        for (int x = 8; x < picture().getWidth() - 8 && n > 0; ++x)
        {
            const auto v = s->shape[(size_t) juce::jlimit (0, n - 1, (int) ((float) (x - 8) / (float) (picture().getWidth() - 16) * (float) n))];
            g.setColour ((float) x >= a && (float) x <= b ? bright : col.withAlpha (0.35f));
            const float top = mid - juce::jlimit (-1.0f, 1.0f, v.getEnd()) * tall, bottom = mid - juce::jlimit (-1.0f, 1.0f, v.getStart()) * tall;
            // each column reaches the one before it, so a slow wave is a line and not a row of dashes
            const float t0 = juce::jmin (top, lo), b0 = juce::jmax (bottom, hi); hi = top; lo = bottom;
            g.fillRect ((float) x, t0 - 0.5f, 1.0f, b0 - t0 + 1);
        }
        for (int k = 0; k < 2; ++k)
        {
            const float x = k == 0 ? from : to; g.setColour (p.handle); g.fillRect (x - 1.25f, r.getY() + 2, 2.5f, r.getHeight() - 4);
            juce::Path flag; const float d = k == 0 ? 1.0f : -1.0f; flag.addTriangle (x, r.getBottom() - 16, x + d * 13, r.getBottom() - 9, x, r.getBottom() - 2); g.fillPath (flag);
        }
        if (const float h = proc.engine.seen[(size_t) arm].head.load(); h >= 0 && proc.engine.seen[(size_t) arm].take.load() == shown) { g.setColour (p.wellWords); g.fillRect (xOf (h * 100) - 1, r.getY() + 2, 2.0f, r.getHeight() - 4); }
        g.setFont (wordsOf (*this, 15, true)); g.setColour (p.wellWords);
        g.drawFittedText (s->missing() ? "Missing: " + s->name : bare (s->name) + "   " + String (s->seconds(), s->seconds() < 10 ? 2 : 1) + " s" + (back ? "   backwards" : ""), picture().reduced (16, 5).removeFromTop (20).withTrimmedRight (158), juce::Justification::centredLeft, 1, 0.8f);
        const auto x = bin().toFloat(); g.setColour (p.chip); g.fillRoundedRectangle (x, p.round); g.setColour (p.alarm); g.drawLine (x.getX() + 7, x.getY() + 7, x.getRight() - 7, x.getBottom() - 7, 3); g.drawLine (x.getRight() - 7, x.getY() + 7, x.getX() + 7, x.getBottom() - 7, 3);
        g.setColour (dropping ? p.handle : p.edge); g.drawRoundedRectangle (r, p.round > 0 ? 6.0f : 0.0f, 2);
    }
    const int n = t == nullptr ? 0 : t->list.size();
    for (int i = 0; i <= juce::jmin (n, octo::kMaxTakes - 1); ++i)
    {
        const auto c = chip (i).toFloat().reduced (1); const bool more = i == n;
        g.setColour (more ? p.chipMore : i == shown ? p.chipOn : p.chip); g.fillRoundedRectangle (c, p.round); g.setColour (more ? p.chipMoreWords : p.words); g.drawRoundedRectangle (c, p.round, p.line);
        if (const auto& e = proc.engine.seen[(size_t) arm]; ! more && n > 1 && e.head.load() >= 0 && e.take.load() == i) { g.setColour (p.alarm); g.fillRect (c.reduced (5, 0).removeFromBottom (4).translated (0, -2)); g.setColour (p.words); }      // the one that's playing
        g.setFont (wordsOf (*this, more ? 20.0f : 16.0f, true)); g.drawText (more ? String ("+") : String (i + 1), c, juce::Justification::centred);
    }
}
String Wave::getTooltip()
{
    const auto p = getMouseXYRelative(); const auto t = proc.takes (proc.chosen); const int n = t == nullptr ? 0 : t->list.size();
    if (n > 0 && bin().contains (p)) return "Take this one away";
    if (n > 0 && n < octo::kMaxTakes && chip (n).contains (p)) return "Add a variation. They are played in turn, at random or by velocity.";
    for (int i = 0; i < n; ++i) if (chip (i).contains (p)) return t->list[i]->name;
    return {};
}
void Wave::mouseMove (const juce::MouseEvent& e) { setMouseCursor (handleAt (e.getPosition()) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
void Wave::mouseDown (const juce::MouseEvent& e)
{
    const int chosen = proc.chosen; const auto t = proc.takes (chosen); const int n = t == nullptr ? 0 : t->list.size(); const auto p = e.getPosition();
    if (n < octo::kMaxTakes && chip (n).contains (p)) { if (onBrowse) onBrowse (true); return; }
    for (int i = 0; i < n; ++i) if (chip (i).contains (p)) { shown = i; picked = true; proc.engine.tap (chosen, 0.85f, i); look_(); repaint(); return; }
    if (! picture().contains (p)) return;
    if (n == 0) { if (onBrowse) onBrowse (false); return; }
    if (bin().contains (p)) { proc.removeTake (chosen, shown); return; }
    holding = handleAt (p);
    if (holding >= 0) { arm = chosen; take = shown; picked = true; proc.touch (word ("part")); }
    else proc.engine.tap (chosen, 0.85f, shown);
}
void Wave::mouseDrag (const juce::MouseEvent& e)
{
    if (holding < 0 || ! e.mouseWasDraggedSinceMouseDown()) return;
    const float at = juce::jlimit (0.0f, 1.0f, ((float) e.x - 8) / (float) (picture().getWidth() - 16)); auto t = proc.trimOf (arm, take);
    if (holding == 0) t.start = juce::jmax (0.0f, juce::jmin (at, t.end - 0.002f)); else t.end = juce::jmin (1.0f, juce::jmax (at, t.start + 0.002f));
    proc.setTrim (arm, take, t);
    repaint();
}
void Wave::mouseUp (const juce::MouseEvent&)
{
    if (holding < 0) return;
    proc.settle (word ("part")); holding = -1; proc.engine.tap (arm, 0.85f, take);
}
void Wave::filesDropped (const juce::StringArray& s, int, int)
{
    dropping = false; repaint(); const auto f = asFiles (s);
    if (anySound (f)) proc.load (proc.chosen, f, proc.takes (proc.chosen) != nullptr); else proc.loadHeap (f);
}

// ---------- the whole thing ----------
const std::array<KnobSpec, 12>& armSpecs() { static const std::array<KnobSpec, 12> a { {
    { "level", "LEVEL", "How loud this arm is" }, { "pan", "PAN", "Left or right" }, { "pitch", "PITCH", "Tuning, by playing it faster or slower" },
    { "attack", "ATTACK", "Fades the start in. Takes the click off." }, { "decay", "DECAY", "How long before it has died away. All the way up plays the whole sample." }, { "tone", "TONE", "Left: darker. Right: thinner." },
    { "peak", "PEAK", "Makes TONE's filter whistle" }, { "drive", "DRIVE", "Saturation" }, { "crush", "CRUSH", "Fewer bits, lower sample rate" },
    { "velocity", "VELOCITY", "How much harder hits are louder. At 0% they are all the same." }, { "wander", "RND PITCH", "Every hit is tuned slightly differently" }, { "stumble", "RND START", "Every hit starts from a slightly different place" } } }; return a; }
const char* const matchTip = "Evens out how loud the samples are, so nothing you load or shuffle in is lost or leaps out. The files aren't changed.";
const std::array<KnobSpec, 5>& armChoices() { static const std::array<KnobSpec, 5> a { {
    { "play", "PLAY", "One shot: always to the end. Held: stops when the note does." }, { "overlap", "OVERLAP", "How many hits of this arm can ring at once" },
    { "choke", "CHOKE", "Arms in the same group cut each other off, as open and closed hats do" }, { "pick", "VARIATIONS", "How it chooses between variations" }, { "out", "OUTPUT", "The main mix, or this arm's own output into your DAW" } } }; return a; }
const std::array<KnobSpec, octo::kMacros>& macroSpecs() { static const std::array<KnobSpec, octo::kMacros> a { {
    { "punch", "PUNCH", "Sharper, harder attacks on everything (MIDI CC 20)" }, { "squeeze", "SQUEEZE", "Compression, up to flattening (CC 21)" }, { "ink", "INK", "Dirt over the whole kit (CC 22)" }, { "dive", "DIVE", "Takes the kit under water (CC 23)" },
    { "pitch", "KIT PITCH", "Tunes everything at once (CC 24)" }, { "snip", "SNIP", "Shortens everything (CC 25)" }, { "slop", "SLOP", "The drummer's had a few: tuning, touch and where each sound starts all wander (CC 26)" }, { "level", "LEVEL", "Master volume (CC 27)" } } }; return a; }

Board::Board (OctoPunchProcessor& p) : proc (p), stage (p), mixer (p), wave (p), note (p, false), also (p, true),
    through (p, "through", "PLAYED THROUGH", "What the kit is played back on"), channel (p, "channel", "MIDI CH", "Which MIDI channel to listen to")
{
    setWantsKeyboardFocus (true); setTitle ("Octo Punch");
    addAndMakeVisible (stage); stage.onChoose = [this] (int i) { choose (i); };
    for (int i = 0; i < octo::kDrums; ++i)
    {
        auto* c = cards.add (new Card (p, i)); addAndMakeVisible (c); c->onChoose = [this] (int a) { choose (a); };
        c->onMenu = [this] (int a) { show (armMenu (a), *cards[a]); };
    }
    const auto id = [&] (const char* s) { return OctoPunchProcessor::armId (p.chosen, s); };
    for (const auto& s : armSpecs()) addAndMakeVisible (armKnobs.add (new Knob (p, id (s.id), s.label, s.tip)));
    for (const auto& s : armChoices())
        addAndMakeVisible (armPickers.add (new Picker (p, id (s.id), s.label, s.tip)));
    for (const auto& s : macroSpecs()) { auto* k = macros.add (new Knob (p, s.id, s.label, s.tip)); addAndMakeVisible (k); k->tint (seaLight.brighter (0.8f)); }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &wave, &note, &also, &reverse, &limit, &load, &roll, &through, &channel, &kit, &prev, &next, &save, &folder, &shuffle, &match, &undo }) addAndMakeVisible (c);
    match.attach (param (p, "match")); match.setTooltip (matchTip);
    limit.attach (param (p, "limit")); limit.setTooltip ("Rounds off peaks so the kit can't clip"); reverse.setTooltip ("Play it backwards");
    wave.onBrowse = [this] (bool more) { browse (proc.chosen, more); };
    load.onClick = [this] { browse (proc.chosen, false); }; load.setTooltip ("Find a sample for this arm. Choose several to get variations.");
    roll.onClick = [this] { reroll (proc.chosen); }; roll.setTooltip ("Something else for this arm, from your folder");
    kit.menu = [this] { return kitMenu(); }; kit.setTitle ("Kit");
    prev.onClick = [this] { turnKit (-1); }; next.onClick = [this] { turnKit (1); }; save.onClick = [this] { askToSave(); };
    prev.setTitle ("Previous kit"); next.setTitle ("Next kit");
    folder.onClick = [this] { browseFolder(); };
    shuffle.onClick = [this] { reroll (-1); }; shuffle.setTooltip ("A whole new kit from your folder. Locked arms keep what they have.");
    undo.onClick = [this] { proc.goBack(); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &wave, &note, &also, &reverse, &limit, &load, &roll, &through, &channel }) soundParts.push_back (c);
    for (auto* c : cards) soundParts.push_back (c); for (auto* c : armKnobs) soundParts.push_back (c); for (auto* c : armPickers) soundParts.push_back (c); for (auto* c : macros) soundParts.push_back (c);
    addChildComponent (mixer);
    for (auto* s : mixer.strips) { s->onChoose = [this] (int a) { choose (a); }; s->onMenu = [this] (int a) { show (armMenu (a), *mixer.strips[a]); }; }
    for (auto* b : { &soundTab, &mixerTab }) addAndMakeVisible (b);
    soundTab.onClick = [this] { showMixer (false); }; mixerTab.onClick = [this] { showMixer (true); };
    soundTab.setTooltip ("One arm at a time: its sample and what is done to it"); mixerTab.setTooltip ("Everybody at once: levels, effects and what it's all played through");
    addAndMakeVisible (skin); skin.onClick = [this] { show (skinMenu(), skin); }; skin.setTooltip ("Change how Octo Punch looks");
    addAndMakeVisible (buildTab); buildTab.onClick = [this] { build (true); }; buildTab.setTooltip ("Put a kit together: sounds from your folder and out of other kits");
    addChildComponent (builder); addChildComponent (chopper); addChildComponent (asker); loopsSeen = p.loopsDropped;
    showMixer (p.mixing);
}
Board::~Board() = default;
void Board::reroll (int arm) { if (proc.crateFolder().isDirectory()) proc.shuffle (arm); else browseFolder(); }
void Board::wear (int which)
{
    if (which == wearing) return;
    const bool building = builder.isVisible(), chopping = chopper.isVisible(); wearing = which; view.reset(); if (onLook) onLook (skins::look (which));        // the look first: what a skin is made of measures its words in it
    for (auto* c : getChildren()) c->setVisible (false);
    if (view = skins::make (which, *this); view != nullptr) { addAndMakeVisible (*view); view->setBounds (getLocalBounds()); view->turnTo (view->opening()); asker.toFront (false); chosenSeen = -1; }
    else
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &stage, &kit, &prev, &next, &save, &folder, &shuffle, &match, &undo, &soundTab, &mixerTab, &buildTab, &skin }) c->setVisible (true);
        chosenSeen = -1; showMixer (proc.mixing);
    }
    if (building) builder.open();
    if (chopping) chopper.open();
    repaint();
}
juce::PopupMenu Board::skinMenu()
{
    juce::PopupMenu m; for (int i = 0; i < skins::kSkins; ++i) m.addItem (skins::names()[i], true, i == wearing, [safe = SafePointer<Board> (this), i] { skins::save (i); juce::MessageManager::callAsync ([safe, i] { if (safe != nullptr) safe->wear (i); }); });     // not while its own button is still being clicked
    return m;
}
Painted& Board::drummer() { return view != nullptr ? static_cast<Painted&> (view->scene()) : stage; }
void Board::showMixer (bool on)
{
    proc.mixing = on; if (view != nullptr) { view->look_(); return; }
    for (auto* c : soundParts) c->setVisible (! on);
    mixer.setVisible (on); soundTab.setToggleState (! on, juce::dontSendNotification); mixerTab.setToggleState (on, juce::dontSendNotification);
    look_(); repaint();
}
void Board::resized()
{
    mixer.setBounds (0, kCards, Mixer::W, Mixer::H); skin.setBounds (772, 90, 72, 32); soundTab.setBounds (856, 90, 82, 32); mixerTab.setBounds (940, 90, 82, 32); buildTab.setBounds (1024, 90, 84, 32); builder.setBounds (getLocalBounds()); chopper.setBounds (getLocalBounds());
    stage.setBounds (0, 0, W, Stage::H); asker.setBounds (getLocalBounds());
    for (int i = 0; i < octo::kDrums; ++i) cards[i]->setBounds (i * 112, kCards, 112, kPanel - kCards - 6);
    prev.setBounds (736, 14, 32, 32); kit.setBounds (772, 14, 224, 32); next.setBounds (1000, 14, 32, 32); save.setBounds (1036, 14, 72, 32);
    folder.setBounds (772, 52, 122, 32); shuffle.setBounds (898, 52, 72, 32); match.setBounds (973, 52, 60, 32); undo.setBounds (1036, 52, 72, 32);

    wave.setBounds (14, kPanel + 12, 384, 136); load.setBounds (240, kPanel + 118, 66, 30); roll.setBounds (310, kPanel + 118, 88, 30);
    const int w = 90, y1 = kPanel + 154, y2 = kPanel + 199;
    armPickers[0]->setBounds (14, y1, w + 4, 43); armPickers[1]->setBounds (112, y1, w + 4, 43); armPickers[2]->setBounds (210, y1, w + 0, 43); armPickers[3]->setBounds (304, y1, w + 4, 43);
    note.setBounds (14, y2, w + 4, 43); also.setBounds (112, y2, w + 4, 43); armPickers[4]->setBounds (210, y2, w, 43); reverse.setBounds (304, y2 + 17, w + 4, 26);
    for (int i = 0; i < armKnobs.size(); ++i) armKnobs[i]->setBounds (408 + (i % 6) * 65, kPanel + 14 + (i / 6) * 118, 65, 104);
    for (int i = 0; i < macros.size(); ++i) macros[i]->setBounds (818 + (i % 4) * 74, kPanel + 12 + (i / 4) * 92, 74, 88);
    through.setBounds (818, y2, 120, 43); channel.setBounds (942, y2, 62, 43); limit.setBounds (1010, y2 + 17, 98, 26);
}
void Board::paint (juce::Graphics& g)
{
    if (view != nullptr) return;
    g.fillAll (panel);
    g.setColour (ink); g.fillRect (0, kCards, W, kPanel - kCards);
    // the panel belongs to the card above it
    const auto r = juce::Rectangle<float> (3, (float) kPanel, 800, H - kPanel - 3);
    g.setColour (panel); g.fillRect (0, kPanel, W, H - kPanel);
    g.setColour (cream); g.fillRect (r.getX(), r.getY() - 1, r.getWidth(), 5.0f);
    g.setColour (octo::armColour (proc.chosen)); g.fillRect (r.getX(), r.getY() + 3, r.getWidth(), 4.0f);
    g.setColour (ink); g.fillRect (805, kPanel, 4, H - kPanel);
    g.setColour (coral); g.fillRect (812.0f, r.getY() - 1, (float) W - 815, 8.0f);
}
void Board::choose (int arm)
{
    proc.chosen = arm; wave.start(); look_();
}
void Board::build (bool on) { if (on) builder.open(); else builder.close(); }
void Board::look_()
{
    if (const int n = proc.loopsDropped; n != loopsSeen) { loopsSeen = n; chopper.open (proc.loopDropped()); }
    if (chopper.isVisible()) chopper.look_();
    if (builder.isVisible()) builder.look_();
    if (view != nullptr) { view->look_(); return; }
    const int arm = proc.chosen;
    if (arm != chosenSeen)
    {
        chosenSeen = arm;
        const auto id = [arm] (const char* s) { return OctoPunchProcessor::armId (arm, s); };
        for (size_t i = 0; i < armSpecs().size(); ++i) { armKnobs[(int) i]->attach (id (armSpecs()[i].id)); armKnobs[(int) i]->tint (octo::armColour (arm)); }
        const char* ids[] { "play", "overlap", "choke", "pick", "out" }; for (int i = 0; i < 5; ++i) armPickers[i]->attach (id (ids[i]));
        reverse.attach (param (proc, id ("reverse"))); repaint(); wave.repaint();
    }
    if (const int s = proc.soundsChanged.load(); s != soundsSeen) { soundsSeen = s; stage.soundsChanged(); wave.repaint(); }
    if (kit.getText() != proc.kitName()) kit.setText (proc.kitName(), juce::dontSendNotification);
    undo.setEnabled (proc.canGoBack());
    const auto f = proc.crateFolder(); const String fs = f.isDirectory() ? f.getFileName() : String ("FOLDER");
    if (folder.getButtonText() != fs) folder.setButtonText (fs);
    folder.setTooltip (f.isDirectory() ? "Digging in " + f.getFullPathName() + ". Click for another folder." : String ("Choose a folder of samples for SHUFFLE to dig through"));
    if (proc.mixing != mixer.isVisible()) showMixer (proc.mixing);        // a project has just been opened
    if (mixer.isVisible()) { mixer.look_(); return; }
    for (auto* c : cards) c->look_();
    wave.look_(); note.show(); also.show();
    for (int k = 0; k < macros.size(); ++k)
    {
        auto& p = param (proc, OctoPunchProcessor::macroIds()[(size_t) k]); const float now = p.convertTo0to1 (proc.macroNow (k)), g = std::abs (now - p.getValue()) > 0.004f ? now : -1;
        if (std::abs (macros[k]->ghost - g) > 0.002f) { macros[k]->ghost = g; macros[k]->repaint(); }
    }
}
void Board::frame()        // whenever the screen is about to be drawn; never when it can't be seen
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001, dt = last > 0 ? juce::jmin (0.05, t - last) : 0.016;
    last = t; slow += dt; owed += dt;
    // Sixty a second at most, fewer when nobody is playing, and fewer still when he's asleep.
    auto& d = drummer(); if (owed > (d.anythingNew() ? 0.0145 : d.asleep() ? 0.125 : d.energy() < 0.05f ? 0.066 : 0.0145) && d.advance (owed)) owed = 0;
    if (slow > 0.033) { slow = 0; look_(); }
}
bool Board::keyPressed (const juce::KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (c >= '0' && c <= '9') { proc.engine.tap ((c - '0' + 9) % 10, 0.9f); return true; }      // 0 comes after 9, as on the keyboard
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) return proc.goBack();
    return false;
}

// ---------- menus and files ----------
void Board::show (juce::PopupMenu m, juce::Component& at) { m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at)); }
juce::PopupMenu Board::armMenu (int arm)
{
    juce::PopupMenu m; const bool any = proc.takes (arm) != nullptr;
    m.addSectionHeader (octo::arms()[(size_t) arm].name);
    m.addItem ("Load a sample...", [this, arm] { browse (arm, false); });
    m.addItem ("Add a variation...", any, false, [this, arm] { browse (arm, true); });
    m.addItem ("Something else from the folder", proc.crateFolder().isDirectory(), false, [this, arm] { proc.shuffle (arm); });
    m.addItem ("Chop it across the drums...", any && ! proc.takes (arm)->list[0]->missing(), false, [this, arm] { if (const auto t = proc.takes (arm)) chopper.open (octo::Sample::Ptr (t->list[0])); });
    m.addItem ("Show in Finder", any && juce::File::isAbsolutePath (proc.takes (arm)->list[0]->path), false, [this, arm] { if (const auto t = proc.takes (arm)) juce::File (t->list[0]->path).revealToUser(); });
    m.addSeparator(); for (auto [id, name] : { std::pair { "mute", "Mute" }, { "solo", "Solo" }, { "lock", "Lock" } }) { const bool on = proc.value (arm, id) > 0.5f; m.addItem (name, true, on, [this, arm, i = String (id), on] { proc.set (OctoPunchProcessor::armId (arm, i), on ? 0.0f : 1.0f); }); }
    m.addSeparator(); m.addItem ("Take the sound away", any, false, [this, arm] { proc.removeTake (arm, -1); });
    return m;
}
juce::PopupMenu Board::kitMenu()
{
    juce::PopupMenu m; const auto now = proc.kitName();
    m.addSectionHeader ("Made for you"); const auto& f = octo::factoryKitNames(); for (int i = 0; i < f.size(); ++i) m.addItem (f[i], true, f[i] == now, [this, i] { proc.loadFactory (i); });
    if (const auto mine = proc.savedKits(); ! mine.isEmpty()) { m.addSectionHeader ("Yours"); for (const auto& n : mine) m.addItem (n, true, n == now, [this, n] { proc.loadKitFile (OctoPunchProcessor::kitFile (n)); }); }
    m.addSeparator();
    m.addItem ("Build a kit...", [this] { build (true); });
    m.addItem ("Chop a break...", [this] { pickLoop(); }); if (chopper.any()) m.addItem ("Back to chopping " + chopper.title(), [this] { chopper.open(); });
    m.addItem ("Start with an empty kit", [this] { proc.emptyKit(); });
    m.addItem ("Open a kit file...", [this] { browseKit(); });
    m.addItem ("Export this kit to share...", [this] { exportKit (octo::KitFile::tidyName (proc.kitName())); });
    if (Places::kits().isDirectory()) m.addItem ("Show my kits in Finder", [] { Places::kits().startAsProcess(); });
    m.addSeparator();
    juce::PopupMenu pads; const auto it = proc.launchpad->connected(); const bool useIt = LaunchpadHub::isOn();
    pads.addItem ("Play and mix from a Launchpad", true, useIt, [useIt] { LaunchpadHub::setOn (! useIt); });
    pads.addItem (! useIt ? "Off" : it.isNotEmpty() ? it + " connected" : String ("None found"), false, false, nullptr);
    m.addSubMenu ("Launchpad", pads, true, nullptr, useIt);
    m.addItem ("Use Grid Theory's notes", [this] { proc.gridTheoryNotes(); proc.say ("Listening to Grid Theory's drum lanes."); });
    m.addItem ("Add Octo Punch to Grid Theory's instruments", [this] { const auto r = proc.tellGridTheory(); proc.say (r.wasOk() ? String ("Done. Pick Octo Punch as an Act's instrument.") : r.getErrorMessage()); });
    m.addSeparator();
    bool all = true; for (int i = 0; i < octo::kDrums; ++i) all = all && proc.value (i, "out") > 0.5f;
    m.addItem ("Every drum to its own output", true, all, [this, all] { for (int i = 0; i < octo::kDrums; ++i) proc.set (i, "out", all ? 0.0f : 1.0f); proc.say (all ? "Everyone's back in the main mix." : "Ten outputs. Your DAW has to switch them on too."); });
    return m;
}
void Board::turnKit (int by)
{
    proc.turnKit (by);
}
void Board::askToSave()
{
    asker.askName ("What's this kit called?", octo::factoryKitNames().contains (proc.kitName()) ? String() : proc.kitName(), [this] (const String& s) { const auto n = octo::KitFile::tidyName (s); proc.saveKit (OctoPunchProcessor::kitFile (n), n); },
        [] (const String& s) -> std::pair<String, String>
        {
            const auto n = octo::KitFile::tidyName (s);
            if (s.trim().isEmpty()) return { "Its samples are saved with it.", "" };
            if (octo::factoryKitNames().contains (n)) return { "That one's taken.", "" };
            if (OctoPunchProcessor::kitFile (n).existsAsFile()) return { "You have one called that already.", "REPLACE" };
            return { "Its samples are saved with it.", "SAVE" };
        });
}
void Board::browse (int arm, bool more)
{
    const auto t = proc.takes (arm); const juce::File at (t != nullptr && juce::File::isAbsolutePath (t->list[0]->path) ? juce::File (t->list[0]->path).getParentDirectory() : proc.crateFolder());
    chooser = std::make_unique<juce::FileChooser> ("Samples for " + String (octo::arms()[(size_t) arm].name), at, octo::Sample::wildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, arm, more] (const juce::FileChooser& c) { if (! c.getResults().isEmpty()) proc.load (arm, c.getResults(), more); });
}
void Board::browseFolder()
{
    pickFolder ([this] (const juce::File& f) { proc.loadHeap ({ f }); });
}
void Board::pickFolder (Chosen then)
{
    chooser = std::make_unique<juce::FileChooser> ("A folder of samples", proc.crateFolder());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [then] (const juce::FileChooser& c) { if (c.getResult().isDirectory()) then (c.getResult()); });
}
void Board::pickLoop()
{
    chooser = std::make_unique<juce::FileChooser> ("A break to chop", proc.crateFolder(), octo::Sample::wildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) chopper.open (c.getResult()); });
}
void Board::pickMidi (const String& name, Chosen then)
{
    chooser = std::make_unique<juce::FileChooser> ("Save the rhythm", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (name), "*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [then] (const juce::FileChooser& c) { if (auto f = c.getResult(); f != juce::File()) then (f.hasFileExtension ("mid") ? f : f.withFileExtension ("mid")); });
}
void Board::browseKit() { pickKit ([this] (const juce::File& f) { proc.loadKitFile (f); }); }
void Board::pickKit (Chosen then)
{
    chooser = std::make_unique<juce::FileChooser> ("Open a kit", Places::kits(), octo::KitFile::kOpens);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [then] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) then (c.getResult()); });
}
void Board::exportKit (const String& n)
{
    chooser = std::make_unique<juce::FileChooser> ("Export this kit", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (n + octo::KitFile::kEnding), "*.zip");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [this, n] (const juce::FileChooser& c)
    { if (auto f = c.getResult(); f != juce::File()) { if (! f.getFileName().endsWithIgnoreCase (".zip")) f = f.getSiblingFile (f.getFileName() + octo::KitFile::kEnding); proc.saveKit (f, n); } });
}

OctoPunchEditor::OctoPunchEditor (OctoPunchProcessor& p) : AudioProcessorEditor (p), board (p)
{
    board.onLook = [this] (std::unique_ptr<look::Look> l) { setLookAndFeel (l.get()); laf = std::move (l); };
    laf = skins::look (0); setLookAndFeel (laf.get()); addAndMakeVisible (board);
    setResizable (true, true); setResizeLimits (840, 600, 2240, 1600); getConstrainer()->setFixedAspectRatio ((double) Board::W / Board::H);
    setSize (Board::W, Board::H); board.wear (skins::load());
    p.launchpad->claim();
}
