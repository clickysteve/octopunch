#include "Chopper.h"
#include "PluginEditor.h"
using namespace look; using juce::String;

static String bare (const String& n) { const auto e = n.fromLastOccurrenceOf (".", false, false); return n.contains (".") && e.length() <= 4 ? n.upToLastOccurrenceOf (".", false, false) : n; }
static constexpr int kStrip = 30;       // the names under the picture

Chopper::Chopper (Board& b) : board (b), proc (b.proc)
{
    setOpaque (true); setWantsKeyboardFocus (true); setTitle ("Chop a break"); setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    addAndMakeVisible (picture);
    const auto button = [this] (juce::TextButton& t, const char* tip, std::function<void()> f) { addAndMakeVisible (t); t.setTooltip (tip); t.onClick = std::move (f); };
    button (atHits, "Cut wherever something is hit", [this] { byHits ((float) eager.getValue()); }); button (inPieces, "Cut into pieces of the same length", [this] { byPieces (number); });
    button (play, "Hear all of it. Space does the same.", [this] { hearAll(); });
    button (less, "Take away the cut before the chosen slice, so it joins the one before. Delete does the same.", [this] { removeCut (chosen); });
    button (go, "Give the slices to the drums. UNDO brings the old ones back.", [this] { chopIt(); }); button (cancel, "Leave the kit as it is", [this] { close(); });
    addAndMakeVisible (midi); midi.setTooltip ("The break's own rhythm, as MIDI for the chopped drums. Drag it to your DAW, or click to save it.");
    addAndMakeVisible (eager); eager.setTitle ("How many cuts"); eager.setTooltip ("Left: only the obvious hits. Right: every last ghost note."); eager.setRange (0, 1); eager.setValue (0.6, juce::dontSendNotification); eager.setDoubleClickReturnValue (true, 0.6); eager.onValueChange = [this] { byHits ((float) eager.getValue()); };
    addAndMakeVisible (count); count.setTitle ("Pieces"); count.setTooltip ("How many pieces to cut it into"); count.menu = [this] { juce::PopupMenu m; for (int n : { 4, 8, 12, 16, 24, 32, 64 }) m.addItem (String (n) + " pieces", true, evenly && n == number, [this, n] { byPieces (n); }); return m; };
    addAndMakeVisible (length); length.setTitle ("Bars"); length.setTooltip ("How long it is, so that the MIDI comes out at the right tempo");
    length.menu = [this] { juce::PopupMenu m; if (sample != nullptr) for (int n : { 1, 2, 3, 4, 6, 8, 12, 16, 32 }) m.addItem (String (n) + (n == 1 ? " bar, " : " bars, ") + String (octo::chop::bpm (*sample, n), 1) + " bpm", true, n == bars, [this, n] { setBars (n); }); return m; };
    for (int d = 0; d < octo::kDrums + 2; ++d) { auto* s = seats.add (new Seat (*this, d < octo::kDrums ? d : d == octo::kDrums ? octo::kSpareSlice : octo::kLeaveOut)); addAndMakeVisible (s); s->setTooltip (s->drum >= 0 ? "Give the chosen slice to this drum" : s->drum == octo::kSpareSlice ? "Keep the chosen slice with the kit, but don't play it" : "Forget the chosen slice"); s->onClick = [this, s] { give (chosen, s->drum); }; }
    for (auto* c : getChildren()) if (auto* t = dynamic_cast<juce::Button*> (c)) t->setWantsKeyboardFocus (true);
    setVisible (false);
}
String Chopper::title() const { return sample != nullptr ? bare (sample->name) : String(); }

// ---------- getting one ----------
void Chopper::waitFor (const String& name)
{
    ++ticket; sample = nullptr; pieces.clear(); cuts.clear(); hits.clear(); said.clear(); picture.columns.clear(); waiting = "Listening to " + bare (name) + "..."; open();
}
void Chopper::open (const juce::File& f) { waitFor (f.getFileName()); proc.takeApart (f, [me = SafePointer<Chopper> (this), t = ticket] (std::shared_ptr<octo::Break> b, const String& why) { if (me != nullptr) me->got (b, why, t); }); }
void Chopper::open (octo::Sample::Ptr s) { if (s == nullptr) return; waitFor (s->name); proc.takeApart (s, [me = SafePointer<Chopper> (this), t = ticket] (std::shared_ptr<octo::Break> b, const String& why) { if (me != nullptr) me->got (b, why, t); }); }
void Chopper::got (std::shared_ptr<octo::Break> b, const String& why, int t)
{
    if (t != ticket) return;
    if (b == nullptr) { waiting = why; repaint(); return; }
    waiting.clear(); sample = b->sample; hits = b->hits; bars = octo::chop::bars (*sample); chosen = 0; picture.show (0, sample->length());
    if (hits.size() < 2) byPieces (16); else byHits ((float) eager.getValue());        // nothing to go by
    repaint();
}
void Chopper::open() { setVisible (true); toFront (false); lookAndFeelChanged(); sorted(); if (isShowing()) grabKeyboardFocus(); }
void Chopper::close() { proc.audition (nullptr); whole = false; setVisible (false); if (auto* p = getParentComponent(); p != nullptr && p->isShowing()) { if (board.builder.isVisible()) board.builder.grabKeyboardFocus(); else board.grabKeyboardFocus(); } }
void Chopper::filesDropped (const juce::StringArray& s, int, int) { for (const auto& f : asFiles (s)) if (! f.isDirectory() && octo::Sample::looksReadable (f)) { open (f); return; } }

// ---------- cutting ----------
void Chopper::byHits (float e) { evenly = false; eager.setValue (e, juce::dontSendNotification); if (sample == nullptr) return; cuts = octo::chop::pick (hits, e); if (cuts.empty()) cuts.push_back (0); cutAgain(); }
void Chopper::byPieces (int n) { evenly = true; number = n; if (sample == nullptr) return; cuts = octo::chop::even (sample->length(), n); cutAgain(); }
void Chopper::setBars (int n) { bars = juce::jlimit (1, 64, n); sorted(); }
void Chopper::cutAgain() { if (sample == nullptr) return; pieces = octo::chop::slices (*sample, cuts); for (auto& p : pieces) if (const auto it = said.find (p.from); it != said.end()) p.drum = it->second; sorted(); }
void Chopper::sorted()
{
    chosen = juce::jlimit (0, juce::jmax (0, (int) pieces.size() - 1), chosen); dealt = octo::chop::deal (pieces); const bool on = sample != nullptr;
    for (auto* b : { &atHits, &inPieces }) b->setEnabled (true);        // or it wouldn't listen
    atHits.setToggleState (on && ! evenly, juce::dontSendNotification); inPieces.setToggleState (on && evenly, juce::dontSendNotification);
    count.setText (String (number) + " pieces", juce::dontSendNotification); length.setText (on ? String (bars) + (bars == 1 ? " bar, " : " bars, ") + String (octo::chop::bpm (*sample, bars), 1) + " bpm" : String(), juce::dontSendNotification);
    bool some = false; for (const auto& d : dealt.drums) some = some || ! d.empty();
    for (auto* c : std::initializer_list<juce::Component*> { &atHits, &inPieces, &eager, &count, &length, &play }) c->setEnabled (on);
    midi.setEnabled (some); go.setEnabled (some); less.setEnabled (chosen > 0 && pieces.size() > 1); for (auto* s : seats) s->setEnabled (! pieces.empty()); repaint();
}
int Chopper::addCut (int at)
{
    if (sample == nullptr || (int) cuts.size() >= octo::chop::kMost) return -1;
    const int room = (int) (sample->rate * 0.005); at = juce::jlimit (0, juce::jmax (0, sample->length() - room), at); for (int c : cuts) if (std::abs (c - at) < room) return -1;
    const auto it = cuts.insert (std::upper_bound (cuts.begin(), cuts.end(), at), at); chosen = (int) (it - cuts.begin()); cutAgain(); return chosen;
}
void Chopper::moveCut (int i, int at)
{
    if (sample == nullptr || ! juce::isPositiveAndBelow (i, (int) cuts.size())) return;
    const int room = (int) (sample->rate * 0.005), lo = i > 0 ? cuts[(size_t) i - 1] + room : 0, hi = (i + 1 < (int) cuts.size() ? cuts[(size_t) i + 1] : sample->length()) - room; if (hi < lo) return;
    auto& c = cuts[(size_t) i]; at = juce::jlimit (lo, hi, at); if (at == c) return;
    if (const auto it = said.find (c); it != said.end()) { const int d = it->second; said.erase (it); said[at] = d; } c = at; cutAgain();
}
void Chopper::removeCut (int i) { if (cuts.size() < 2 || i < 1 || i >= (int) cuts.size()) return; said.erase (cuts[(size_t) i]); cuts.erase (cuts.begin() + i); chosen = i - 1; cutAgain(); }
void Chopper::choose (int i, bool hear)
{
    if (! juce::isPositiveAndBelow (i, (int) pieces.size())) return; chosen = i; whole = false; sorted();
    if (hear) { const auto& p = pieces[(size_t) i]; const float n = (float) sample->length(); proc.audition (sample->with ({ (float) p.from / n, (float) p.to / n, 0, 0 })); }
}
void Chopper::give (int i, int drum) { if (! juce::isPositiveAndBelow (i, (int) pieces.size())) return; said[pieces[(size_t) i].from] = drum; pieces[(size_t) i].drum = drum; sorted(); }
void Chopper::hearAll() { if (sample == nullptr) return; const bool stop = whole && proc.engine.audition.playing(); whole = ! stop; proc.audition (stop ? octo::Sample::Ptr() : sample); }
void Chopper::chopIt() { if (sample == nullptr || ! go.isEnabled()) return; proc.chopUp (sample, pieces); close(); }

// ---------- its rhythm ----------
juce::MidiFile Chopper::rhythm() const
{
    std::array<int, octo::kDrums> notes; for (int i = 0; i < octo::kDrums; ++i) { const int n = juce::roundToInt (proc.value (i, "note")); notes[(size_t) i] = n >= 0 ? n : juce::roundToInt (proc.value (i, "also")); }
    return octo::chop::rhythm (*sample, pieces, dealt, bars, notes);
}
bool Chopper::write (const juce::File& f) const
{
    if (sample == nullptr || f.getParentDirectory().createDirectory().failed()) return false;
    juce::MemoryOutputStream m; return rhythm().writeTo (m) && f.replaceWithData (m.getData(), m.getDataSize());
}
void Chopper::Rhythm::mouseDrag (const juce::MouseEvent& e)
{
    if (gone || ! isEnabled() || e.getDistanceFromDragStart() < 6) return;
    gone = true; setState (buttonNormal); const auto n = octo::KitFile::tidyName (o.title()); const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Octo Punch").getChildFile ((n.isEmpty() ? String ("Break") : n) + ".mid");
    if (o.write (f)) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this); else o.proc.say ("Couldn't write the MIDI.");
}
void Chopper::Rhythm::clicked()
{
    if (gone) return; const auto n = octo::KitFile::tidyName (o.title());
    o.board.pickMidi ((n.isEmpty() ? String ("Break") : n) + ".mid", [me = SafePointer<Chopper> (&o)] (const juce::File& f) { if (me != nullptr) me->proc.say (me->write (f) ? "Saved " + f.getFileName() + "." : "Couldn't save " + f.getFileName() + "."); });
}

// ---------- the window ----------
void Chopper::lookAndFeelChanged() { const auto& p = paintOf (*this); eager.setColour (juce::Slider::trackColourId, p.handle); eager.setColour (juce::Slider::thumbColourId, p.handle); eager.setColour (juce::Slider::backgroundColourId, p.label.withAlpha (0.3f)); }
void Chopper::resized()
{
    const int W = getWidth(); go.setBounds (W - 104, 14, 90, 34); cancel.setBounds (W - 186, 14, 76, 34); midi.setBounds (W - 268, 14, 76, 34); length.setBounds (W - 444, 14, 170, 34);
    picture.setBounds (14, 92, W - 28, 440);
    int x = 14; const auto along = [&] (juce::Component& c, int w) { c.setBounds (x, 546, w, 34); x += w + 8; };
    along (play, 80); x += 12; along (atHits, 124); along (eager, 250); x += 12; along (inPieces, 96); along (count, 120); less.setBounds (W - 94, 546, 80, 34);
    const int each = (W - 28 - 5 * 8) / 6; for (int i = 0; i < seats.size(); ++i) seats[i]->setBounds (14 + (i % 6) * (each + 8), 622 + (i / 6) * 66, each, 58);
}
void Chopper::paint (juce::Graphics& g)
{
    const auto& p = paintOf (*this); const bool dark = p.label.getPerceivedBrightness() > 0.5f; g.fillAll (dark ? p.words.interpolatedWith (juce::Colours::black, 0.25f) : p.face);
    g.setColour (p.label); g.setFont (wordsOf (*this, 30, true)); g.drawFittedText ("CHOP A BREAK", 14, 12, 300, 38, juce::Justification::centredLeft, 1, 0.7f);
    int used = 0; for (const auto& d : dealt.drums) used += d.empty() ? 0 : 1;
    g.setFont (wordsOf (*this, 16, true)); if (sample != nullptr) g.drawFittedText (bare (sample->name) + "   " + String (sample->seconds(), 2) + " s   " + String (pieces.size()) + (pieces.size() == 1 ? " slice on " : " slices on ") + String (used) + (used == 1 ? " drum" : " drums"), 14, 58, getWidth() - 28, 26, juce::Justification::centredLeft, 1, 0.7f);
    g.setFont (wordsOf (*this, 14, true)); if (! pieces.empty()) g.drawText ("SLICE " + String (chosen + 1) + " GOES TO", 14, 594, 400, 22, juce::Justification::centredLeft);
    g.setFont (wordsOf (*this, 15)); g.drawFittedText ("Click a slice to hear it, then a drum to give it to. Drag a line to move it, double-click to add one or take it away. Scroll to look closer.", 14, getHeight() - 38, getWidth() - 28, 26, juce::Justification::centredLeft, 1, 0.75f);
}
bool Chopper::keyPressed (const juce::KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (k == juce::KeyPress::spaceKey) { hearAll(); return true; }
    if (k == juce::KeyPress::returnKey) { chopIt(); return true; }
    if (k == juce::KeyPress::leftKey) { choose (chosen - 1, true); return true; } if (k == juce::KeyPress::rightKey) { choose (chosen + 1, true); return true; }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { removeCut (chosen); return true; }
    if (c >= '0' && c <= '9') { give (chosen, (c - '0' + 9) % 10); return true; }
    return k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0);       // not while the kit can't be seen
}
void Chopper::look_()
{
    const bool on = proc.engine.audition.playing(); if (! on) whole = false;
    const float x = on ? picture.xOf (proc.engine.audition.where() * (sample != nullptr ? sample->length() : 1)) : -1; if (x != picture.headWas) { picture.headWas = x; picture.repaint(); }
    if (const String s = whole ? "STOP" : "PLAY"; s != play.getButtonText()) play.setButtonText (s);
}

void Chopper::Seat::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = paintOf (*this); const bool ok = juce::isPositiveAndBelow (o.chosen, (int) o.pieces.size()), on = ok && o.pieces[(size_t) o.chosen].drum == drum; const auto r = getLocalBounds().toFloat().reduced (1.5f);
    const auto col = drum >= 0 ? armOf (*this, drum) : drum == octo::kSpareSlice ? p.chip : p.chipMore; g.setColour (over || down ? col.brighter (0.2f) : col); g.fillRoundedRectangle (r, p.round);
    g.setColour (on ? p.handle : p.edge); g.drawRoundedRectangle (r.reduced (on ? 1.5f : 0), p.round, on ? 5.0f : hasKeyboardFocus (true) ? p.line + 1 : p.line);
    int n = 0; for (const auto& s : o.pieces) n += s.drum == drum; const int most = drum >= 0 ? octo::kMaxTakes : 999; const bool locked = drum >= 0 && o.proc.value (drum, "lock") > 0.5f;
    g.setColour (col.getPerceivedBrightness() > 0.55f ? ink : juce::Colours::white); g.setFont (wordsOf (*this, 18, true)); g.drawFittedText (getName(), getLocalBounds().reduced (14, 6).removeFromTop (24), juce::Justification::centredLeft, 1, 0.7f);
    g.setFont (wordsOf (*this, 14)); g.drawFittedText (locked ? String ("locked: slices go to SPARE") : n == 0 ? String (drum >= 0 ? "stays as it is" : "none") : n > most ? String (most) + " slices, " + String (n - most) + " to SPARE" : String (n) + (n == 1 ? " slice" : " slices"), getLocalBounds().reduced (14, 6).removeFromBottom (20), juce::Justification::centredLeft, 1, 0.7f);
}

// ---------- the picture ----------
void Chopper::Picture::show (double a, double b)
{
    if (o.sample == nullptr) return; const double all = o.sample->length(), wide = juce::jlimit (juce::jmin (all, o.sample->rate * 0.05), all, b - a);
    from = juce::jlimit (0.0, all - wide, a); to = from + wide; measure(); repaint();
}
void Chopper::Picture::measure()
{
    columns.clear(); if (o.sample == nullptr) return; const auto& s = *o.sample; columns.reserve ((size_t) getWidth());
    for (int x = 0; x < getWidth(); ++x)
    {
        const int a = juce::jlimit (0, s.length() - 1, (int) sampleAt ((float) x)), n = juce::jmax (1, juce::jmin (s.length(), (int) sampleAt ((float) x + 1)) - a); auto m = s.audio.findMinMax (0, a, n);
        if (s.audio.getNumChannels() > 1) m = m.getUnionWith (s.audio.findMinMax (1, a, n)); columns.push_back (m);
    }
}
int Chopper::Picture::cutAt (float x) const { int best = -1; float near = 7; for (size_t i = 0; i < o.pieces.size(); ++i) if (const float d = std::abs (xOf (o.pieces[i].from) - x); d < near) { near = d; best = (int) i; } return best; }
int Chopper::Picture::sliceAt (float x) const { const double at = sampleAt (x); for (size_t i = 0; i < o.pieces.size(); ++i) if (at >= o.pieces[i].from && at < o.pieces[i].to) return (int) i; return -1; }
void Chopper::Picture::paint (juce::Graphics& g)
{
    const auto& p = paintOf (*this); const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (p.well); g.fillRoundedRectangle (r, p.round);
    if (o.sample == nullptr) { g.setColour (p.wellWords); g.setFont (wordsOf (*this, 20, true)); g.drawFittedText (o.waiting.isNotEmpty() ? o.waiting : String ("Drop a loop here"), getLocalBounds().reduced (30), juce::Justification::centred, 2); g.setColour (p.edge); g.drawRoundedRectangle (r, p.round, p.line); return; }
    juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (getLocalBounds().reduced (1)); const float floor_ = r.getBottom() - kStrip, mid = r.getY() + (floor_ - r.getY()) / 2, tall = (floor_ - r.getY()) / 2 - 8;
    const auto colourOf = [&] (int d) { return d >= 0 ? armOf (*this, d) : d == octo::kSpareSlice ? p.wellWords : p.wellWords.withAlpha (0.35f); };
    float peak = 0.05f; for (const auto& c : columns) peak = juce::jmax (peak, c.getEnd(), -c.getStart());
    if (juce::isPositiveAndBelow (o.chosen, (int) o.pieces.size())) { const auto& s = o.pieces[(size_t) o.chosen]; g.setColour (p.wellLit); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (s.from), r.getY(), xOf (s.to), floor_)); }
    size_t at = 0; float hi = mid, lo = mid;
    for (size_t x = 0; x < columns.size(); ++x)
    {
        const double here = sampleAt ((float) x + 0.5f); while (at < o.pieces.size() && here >= o.pieces[at].to) ++at; const bool in = at < o.pieces.size() && here >= o.pieces[at].from;
        g.setColour (in ? colourOf (o.pieces[at].drum).interpolatedWith (p.wellWords, 0.2f) : p.wellWords.withAlpha (0.3f));
        const float top = mid - columns[x].getEnd() / peak * tall, bottom = mid - columns[x].getStart() / peak * tall, t0 = juce::jmin (top, lo), b0 = juce::jmax (bottom, hi); hi = top; lo = bottom; g.fillRect ((float) x, t0 - 0.5f, 1.0f, b0 - t0 + 1);
    }
    for (size_t i = 0; i < o.pieces.size(); ++i)
    {
        const auto& s = o.pieces[i]; const float a = xOf (s.from), b = xOf (s.to); if (b < 0 || a > (float) getWidth()) continue; const bool on = (int) i == o.chosen;
        const auto tag = juce::Rectangle<float>::leftTopRightBottom (a + 1, floor_ + 2, b - 1, r.getBottom() - 1); const auto col = s.drum >= 0 ? armOf (*this, s.drum) : p.chipMore; g.setColour (col); g.fillRect (tag);
        const auto seen = tag.getIntersection (r); g.setColour (col.getPerceivedBrightness() > 0.55f ? ink : juce::Colours::white); g.setFont (wordsOf (*this, 13, true));
        const String word = s.drum >= 0 ? octo::arms()[(size_t) s.drum].name : s.drum == octo::kSpareSlice ? "SPARE" : "OUT"; if (seen.getWidth() > 46) g.drawFittedText (word, seen.reduced (4, 0).toNearestInt(), juce::Justification::centred, 1, 0.7f); else if (seen.getWidth() > 13) g.drawText (word.substring (0, 1), seen, juce::Justification::centred, false);
        if (on) { g.setColour (p.handle); g.drawRect (tag, 3); }
        g.setColour (on ? p.handle : p.wellWords); g.fillRect (a - (on ? 1.25f : 0.6f), r.getY(), on ? 2.5f : 1.2f, floor_ - r.getY()); juce::Path flag; flag.addTriangle (a, r.getY(), a + 10, r.getY(), a, r.getY() + 12); g.fillPath (flag);
    }
    if (headWas >= 0) { g.setColour (p.alarm); g.fillRect (headWas - 1, r.getY(), 2.0f, floor_ - r.getY()); }
    g.setColour (p.edge); g.drawRoundedRectangle (r, p.round, p.line);
}
void Chopper::Picture::mouseMove (const juce::MouseEvent& e) { setMouseCursor (cutAt (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
void Chopper::Picture::mouseDown (const juce::MouseEvent& e)
{
    o.grabKeyboardFocus(); if (e.getNumberOfClicks() > 1) return; holding = cutAt (e.position.x);
    if (holding >= 0) o.choose (holding, false); else o.choose (sliceAt (e.position.x), true);
}
void Chopper::Picture::mouseDrag (const juce::MouseEvent& e)
{
    if (holding < 0 || ! e.mouseWasDraggedSinceMouseDown()) return;
    o.moveCut (holding, (int) sampleAt (e.position.x));
}
void Chopper::Picture::mouseDoubleClick (const juce::MouseEvent& e) { holding = -1; if (const int i = cutAt (e.position.x); i >= 0) o.removeCut (i); else if (const int n = o.addCut ((int) sampleAt (e.position.x)); n >= 0) o.choose (n, true); }
void Chopper::Picture::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const double wide = to - from; if (std::abs (w.deltaX) > std::abs (w.deltaY)) { show (from - w.deltaX * wide * 0.6, to - w.deltaX * wide * 0.6); return; }
    const double at = sampleAt (e.position.x), k = std::pow (0.4, (double) w.deltaY); show (at - (at - from) * k, at + (to - at) * k);
}
void Chopper::Picture::mouseMagnify (const juce::MouseEvent& e, float by) { if (by <= 0) return; const double at = sampleAt (e.position.x); show (at - (at - from) / by, at + (to - at) / by); }
