#include "Builder.h"
#include "PluginEditor.h"
using namespace look; using juce::String;

static String bare (const String& n) { const auto e = n.fromLastOccurrenceOf (".", false, false); return n.contains (".") && e.length() <= 4 ? n.upToLastOccurrenceOf (".", false, false) : n; }
static constexpr int kLeft = 436, kTop = 96, kRow = 53, kTile = 66;

juce::var Builder::pack (Load l) { return juce::Array<juce::var> { "octo-punch", (int) l.from, l.a, l.b }; }
bool Builder::unpack (const juce::var& v, Load& l)
{
    if (! v.isArray() || v.size() != 4 || v[0].toString() != "octo-punch") return false;
    l.from = (int) v[1] == 0 ? Load::list : (int) v[1] == 1 ? Load::arm : Load::spare; l.a = v[2]; l.b = v[3]; return true;
}

Builder::Builder (Board& x) : board (x), proc (x.proc)
{
    setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Kit builder"); setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    for (auto [e, title, most] : { std::tuple { &name, "Kit name", 60 }, { &about, "About this kit", 400 }, { &search, "Search", 60 } })
    { addAndMakeVisible (e); e->setTitle (title); e->setInputRestrictions (most); e->setSelectAllWhenFocused (true); e->setJustification (juce::Justification::centredLeft); e->onEscapeKey = [this] { grabKeyboardFocus(); }; }
    name.onReturnKey = [this] { save (false); }; about.onFocusLost = [this] { proc.describe (about.getText().trim()); }; about.onReturnKey = [this] { proc.describe (about.getText().trim()); grabKeyboardFocus(); };
    search.onTextChange = [this] { filter(); }; search.onReturnKey = [this] { if (! shown.empty()) { sounds.selectRow (0); sounds.grabKeyboardFocus(); } };
    addAndMakeVisible (from); from.setTitle ("Where from"); from.setTooltip ("Your folder of samples, or the sounds inside another kit"); from.menu = [this] { return places(); };
    addAndMakeVisible (sounds); sounds.setModel (this); sounds.setRowHeight (25); sounds.setMultipleSelectionEnabled (true);
    for (int i = 0; i < octo::kDrums; ++i) addAndMakeVisible (rows.add (new Row (*this, i))); addAndMakeVisible (aside);
    const auto button = [this] (juce::TextButton& b, const char* tip, std::function<void()> f) { addAndMakeVisible (b); b.setTooltip (tip); b.onClick = std::move (f); };
    button (fits, "Only show sounds that suit the chosen drum", [this] { filter(); }); fits.setClickingTogglesState (true);
    button (put, "Give what's selected to the chosen drum. Return does the same.", [this] { add (proc.chosen); });
    button (chop, "Cut what's selected into slices, one for each hit, and deal them to the drums", [this] { const int i = sounds.getSelectedRow(); if (! juce::isPositiveAndBelow (i, (int) shown.size())) return; if (const auto& f = shown[(size_t) i]; f.sample != nullptr) board.chopper.open (f.sample); else board.chopper.open (f.file); });
    button (fresh, "Start again with nothing. UNDO brings it back.", [this] { proc.emptyKit(); });
    button (import, "Open a kit file, from here, The Breakery, DOWNBEAT or anything else that writes them", [this] { board.browseKit(); });
    button (keep, "Keep this kit, with its samples", [this] { save (false); });
    button (share, "One file with everything in it, for The Breakery, DOWNBEAT or somebody else", [this] { save (true); });
    button (undo, "Back a step: knobs as well as sounds", [this] { proc.goBack(); }); button (done, "Back to the drummer", [this] { close(); });
    setVisible (false);
}
void Builder::lookAndFeelChanged()
{
    const auto& p = paintOf (*this); sounds.setColour (juce::ListBox::backgroundColourId, p.well); sounds.setColour (juce::ListBox::outlineColourId, p.edge); sounds.setOutlineThickness (juce::roundToInt (p.line));
    for (auto* e : { &name, &about, &search })
    {
        e->setColour (juce::TextEditor::backgroundColourId, p.well); e->setColour (juce::TextEditor::outlineColourId, p.label.withAlpha (0.6f)); e->setColour (juce::TextEditor::focusedOutlineColourId, p.handle); e->setColour (juce::CaretComponent::caretColourId, p.wellWords);
        e->setColour (juce::TextEditor::textColourId, p.wellWords); e->applyColourToAllText (p.wellWords); e->applyFontToAllText (wordsOf (*this, e == &name ? 19.0f : 16.0f, e == &name));
        e->setTextToShowWhenEmpty (e == &name ? "What's this kit called?" : e == &about ? "Anything worth knowing about it. It goes with the kit." : "Search", p.wellWords.withAlpha (0.55f));
    }
}
void Builder::open()
{
    setVisible (true); toFront (false); lookAndFeelChanged(); soundsSeen = chosenSeen = -1; nameWas = String::charToString (1);
    if (source == folder) browseFolder();
    look_(); if (isShowing()) sounds.grabKeyboardFocus();
}
void Builder::close() { proc.describe (about.getText().trim()); proc.audition (nullptr); setVisible (false); if (board.isShowing()) board.grabKeyboardFocus(); }

void Builder::resized()
{
    const int right = getWidth() - 14; int x = right;
    const auto along = [&] (juce::Component& c, int w) { x -= w; c.setBounds (x, 14, w, 34); x -= 6; };
    along (done, 70); along (undo, 64); along (share, 80); along (keep, 62); along (import, 80); along (fresh, 56); name.setBounds (kLeft - 146, 14, x - kLeft + 146 - 4, 34); about.setBounds (kLeft - 146, 56, right - kLeft + 146, 30);
    from.setBounds (14, kTop, 256, 32); fits.setBounds (276, kTop, 146, 32); search.setBounds (14, kTop + 38, 408, 30);
    sounds.setBounds (14, kTop + 74, 408, 546); put.setBounds (14, kTop + 626, 322, 34); chop.setBounds (342, kTop + 626, 80, 34);
    for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (kLeft, kTop + i * kRow, right - kLeft, kRow - 3);
    aside.setBounds (kLeft, kTop + octo::kDrums * kRow + 17, right - kLeft, 114);
}
void Builder::paint (juce::Graphics& g)
{
    const auto& p = paintOf (*this); const bool dark = p.label.getPerceivedBrightness() > 0.5f; g.fillAll (dark ? p.words.interpolatedWith (juce::Colours::black, 0.25f) : p.face);
    g.setColour (p.label); g.setFont (wordsOf (*this, 30, true)); g.drawFittedText ("KIT BUILDER", 14, 12, 260, 38, juce::Justification::centredLeft, 1, 0.7f);
    g.setFont (wordsOf (*this, 15, true)); g.drawText ("ABOUT", 14, 56, 266, 30, juce::Justification::centredLeft); g.setFont (wordsOf (*this, 14, true));
    g.drawText ("SPARE: IN THE KIT, BUT NOBODY PLAYS THEM", aside.getX(), aside.getY() - 18, aside.getWidth(), 16, juce::Justification::centredLeft);
    const int n = (int) shown.size(); const auto left = source == folder && ! proc.crateFolder().isDirectory() ? String ("Choose a folder of samples to start with")
        : source == folder && proc.crate.digging() ? String ("Digging...") : String (n) + (n == 1 ? " sound. " : " sounds. ") + "Click to hear, drag to a drum.";
    g.setFont (wordsOf (*this, 15)); g.drawFittedText (left, 14, getHeight() - 36, 408, 24, juce::Justification::centredLeft, 1, 0.8f);
    if (news.isNotEmpty()) { g.setFont (wordsOf (*this, 16, true)); g.drawFittedText (news, kLeft, getHeight() - 36, getWidth() - kLeft - 14, 24, juce::Justification::centredLeft, 1, 0.7f); }
}

// ---------- where sounds come from ----------
juce::PopupMenu Builder::places()
{
    juce::PopupMenu m; const auto f = proc.crateFolder();
    m.addSectionHeader ("Your folder"); if (f.isDirectory()) m.addItem (f.getFileName(), true, source == folder, [this] { browseFolder(); });
    m.addItem ("Choose a folder...", [this] { board.pickFolder ([this] (const juce::File& d) { proc.openCrate (d); browseFolder(); }); });
    m.addSectionHeader ("Inside a kit"); for (const auto& n : proc.savedKits()) m.addItem (n, true, source == kit && n == sourceName, [this, n] { browse (OctoPunchProcessor::kitFile (n)); });
    const auto& made = octo::factoryKitNames(); for (int i = 0; i < made.size(); ++i) m.addItem (made[i], true, source == kit && made[i] == sourceName, [this, i] { browseFactory (i); });
    m.addItem ("Another kit file...", [this] { board.pickKit ([this] (const juce::File& k) { browse (k); }); });
    return m;
}
void Builder::browseFolder()
{
    source = folder; ++asked; const auto f = proc.crateFolder(); if (f.isDirectory() && proc.crate.folder() != f) proc.openCrate (f);
    sourceName = f.isDirectory() ? f.getFileName() : String ("Choose a folder"); crateSize = -1; all.clear(); filter(); look_();
}
void Builder::browse (const juce::File& f)
{
    const int ticket = ++asked; juce::Component::SafePointer<Builder> me (this);
    proc.lookInside (f, [me, ticket] (std::shared_ptr<octo::Kit> k, const String& why) { if (me == nullptr || ticket != me->asked) return; if (k == nullptr) me->proc.say (why); else me->fromKit (*k); });
}
void Builder::browseFactory (int i) { ++asked; auto k = octo::factoryKit (i); k.name = octo::factoryKitNames()[i]; fromKit (k); }
void Builder::fromKit (const octo::Kit& k)
{
    source = kit; sourceName = k.name; all.clear();
    for (size_t i = 0; i < octo::kDrums; ++i) if (const auto t = k.slots[i].takes) for (auto* s : t->list) all.push_back ({ s->name, octo::arms()[i].name, octo::kindFor ((int) i), {}, s });
    if (k.baggage != nullptr) for (const auto& x : k.baggage->spares) for (auto* s : x.takes->list) all.push_back ({ s->name, x.name(), octo::kindNamed (s->name), {}, s });
    filter(); look_();
}
void Builder::filter()
{
    const auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", ""); shown.clear();
    for (const auto& f : all)
    {
        if (fits.getToggleState() && ! octo::suits (f.kind, proc.chosen)) continue;
        const auto text = (f.name + " " + f.note).toLowerCase(); if (std::all_of (words.begin(), words.end(), [&] (const String& w) { return text.contains (w); })) shown.push_back (f);
    }
    heard = -1; sounds.deselectAllRows(); sounds.updateContent(); sounds.repaint(); repaint();
}
void Builder::hear (const Found& f) { if (f.sample != nullptr) proc.audition (f.sample); else proc.auditionFile (f.file); }

// ---------- the list ----------
void Builder::paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool on)
{
    if (! juce::isPositiveAndBelow (i, (int) shown.size())) return;
    const auto& p = paintOf (*this); const auto& f = shown[(size_t) i];
    if (on) { g.setColour (p.faceOn); g.fillRect (0, 0, w, h - 1); }
    g.setColour (on ? p.words : p.wellWords); g.setFont (wordsOf (*this, 15)); g.drawFittedText (bare (f.name), 10, 0, w - 170, h, juce::Justification::centredLeft, 1, 0.75f);
    g.setColour ((on ? p.words : p.wellWords).withAlpha (0.7f)); g.setFont (wordsOf (*this, 13)); g.drawFittedText (f.note, w - 156, 0, 146, h, juce::Justification::centredRight, 1, 0.75f);
}
void Builder::selectedRowsChanged (int last) { put.setEnabled (sounds.getNumSelectedRows() > 0); chop.setEnabled (sounds.getNumSelectedRows() == 1); if (juce::isPositiveAndBelow (last, (int) shown.size()) && sounds.isRowSelected (last)) { heard = last; hear (shown[(size_t) last]); } }
void Builder::listBoxItemClicked (int i, const juce::MouseEvent& e) { if (i == heard && e.getNumberOfClicks() == 1 && juce::isPositiveAndBelow (i, (int) shown.size()) && ! proc.engine.audition.playing()) hear (shown[(size_t) i]); }
void Builder::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { add (proc.chosen); }
void Builder::returnKeyPressed (int) { add (proc.chosen); }
bool Builder::keyPressed (const juce::KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (c >= '0' && c <= '9') { const int i = (c - '0' + 9) % 10; board.choose (i); proc.engine.tap (i, 0.9f); return true; }
    if (k == juce::KeyPress::spaceKey) { if (juce::isPositiveAndBelow (heard, (int) shown.size())) hear (shown[(size_t) heard]); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.goBack(); return true; }
    return false;
}

// ---------- putting things in ----------
void Builder::add (int arm, int at)
{
    std::vector<Found> picked; const auto on = sounds.getSelectedRows(); for (int i = 0; i < on.size(); ++i) if (juce::isPositiveAndBelow (on[i], (int) shown.size())) picked.push_back (shown[(size_t) on[i]]);
    place (picked, arm, at);
}
void Builder::place (const std::vector<Found>& what, int arm, int at)
{
    if (what.empty()) return;
    board.choose (arm);
    if (what.front().sample != nullptr) { OctoPunchProcessor::Sounds s; for (const auto& f : what) s.add (f.sample); proc.place (arm, s, at); return; }
    juce::Array<juce::File> files; for (const auto& f : what) files.add (f.file); proc.load (arm, files, true, at);
}
void Builder::drop (const Load& l, int arm, int at)
{
    board.choose (arm);
    if (l.from == Load::list) add (arm, at); else if (l.from == Load::arm) proc.moveTake (l.a, l.b, arm, at); else proc.takeBack (l.a, l.b, arm, at);
}
void Builder::filesDropped (const juce::StringArray& s, int, int) { proc.loadHeap (asFiles (s)); }

void Builder::save (bool toShare)
{
    proc.describe (about.getText().trim());
    const auto n = octo::KitFile::tidyName (name.getText());
    if (n.isEmpty()) { proc.say ("Give it a name first."); name.grabKeyboardFocus(); return; }
    if (toShare) { board.exportKit (n); return; }
    if (octo::factoryKitNames().contains (n)) { proc.say (n + " is one of ours. Call yours something else."); name.grabKeyboardFocus(); return; }
    const auto f = OctoPunchProcessor::kitFile (n); const auto go = [this, f, n] (const String&) { proc.saveKit (f, n); };
    if (f.existsAsFile() && n != proc.kitName()) board.asker.ask ("You have a kit called " + n + " already. Replace it?", "REPLACE", go); else go ({});
}

void Builder::look_()
{
    if (source == folder)
    {
        const bool busy = proc.crate.digging(); const int size = proc.crate.size(); const auto path = proc.crate.folder().getFullPathName();
        if (busy != crateBusy || size != crateSize || path != cratePath)
        {
            crateBusy = busy; crateSize = size; cratePath = path; const auto root = proc.crate.folder(); sourceName = proc.crateFolder().isDirectory() ? proc.crateFolder().getFileName() : String ("Choose a folder");
            all.clear(); for (const auto& [f, k] : proc.crate.everything()) { const auto up = f.getParentDirectory(); all.push_back ({ f.getFileName(), up == root ? String (octo::kindName (k)) : up.getFileName(), k, f, nullptr }); }
            filter();
        }
    }
    if (from.getText() != sourceName) from.setText (sourceName, juce::dontSendNotification);
    if (const int c = proc.chosen; c != chosenSeen) { chosenSeen = c; fits.setButtonText ("FITS " + String (octo::arms()[(size_t) c].name)); put.setButtonText ("ADD TO " + String (octo::arms()[(size_t) c].name)); for (auto* r : rows) r->repaint(); if (fits.getToggleState()) filter(); }
    if (const int s = proc.soundsChanged; s != soundsSeen) { soundsSeen = s; for (auto* r : rows) r->repaint(); aside.repaint(); }
    if (const auto n = proc.kitName(); n != nameWas) { nameWas = n; name.setText (octo::factoryKitNames().contains (n) || n == "Empty" ? String() : n, false); }
    if (const auto d = proc.baggage()->description; d != aboutWas) { aboutWas = d; about.setText (d, false); }
    if (const int n = proc.newsCount; n != newsSeen) { newsSeen = n; news = proc.news(); newsAt = juce::Time::getMillisecondCounter(); repaint (0, getHeight() - 40, getWidth(), 40); }
    else if (news.isNotEmpty() && juce::Time::getMillisecondCounter() - newsAt > 6000) { news.clear(); repaint (0, getHeight() - 40, getWidth(), 40); }
    undo.setEnabled (proc.canGoBack()); put.setEnabled (sounds.getNumSelectedRows() > 0); chop.setEnabled (sounds.getNumSelectedRows() == 1);
    for (auto* r : rows)
    {
        const auto& e = proc.engine.seen[(size_t) r->arm]; if (const auto h = e.hits.load(); h != r->hits) { r->hits = h; r->lit = 6; r->repaint(); } else if (r->lit > 0 && --r->lit == 0) r->repaint();
        const int pick = juce::roundToInt (proc.value (r->arm, "pick")); if ((int) r->getProperties().getWithDefault ("pick", -1) != pick) { r->getProperties().set ("pick", pick); r->repaint(); }
    }
}

// ---------- a sound, small ----------
static void drawSound (juce::Graphics& g, const juce::Component& c, juce::Rectangle<int> area, const octo::Sample& s, juce::Colour colour, bool bright, const String& tag)
{
    const auto& p = paintOf (c); const auto r = area.toFloat().reduced (1.5f); g.setColour (bright ? p.wellLit : p.well); g.fillRoundedRectangle (r, p.round);
    const auto wave = r.reduced (5, 0).withTrimmedLeft (tag.isNotEmpty() && tag.length() < 3 ? 9.0f : 0.0f).withTrimmedTop (tag.length() < 3 ? 4.0f : 14.0f).withTrimmedBottom (15); const int n = (int) s.shape.size(), columns = (int) wave.getWidth() / 2; float peak = 0.05f; for (const auto& v : s.shape) peak = juce::jmax (peak, v.getEnd(), -v.getStart());
    g.setColour (colour.interpolatedWith (p.wellWords, bright ? 0.5f : 0.15f));
    for (int k = 0; k < columns && n > 0; ++k) { float v = 0; for (int q = k * n / columns; q < juce::jmax (k * n / columns + 1, (k + 1) * n / columns) && q < n; ++q) v = juce::jmax (v, s.shape[(size_t) q].getEnd(), -s.shape[(size_t) q].getStart()); const float h = 1 + (wave.getHeight() - 1) * v / peak; g.fillRect (wave.getX() + (float) k * 2, wave.getCentreY() - h / 2, 1.5f, h); }
    g.setColour (p.wellWords); g.setFont (wordsOf (c, 11.5f)); g.drawFittedText (s.missing() ? String ("missing") : bare (s.name), area.reduced (5, 2).removeFromBottom (14), juce::Justification::centredLeft, 1, 0.65f);
    if (tag.isNotEmpty()) { g.setFont (wordsOf (c, 11.5f, true)); g.drawFittedText (tag, area.reduced (5, 2).removeFromTop (13).withTrimmedRight (14), juce::Justification::centredLeft, 1, 0.7f); }
    const auto x = area.withTrimmedLeft (area.getWidth() - 17).withHeight (17).toFloat().reduced (5.5f); g.setColour (p.wellWords.withAlpha (0.8f)); g.drawLine ({ x.getTopLeft(), x.getBottomRight() }, 1.8f); g.drawLine ({ x.getTopRight(), x.getBottomLeft() }, 1.8f);
    g.setColour (p.edge); g.drawRoundedRectangle (r, p.round, p.line);
}

// ---------- a drum ----------
Builder::Row::Row (Builder& x, int a) : b (x), arm (a) { setTitle (octo::arms()[(size_t) a].name); }
juce::Rectangle<int> Builder::Row::tile (int i) const { return { 112 + i * (kTile + 3), 2, kTile, getHeight() - 4 }; }
int Builder::Row::slotAt (juce::Point<int> p) const { for (int i = 0; i < octo::kMaxTakes; ++i) if (p.x >= tile (i).getX() - 2 && p.x < tile (i).getRight() + 1) return i; return p.x < 112 ? octo::kMaxTakes - 1 : -1; }
void Builder::Row::paint (juce::Graphics& g)
{
    const auto& p = paintOf (*this); const bool on = b.proc.chosen == arm; const auto col = armOf (*this, arm); const auto t = b.proc.takes (arm); const int n = t == nullptr ? 0 : t->list.size();
    const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (on ? p.faceOn : p.chipMore); g.fillRoundedRectangle (r, p.round); g.setColour (p.edge); g.drawRoundedRectangle (r, p.round, on ? p.line + 1 : p.line);
    const auto tab = juce::Rectangle<float> (6, 5, 100, 24); const auto lit_ = lit > 0 ? col.interpolatedWith (juce::Colours::white, 0.5f) : col; g.setColour (lit_); g.fillRoundedRectangle (tab, p.round); g.setColour (p.edge); g.drawRoundedRectangle (tab, p.round, p.line);
    g.setColour (lit_.getPerceivedBrightness() > 0.55f ? ink : juce::Colours::white); g.setFont (wordsOf (*this, 17, true)); g.drawText (octo::arms()[(size_t) arm].name, tab.reduced (8, 0), juce::Justification::centredLeft);
    static constexpr const char* how[] { "IN TURN", "RANDOM", "BY VELOCITY" };
    if (n > 1) { g.setColour (on ? p.words : p.chipMoreWords); g.setFont (wordsOf (*this, 13, true)); g.drawFittedText (how[(size_t) juce::jlimit (0, 2, juce::roundToInt (b.proc.value (arm, "pick")))], picks(), juce::Justification::centredLeft, 1, 0.8f); }
    for (int i = 0; i < octo::kMaxTakes; ++i)
    {
        const auto a = tile (i);
        if (i < n) drawSound (g, *this, a, *t->list[i], col, lit > 0 && b.proc.engine.seen[(size_t) arm].take == i, String (i + 1));
        else { g.setColour ((on ? p.words : p.chipMoreWords).withAlpha (0.28f)); g.drawRoundedRectangle (a.toFloat().reduced (3), p.round, 1.3f); }
    }
    if (aim >= 0) { const auto a = tile (juce::jmin (aim, n, octo::kMaxTakes - 1)).toFloat(); g.setColour (p.alarm); if (aim < n) g.fillRect (a.getX() - 3.5f, a.getY(), 5.0f, a.getHeight()); else g.drawRoundedRectangle (a.reduced (2), p.round, 3); }
}
String Builder::Row::getTooltip()
{
    const auto p = getMouseXYRelative(); const auto t = b.proc.takes (arm); const int i = slotAt (p), n = t == nullptr ? 0 : t->list.size();
    if (p.x < 112) return n > 1 && picks().contains (p) ? "How it chooses between them. Click to change." : "Click to hit it";
    if (i >= 0 && i < n) return cross (i).contains (p) ? String ("Take it out") : t->list[i]->name + ". Drag it to another drum, or along to change the order.";
    return "Drag a sound here";
}
void Builder::Row::mouseDown (const juce::MouseEvent& e)
{
    dragging = false; b.board.choose (arm); b.grabKeyboardFocus(); const auto t = b.proc.takes (arm); const int n = t == nullptr ? 0 : t->list.size(), i = e.x < 112 ? -1 : slotAt (e.getPosition());
    if (e.mods.isPopupMenu()) { b.board.show (b.board.armMenu (arm), *this); return; }
    if (n > 1 && picks().contains (e.getPosition())) { b.proc.set (arm, "pick", (float) ((juce::roundToInt (b.proc.value (arm, "pick")) + 1) % 3)); return; }
    if (i >= 0 && i < n) { if (! cross (i).contains (e.getPosition())) b.proc.engine.tap (arm, 0.85f, i); } else b.proc.engine.tap (arm, 0.85f);
}
void Builder::Row::mouseDrag (const juce::MouseEvent& e)
{
    const auto t = b.proc.takes (arm); const auto at = e.getMouseDownPosition(); const int i = at.x < 112 ? -1 : slotAt (at);
    if (dragging || e.getDistanceFromDragStart() < 6 || t == nullptr || i < 0 || i >= t->list.size()) return;
    dragging = true; b.startDragging (pack ({ Load::arm, arm, i }), this, juce::ScaledImage (createComponentSnapshot (tile (i))));
}
void Builder::Row::mouseUp (const juce::MouseEvent& e)
{
    const auto t = b.proc.takes (arm); const int i = slotAt (e.getMouseDownPosition());
    if (! dragging && ! e.mods.isPopupMenu() && t != nullptr && e.getMouseDownX() >= 112 && i >= 0 && i < t->list.size() && cross (i).contains (e.getPosition()) && cross (i).contains (e.getMouseDownPosition())) b.proc.removeTake (arm, i);
    dragging = false;
}
void Builder::Row::itemDropped (const SourceDetails& d)
{
    const int at = d.localPosition.x < 112 ? -1 : slotAt (d.localPosition); over (-1); Load l; if (unpack (d.description, l)) b.drop (l, arm, at);
}
void Builder::Row::filesDropped (const juce::StringArray& s, int x, int y)
{
    const int at = x < 112 ? -1 : slotAt ({ x, y }); over (-1); b.board.choose (arm); const auto f = asFiles (s); if (anySound (f)) b.proc.load (arm, f, true, at); else b.proc.loadHeap (f);
}

// ---------- whatever is left over ----------
std::vector<Builder::Aside::Tile> Builder::Aside::tiles() const
{
    std::vector<Tile> out; const auto bag = b.proc.baggage(); const int across = juce::jmax (1, (getWidth() - 8) / (kTile + 4)); int n = 0;
    for (size_t i = 0; i < bag->spares.size(); ++i) for (int s = 0; s < bag->spares[i].takes->list.size(); ++s, ++n) out.push_back ({ (int) i, s, { 6 + (n % across) * (kTile + 4), 5 + (n / across) * 53 - scroll, kTile, 50 } });
    return out;
}
const Builder::Aside::Tile* Builder::Aside::at (juce::Point<int> p, std::vector<Tile>& t) const { for (const auto& x : t) if (x.r.contains (p)) return &x; return nullptr; }
void Builder::Aside::paint (juce::Graphics& g)
{
    const auto& p = paintOf (*this); const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (aim ? p.wellLit : p.chipMore); g.fillRoundedRectangle (r, p.round); g.setColour (p.edge); g.drawRoundedRectangle (r, p.round, p.line);
    const auto bag = b.proc.baggage(); const auto all = tiles();
    if (all.empty()) { g.setColour (p.chipMoreWords.withAlpha (0.8f)); g.setFont (wordsOf (*this, 15)); g.drawFittedText ("Kits from elsewhere can have more drums than there are here. The extra ones wait here, and stay in the kit.\nDrag a sound here to put it to one side.", getLocalBounds().reduced (20, 8), juce::Justification::centred, 3); return; }
    g.reduceClipRegion (getLocalBounds().reduced (3));
    for (const auto& t : all) drawSound (g, *this, t.r, *bag->spares[(size_t) t.spare].takes->list[t.sound], p.handle, false, bag->spares[(size_t) t.spare].name());
}
void Builder::Aside::mouseDown (const juce::MouseEvent& e)
{
    dragging = false; b.grabKeyboardFocus(); auto all = tiles(); const auto* t = at (e.getPosition(), all); if (t == nullptr) return;
    if (t->r.withTrimmedLeft (t->r.getWidth() - 17).withHeight (17).contains (e.getPosition())) { b.proc.dropSpare (t->spare, t->sound); return; }
    b.proc.audition (b.proc.baggage()->spares[(size_t) t->spare].takes->list[t->sound]);
}
void Builder::Aside::mouseDoubleClick (const juce::MouseEvent& e) { auto all = tiles(); if (const auto* t = at (e.getPosition(), all); t != nullptr && e.getPosition().x < t->r.getRight() - 17) b.proc.takeBack (t->spare, t->sound, b.proc.chosen); }
void Builder::Aside::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    auto all = tiles(); if (const auto* t = at (e.getMouseDownPosition(), all)) { dragging = true; b.startDragging (pack ({ Load::spare, t->spare, t->sound }), this, juce::ScaledImage (createComponentSnapshot (t->r.getIntersection (getLocalBounds())))); }
}
void Builder::Aside::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int was = scroll; scroll = 0; const auto all = tiles(); const int most = all.empty() ? 0 : juce::jmax (0, all.back().r.getBottom() + 5 - getHeight());
    scroll = juce::jlimit (0, most, was - juce::roundToInt (w.deltaY * 160)); if (scroll != was) repaint();
}
String Builder::Aside::getTooltip()
{
    auto all = tiles(); const auto* t = at (getMouseXYRelative(), all); if (t == nullptr) return {};
    const auto bag = b.proc.baggage(); return bag->spares[(size_t) t->spare].takes->list[t->sound]->name + ". Click to hear it, drag it to a drum to play it.";
}
void Builder::Aside::itemDropped (const SourceDetails& d) { aim = false; Load l; if (unpack (d.description, l) && l.from == Load::arm) b.proc.setAside (l.a, l.b); repaint(); }
