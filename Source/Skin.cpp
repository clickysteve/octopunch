#include "Skin.h"
#include "Sheet.h"
#include "Fight.h"
using juce::String; using P = juce::Point<float>;

namespace skins
{
const juce::StringArray& names() { static const juce::StringArray n { "Under the sea", "Fight night", "Print sheet, tangerine", "Print sheet, red", "Print sheet, all colours" }; return n; }
int load() { const int i = names().indexOf (Places::skin().loadFileAsString().trim()); return i < 0 ? (int) fightNight : i; }
void save (int i) { Places::skin().getParentDirectory().createDirectory(); Places::skin().replaceWithText (names()[i]); }
juce::Path shape (const char* svg) { return juce::Drawable::parseSVGPath (svg); }
std::unique_ptr<look::Look> look (int i)
{
    if (i == fightNight) return std::make_unique<FightLook>();
    if (i >= sheetTangerine) return std::make_unique<SheetLook> (sheetInks (i));
    return std::make_unique<look::Look>();
}
std::unique_ptr<SkinView> make (int i, Board& b)
{
    if (i == fightNight) return std::make_unique<Fight> (b);
    if (i >= sheetTangerine) return std::make_unique<Sheet> (b, sheetInks (i));
    return nullptr;
}
}

// ---------- a control ----------
Ctl::Ctl (SkinView& s, const String& id, const String& l, const String& tip, Kind k) : name (l), kind (k), skin (s)
{
    addAndMakeVisible (slider); addAndMakeVisible (value); setTitle (l); setInterceptsMouseClicks (false, true);
    slider.setSliderStyle (k == fader ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag); slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setMouseDragSensitivity (k == block || k == level ? 190 : 150); slider.setSliderSnapsToMousePosition (false); slider.setRepaintsOnMouseActivity (true);
    slider.setTooltip (tip); slider.setTitle (l); slider.setWantsKeyboardFocus (true); slider.onValueChange = [this] { refresh(); };
    value.getProperties().set ("own", true); value.setEditable (false, true, false); value.setMinimumHorizontalScale (0.75f); value.setBorderSize ({}); value.setTitle (l + " value");
    value.onTextChange = [this] { { const juce::Slider::ScopedDragNotification typed (slider); slider.setValue (slider.getValueFromText (value.getText()), juce::sendNotificationSync); } refresh(); };
    attach (id);
}
void Ctl::attach (const String& id)
{
    attachment.reset(); auto& p = *skin.proc.apvts.getParameter (id);
    attachment = std::make_unique<juce::SliderParameterAttachment> (p, slider); slider.setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()));
    fromLeft = ! (slider.getMinimum() < 0 && slider.getMaximum() > 0) || id.endsWithIgnoreCase ("level"); refresh();
}
void Ctl::refresh() { if (! value.isBeingEdited()) value.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification); slider.repaint(); }
void Ctl::place (juce::Rectangle<int> n, juce::Rectangle<int> b, juce::Rectangle<int> v)
{
    auto all = b.getUnion (v); if (! n.isEmpty()) all = all.getUnion (n);
    setBounds (all); nameAt = n - all.getPosition(); slider.setBounds (b - all.getPosition()); value.setBounds (v - all.getPosition());
    value.setFont (look::wordsOf (skin, valueSize, true)); value.setColour (juce::Label::textColourId, words); value.setColour (juce::Label::textWhenEditingColourId, words); repaint();
}
void Ctl::paint (juce::Graphics& g)
{
    if (nameAt.isEmpty()) return;
    g.setColour (words); g.setFont (look::wordsOf (skin, nameSize, true)); g.drawFittedText (name, nameAt, nameJust, 1, 0.75f);
}
void Ctl::Bar::paint (juce::Graphics& g) { owner.skin.drawBar (g, getLocalBounds().toFloat(), owner); }

// ---------- a drummer ----------
Scene::Scene (Board& b, int w, int h) : Painted (w, h), board (b), proc (b.proc)
{
    setTitle ("The drummer"); newsSeen = proc.newsCount.load(); proc.engine.strayNote = octo::kNoNote;
    for (size_t i = 0; i < octo::kDrums; ++i) limbs[i].seen = proc.engine.seen[i].hits.load();
}
bool Scene::anythingNew() const { for (size_t i = 0; i < octo::kDrums; ++i) if (proc.engine.seen[i].hits.load() != limbs[i].seen) return true; return false; }
float Scene::due (int arm) const
{
    const auto& l = limbs[(size_t) arm];
    return l.gap > 0.16 && l.gap < 1.3 && std::abs (l.gap - l.gapBefore) < 0.14 * l.gap && now - l.last < l.gap + 0.05 ? (float) (l.gap - (now - l.last)) : 99.0f;
}
void Scene::tick (double seconds)
{
    const float dt = (float) juce::jlimit (0.0, 0.10, seconds); now += dt;
    bool solo = false; for (int i = 0; i < octo::kDrums; ++i) solo = solo || proc.value (i, "solo") > 0.5f;
    for (int i = 0; i < octo::kDrums; ++i)
    {
        auto& l = limbs[(size_t) i]; auto& e = proc.engine.seen[(size_t) i];
        l.muted = proc.value (i, "mute") > 0.5f || (solo && proc.value (i, "solo") < 0.5f); l.empty = proc.takes (i) == nullptr;
        l.flash = juce::jmax (0.0f, l.flash - dt * 4.5f);
        if (const auto h = e.hits.load(); h != l.seen)
        {
            l.seen = h; l.gapBefore = l.gap; l.gap = now - l.last; l.last = hitLast = now; l.power = e.velocity.load(); heat = juce::jmin (30.0f, heat + 1);
            if (! l.muted) { l.flash = 1; strike (i, l.power); }
        }
    }
    heat *= std::exp (-dt / 0.9f);
    const auto ease = [dt] (float& v, float to, float rate) { v += (to - v) * juce::jmin (1.0f, dt * rate); if (std::abs (to - v) < 0.02f) v = to; };       // all the way, so that what can't be seen needn't be drawn
    ease (frenzy, heat > 13 ? 1.0f : heat < 9 ? 0.0f : (frenzy > 0.5f ? 1.0f : 0.0f), 5);
    ease (drowsy, now - hitLast > 7 ? 1.0f : 0.0f, now - hitLast > 7 ? 0.8f : 9.0f);
    if (now > blinkAt) { blink = 1; blinkAt = now + 1.8 + 3.5 * dice.nextFloat(); } ease (blink, 0, 11);
    if (const int n = proc.newsCount.load(); n != newsSeen) { newsSeen = n; news = proc.news(); newsAt = now; }
    if (const int n = proc.engine.strayNote.exchange (octo::kNoNote); n != octo::kNoNote && (n != strayShown || now - newsAt > 3)) { strayShown = n; news = "Nobody plays " + octo::noteName (n) + "."; newsAt = now; }
    move (dt); repaint();
}
void Scene::mouseMove (const juce::MouseEvent& e) { over = drumAt (e.position); setMouseCursor (over >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
void Scene::mouseDown (const juce::MouseEvent& e)
{
    board.grabKeyboardFocus(); const int i = drumAt (e.position); if (i < 0) return;
    board.choose (i); if (e.mods.isPopupMenu()) { board.show (board.armMenu (i), *this); return; }
    proc.engine.tap (i, 0.4f + 0.6f * middle (i, e.position));
}
String Scene::getTooltip()
{
    if (over < 0) return {};
    const auto t = proc.takes (over); return String (octo::arms()[(size_t) over].name) + ": " + (t == nullptr ? String ("empty. Drop a sample here, or several to have variations.") : t->list[0]->name + ". Click to hit it, right-click for more, drop a sample to replace it.");
}
void Scene::filesDropped (const juce::StringArray& s, int x, int y)
{
    const int i = drumAt ({ (float) x, (float) y }); over = -1; const auto f = asFiles (s);
    if (i >= 0 && anySound (f)) { board.choose (i); proc.load (i, f, false); } else proc.loadHeap (f);
}

// ---------- everything a skin has to find room for ----------
SkinView::SkinView (Board& b) : board (b), proc (b.proc), wave (b.proc), note (b.proc, false), also (b.proc, true),
    armThrough (b.proc, OctoPunchProcessor::armId (b.proc.chosen, "through"), "What this arm alone is played through"), through (b.proc, "through", "What the whole kit is played through"),
    channel (b.proc, "channel", "MIDI CH", "Which MIDI channel to listen to"), time (b.proc, "echoTime", "TIME", "How long between echoes, in time with your DAW"),
    reverse ("Reverse", "REVERSE", look::mustard), limit ("Soft limit", "SOFT LIMIT", look::mustard), lock ("Lock", "LOCK", look::mustard), mute ("Mute", "MUTE", look::red), solo ("Solo", "SOLO", look::mustard), match ("Match loudness", "MATCH", look::mustard)
{
    setLookAndFeel (&b.getLookAndFeel()); setOpaque (true); const auto id = [&] (const char* s) { return OctoPunchProcessor::armId (proc.chosen, s); };
    for (const auto& s : armSpecs()) addChildComponent (knobs.add (new Ctl (*this, id (s.id), s.label, s.tip)));
    for (const auto& s : macroSpecs()) addChildComponent (macros.add (new Ctl (*this, s.id, s.label, s.tip)));
    for (const auto& s : armChoices()) addChildComponent (pickers.add (new Picker (proc, id (s.id), s.label, s.tip)));
    for (const auto& s : { KnobSpec { "echoRepeats", "REPEATS", "How many times it comes back" }, { "echoLevel", "LEVEL", "How loud the echo is" }, { "caveSize", "SIZE", "Cupboard to cathedral" }, { "caveTone", "TONE", "Left: muffled. Right: bright and splashy." }, { "caveLevel", "LEVEL", "How loud the cave is" },
                           { "smashPump", "PUMP", "How quickly it swells back up between hits" }, { "smashGrit", "GRIT", "Distortion on the flattened copy" }, { "smashLevel", "LEVEL", "How loud the flattened copy is" }, { "amount", "AMOUNT", "How much of what the kit is played through" } })
        addChildComponent (effects.add (new Ctl (*this, s.id, s.label, s.tip)));
    for (juce::Component* c : std::initializer_list<juce::Component*> { &wave, &note, &also, &armThrough, &through, &channel, &time, &reverse, &limit, &lock, &mute, &solo, &match, &load, &roll, &save, &folder, &shuffle, &undo, &prev, &next, &skin, &build, &more, &kit }) addChildComponent (c);
    match.attach (*proc.apvts.getParameter ("match")); match.setTooltip (matchTip);
    limit.attach (*proc.apvts.getParameter ("limit")); limit.setTooltip ("Rounds off peaks so the kit can't clip"); reverse.setTooltip ("Play it backwards"); lock.setTooltip ("Keep this arm as it is when SHUFFLE or another kit comes along");
    wave.onBrowse = [this] (bool m) { board.browse (proc.chosen, m); };
    load.onClick = [this] { board.browse (proc.chosen, false); }; load.setTooltip ("Find a sample for this arm. Choose several to get variations.");
    roll.onClick = [this] { board.reroll (proc.chosen); }; roll.setTooltip ("Something else for this arm, from your folder");
    shuffle.onClick = [this] { board.reroll (-1); }; shuffle.setTooltip ("A whole new kit from your folder. Locked arms keep what they have.");
    save.onClick = [this] { board.askToSave(); }; undo.onClick = [this] { proc.goBack(); }; folder.onClick = [this] { board.browseFolder(); };
    prev.onClick = [this] { board.turnKit (-1); }; next.onClick = [this] { board.turnKit (1); }; prev.setTitle ("Previous kit"); next.setTitle ("Next kit");
    kit.menu = [this] { return board.kitMenu(); }; kit.setTitle ("Kit");
    skin.onClick = [this] { board.show (board.skinMenu(), skin); }; skin.setTooltip ("Change how Octo Punch looks");
    build.onClick = [this] { board.build (true); }; build.setTooltip ("Put a kit together: sounds from your folder and out of other kits");
    more.onClick = [this] { board.show (board.kitMenu(), more); }; more.setTooltip ("Open, export and everything else");
}
juce::TextButton& SkinView::tab (const String& name, const String& tip, int to)
{
    auto* t = tabs.add (new juce::TextButton (name)); addAndMakeVisible (t); t->setTooltip (tip); t->onClick = [this, to] { turnTo (to); }; return *t;
}
void SkinView::turnTo (int to)
{
    page = to; for (auto* c : getChildren()) if (! tabs.contains (dynamic_cast<juce::TextButton*> (c))) c->setVisible (false);
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == page, juce::dontSendNotification);
    layOut(); look_(); repaint();
}
void SkinView::look_()
{
    const int a = proc.chosen;
    if (a != chosenSeen)
    {
        chosenSeen = a; const auto id = [a] (const char* s) { return OctoPunchProcessor::armId (a, s); }; wave.start();
        for (int i = 0; i < knobs.size(); ++i) { knobs[i]->arm = a; knobs[i]->attach (id (armSpecs()[(size_t) i].id)); } for (int i = 0; i < pickers.size(); ++i) pickers[i]->attach (id (armChoices()[(size_t) i].id));
        armThrough.attach (id ("through")); for (auto [s, n] : { std::pair { &reverse, "reverse" }, { &lock, "lock" }, { &mute, "mute" }, { &solo, "solo" } }) s->attach (*proc.apvts.getParameter (id (n)));
        chosenChanged(); repaint(); wave.repaint();
    }
    if (const int s = proc.soundsChanged.load(); s != soundsSeen) { soundsSeen = s; wave.repaint(); repaint(); }
    if (kit.getText() != proc.kitName()) kit.setText (proc.kitName(), juce::dontSendNotification);
    undo.setEnabled (proc.canGoBack());
    const auto f = proc.crateFolder(); folder.setTooltip (f.isDirectory() ? "Digging in " + f.getFullPathName() + ". Click for another folder." : String ("Choose a folder of samples for SHUFFLE to dig through"));
    if (wave.isVisible()) wave.look_(); if (note.isVisible()) { note.show(); also.show(); }
    armThrough.show(); through.show();
    for (int k = 0; k < macros.size(); ++k)
    {
        auto& p = *proc.apvts.getParameter (OctoPunchProcessor::macroIds()[(size_t) k]); const float n = p.convertTo0to1 (proc.macroNow (k)), g = std::abs (n - p.getValue()) > 0.004f ? n : -1;
        if (std::abs (macros[k]->ghost - g) > 0.002f) { macros[k]->ghost = g; macros[k]->slider.repaint(); }
    }
}
