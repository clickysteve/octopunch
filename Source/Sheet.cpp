#include "Sheet.h"
using juce::String; using juce::Path; using juce::AffineTransform; using C = juce::Colour; using P = juce::Point<float>; using R = juce::Rectangle<float>;
using look::pen; using look::disc;

const Inks& sheetInks (int skin)
{
    static const std::array<Inks, 3> all { {
        { C (0xff06394a), C (0xffff6f1f), C (0xff008c9e), C (0xffa5ebe4), C (0xff5fd6cf), C (0xffc23c00), C (0xffff9a3d), C (0xffc23c00), C (0xffff6f1f), {} },
        { C (0xff151515), C (0xfff5281e), C (0xff151515), C (0xffffd0ca), C (0xffe4e4e4), C (0xff151515), C (0xffffffff), C (0xffd31a10), C (0xfff5281e), {} },
        { C (0xff16204a), C (0xffffc928), C (0xff16204a), C (0xffdfe8ff), C (0xffa9c4ff), C (0xffe08a00), C (0xffffc928), C (0xffd42a1e), C (0xffffc928),
          { C (0xffff4b3e), C (0xff2fbf5b), C (0xffff9d1c), C (0xffffe14d), C (0xff3f7bff), C (0xffa05cff), C (0xffff5fb0), C (0xffb4c3ee), C (0xffc99a5b), C (0xff27cfe2) }, true } } };
    return all[(size_t) juce::jlimit (0, 2, skin - skins::sheetTangerine)];
}
static const C paper { 0xffffffff };
static bool pale (C c) { return c.getPerceivedBrightness() > 0.56f; }

static look::Paint paintFor (const Inks& k)
{
    look::Paint p; p.label = p.value = p.words = p.edge = p.wellWords = p.chipMoreWords = k.ink; p.face = p.well = p.chip = p.chipMore = paper; p.faceOver = p.wellLit = k.row;
    p.faceOn = p.chipOn = k.press; p.handle = k.eight ? k.ink : k.skin; p.alarm = k.alarm; p.round = 0; p.line = 2.5f; return p;
}
SheetLook::SheetLook (const Inks& k) : Look (paintFor (k)), inks (k) {}
juce::Font SheetLook::words (float size, bool) const
{
   #if JUCE_LINUX
    const String face = juce::Font::getDefaultSansSerifFontName();
   #else
    const String face = "Arial Narrow";
   #endif
    return juce::Font (juce::FontOptions (face, size * 1.12f, juce::Font::bold));
}
juce::Font SheetLook::title (float size)
{
   #if JUCE_LINUX
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), size, juce::Font::bold));
   #else
    return juce::Font (juce::FontOptions ("Arial Black", size * 1.3f, juce::Font::plain));
   #endif
}

// ---------- the drummer ----------
SheetScene::SheetScene (Board& b, const Inks& k) : Scene (b, W, H), inks (k)
{
    blank = paper; for (int i = 0; i < octo::kArms; ++i) reach[(size_t) i].x = (float) (kTable + i * kRow) + 27.5f; head = skins::shape ("M-40 130C120 90 236 190 226 330C222 400 236 470 190 530C130 600 0 590 -40 560Z");
    const auto shade = skins::shape ("M130 160C230 220 226 330 218 400C212 480 210 520 150 560C100 590 30 580 -20 570C120 500 180 330 130 160Z");
    const auto turn = AffineTransform::rotation (juce::degreesToRadians (35.0f)), back = turn.inverted();
    for (int x = -60; x < 90; ++x) for (int y = -60; y < 90; ++y) { const P p = P ((float) x * 9, (float) y * 9).transformedBy (turn); if (shade.contains (p) && head.contains (p.translated (4, 0))) dots.addEllipse (disc (p, 2.9f)); } juce::ignoreUnused (back);
}
static float rowMid (int i) { return (float) (SheetScene::kTable + i * SheetScene::kRow) + 27.5f; }
int SheetScene::drumAt (P p) const { p.y += kTop; for (int i = 0; i < octo::kDrums; ++i) if (p.x > 262 && std::abs (p.y - rowMid (i)) < 27.5f) return i; return -1; }
float SheetScene::middle (int i, P p) const { return 1 - 0.7f * juce::jmin (1.0f, std::abs (p.x - 336) / 60 + 0 * (float) i); }
void SheetScene::strike (int i, float v)
{
    const auto a = (size_t) arms.strike (i, now); reach[a].x = rowMid (i); reach[a].v = 0;
    dip[(size_t) i].v += 170 * (0.4f + v); sway[a].v += ((i & 1) != 0 ? 420.0f : -420.0f) * (0.3f + v);
    nod.v += (i == 0 ? 170.0f : 60.0f) * (0.3f + v); lean.v += (i < 4 ? -0.35f : 0.35f) * v; lookAt = (rowMid (i) - 352) / 24;
}
void SheetScene::move (float dt)
{
    chosen = proc.chosen; arms.settle (now);
    for (int k = 0; k < 4; ++k)
    {
        for (size_t i = 0; i < octo::kDrums; ++i) { dip[i].step (due ((int) i) < 0.1f ? -4.0f : 0.0f, 30, 0.28f, dt / 4); if (i < octo::kArms) { sway[i].step (0, 21, 0.18f, dt / 4); reach[i].step (rowMid (arms.at[i]), 15, 0.75f, dt / 4); } }
        nod.step (0, 18, 0.35f, dt / 4); lean.step (0.012f * std::sin ((float) now * 0.9f), 13, 0.4f, dt / 4); gazeY.step (now - hitLast > 1.6 ? 1.5f * std::sin ((float) now * 0.5f) : lookAt, 26, 0.75f, dt / 4);
    }
}
void SheetScene::draw (juce::Graphics& g)
{
    g.fillAll (paper); g.addTransform (AffineTransform::translation (0, -(float) kTop));
    const auto fill = [&] (const Path& p, C c) { g.setColour (c); g.fillPath (p); }; const auto line = [&] (const Path& p, float w) { g.setColour (inks.ink); g.strokePath (p, pen (w)); };
    g.setColour (inks.halo); g.fillEllipse (disc ({ 70, 380 }, 236 + 10 * limbs[0].flash));
    g.setColour (inks.row); g.fillRect (276, kTable + chosen * kRow, 122, kRow);
    g.setColour (inks.ink); for (int i = 0; i <= octo::kDrums; ++i) g.fillRect (276, kTable + i * kRow - (i < octo::kDrums ? 1 : 0), 122, 2);
    const auto body = AffineTransform::rotation (lean.x, 40, 600).translated (0, nod.x * 0.8f + 2.5f * std::sin ((float) now * 1.6f));
    for (int i = 0; i < octo::kArms; ++i)
    {
        const auto n = (size_t) i, at_ = (size_t) arms.at[n]; const float y = reach[n].x, f = (float) i; constexpr int N = 24;
        const P a = P (96, 250 + f * 32).transformedBy (body), b = P (190, 250 + f * 32 + (f - 3.5f) * 22).transformedBy (body) + P (0, sway[n].x), c (200, y - sway[n].x * 0.8f), d (306, y + dip[at_].x);
        const float pulse = since ((int) at_) / 0.20f;                  // the hit goes on down the arm, as a bulge
        std::array<P, N + 1> mid, nor; std::array<float, N + 1> w;
        for (int k = 0; k <= N; ++k)
        {
            const float t = (float) k / N, u = 1 - t; const auto at = (size_t) k; mid[at] = a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
            const P v = (b - a) * (3 * u * u) + (c - b) * (6 * u * t) + (d - c) * (3 * t * t); const float l = juce::jmax (0.01f, v.getDistanceFromOrigin()); nor[at] = { -v.y / l, v.x / l };
            w[at] = (54 - 34 * std::pow (t, 0.7f)) * 0.5f * (1 + (pulse < 1.2f ? 0.55f * limbs[at_].power * std::exp (-std::pow ((t - 0.95f + 0.55f * pulse) * 6, 2.0f)) : 0.0f));
        }
        Path arm; arm.startNewSubPath (mid[0] + nor[0] * w[0]); for (size_t k = 1; k <= N; ++k) arm.lineTo (mid[k] + nor[k] * w[k]); for (int k = N; k >= 0; --k) arm.lineTo (mid[(size_t) k] - nor[(size_t) k] * w[(size_t) k]); arm.closeSubPath();
        fill (arm, inks.arm (i)); { auto o = arm; o.applyTransform (AffineTransform::translation (5, 6)); line (o, 3.5f); }
        for (int k = 0; k < 5; ++k) { const auto at = (size_t) juce::roundToInt ((0.36f + 0.11f * (float) k) * N); const auto e = disc (mid[at] + P (4, 7), 8 - 1.1f * (float) k); g.setColour (paper); g.fillEllipse (e); g.setColour (inks.ink); g.drawEllipse (e, 3); }
    }
    for (int i = 0; i < octo::kDrums; ++i)
    {
        const auto n = (size_t) i; const float y = (float) (kTable + i * kRow) + dip[n].x, x = 282, fat = juce::jlimit (-6.0f, 6.0f, dip[n].x * 0.5f);
        Path p; p.startNewSubPath (x - fat, y + 13); p.lineTo (x - fat, y + 41); p.addCentredArc (x + 54, y + 41, 54 + fat, 8, 0, -juce::MathConstants<float>::halfPi, -3 * juce::MathConstants<float>::halfPi, false); p.lineTo (x + 108 + fat, y + 13); p.closeSubPath();
        const bool idle = limbs[n].muted || limbs[n].empty; fill (p, idle ? inks.drum (i).interpolatedWith (paper, 0.55f) : inks.drum (i)); if (inks.eight) line (p, 3.5f);
        const R top (x - fat, y + 4, 108 + 2 * fat, 18); g.setColour (paper.interpolatedWith (inks.halo, limbs[n].flash)); g.fillEllipse (top); g.setColour (inks.ink); g.drawEllipse (top, 3.5f);
        if (const float s = since (i); s < 0.22f && ! limbs[n].muted)
            for (float q : { -1.6f, -0.6f, 0.6f, 1.6f }) { const float go = std::sqrt (s / 0.22f), len = (10 + 10 * limbs[n].power) * (1 - go); const P o (x + 54 + q * 20, y + 4), way (q * 0.45f, -1); g.setColour (inks.eight ? inks.ink : inks.skin); g.drawLine ({ o + way * (18 * go), o + way * (18 * go + len) }, 5); }
    }
    juce::Graphics::ScopedSaveState ss (g); g.addTransform (body);
    fill (head, inks.skin.interpolatedWith (inks.alarm, inks.eight ? 0.0f : 0.25f * frenzy)); fill (dots, inks.shade); { auto o = head; o.applyTransform (AffineTransform::translation (5, 6)); line (o, 5); }
    const float wide = juce::jlimit (0.0f, 1.0f, juce::jmax (frenzy, limbs[1].flash * 0.8f)), shut = juce::jmax (blink, drowsy);
    for (float x : { 58.0f, 160.0f })
    {
        const float r = 38 + 5 * frenzy; const auto eye = disc ({ x, 352 }, r); g.setColour (paper); g.fillEllipse (eye);
        g.setColour (inks.ink); g.fillRoundedRectangle (R (36 - 10 * frenzy, 16 + 4 * frenzy).withCentre ({ x + 6 + 5 * (1 - drowsy), 354 + gazeY.x * 1.3f }), 8);
        // the lid: halfway down as a rule, up when things get lively
        const float lid = juce::jlimit (-r, r, -8 - 26 * wide + (r + 8) * shut); Path l; const float a = std::acos (juce::jlimit (-1.0f, 1.0f, -lid / r)); l.addCentredArc (x, 352, r, r, 0, -a, a, true); l.closeSubPath();
        fill (l, inks.skin); line (l, 5); g.setColour (inks.ink); g.drawEllipse (eye, 5);
    }
    Path m;
    if (frenzy > 0.3f) { m.startNewSubPath (70, 440); m.quadraticTo (116, 456, 164, 434); m.quadraticTo (160, 446 + 56 * frenzy, 116, 450 + 50 * frenzy); m.quadraticTo (76, 446 + 50 * frenzy, 70, 440); m.closeSubPath(); fill (m, inks.ink); line (m, 7); }
    else { m.startNewSubPath (70, 446); m.quadraticTo (116, 476 - 14 * drowsy + 8 * limbs[0].flash, 164, 438 + 8 * drowsy); line (m, 7); }
}
void SheetScene::drawWords (juce::Graphics& g)
{
    g.setFont (SheetLook::title (15.5f));
    for (int i = 0; i < octo::kDrums; ++i) { const auto c = inks.drum (i); g.setColour (limbs[(size_t) i].muted || limbs[(size_t) i].empty || pale (c) ? inks.ink : paper); g.drawText (octo::arms()[(size_t) i].name, R (282, (float) (kTable + i * kRow - kTop) + 21 + dip[(size_t) i].x, 108, 27), juce::Justification::centred, false); }
}

// ---------- a row of the table ----------
struct Column { const char *id, *name, *tip; int x, w; Ctl::Kind kind; };
static const std::array<Column, 8> columns { { { "level", "LEVEL", "How loud this drum is", 542, 96, Ctl::level }, { "pan", "PAN", "Left or right", 650, 54, Ctl::bar }, { "pitch", "PITCH", "Tuning, by playing it faster or slower", 722, 54, Ctl::bar }, { "decay", "DECAY", "How long before it has died away. All the way up plays the whole sample.", 794, 54, Ctl::bar },
    { "tone", "TONE", "Left: darker. Right: thinner.", 866, 54, Ctl::bar }, { "echo", "ECHO", "How much goes to the echo", 934, 48, Ctl::dot }, { "cave", "CAVE", "How much goes to the cave", 994, 48, Ctl::dot }, { "smash", "SMASH", "How much goes to the smasher", 1054, 48, Ctl::dot } } };
SheetRow::SheetRow (SkinView& v, const Inks& k, int a) : view (v), inks (k), arm (a)
{
    setTitle (octo::arms()[(size_t) a].name);
    for (const auto& c : columns)
    {
        auto* t = ctls.add (new Ctl (v, OctoPunchProcessor::armId (a, c.id), c.name, c.tip, c.kind)); t->arm = a; t->words = k.ink; addAndMakeVisible (t); const int x = c.x - 398;
        t->tint = k.eight ? k.arm (a) : c.kind != Ctl::dot ? k.skin : String (c.id) == "echo" ? k.skin : String (c.id) == "cave" ? k.second : k.ink;
        if (c.kind == Ctl::dot) t->value.setJustificationType (juce::Justification::centred); else t->value.setJustificationType (juce::Justification::centredLeft);
        t->place ({}, c.kind == Ctl::level ? juce::Rectangle<int> (x - 3, 2, c.w + 6, 32) : c.kind == Ctl::dot ? juce::Rectangle<int> (x + 6, 1, 36, 36) : juce::Rectangle<int> (x - 2, 4, c.w + 4, 28), { x - 1, 35, c.kind == Ctl::level ? c.w : c.w + 6, 19 });
    }
    for (auto [s, id] : { std::pair { &mute, "mute" }, { &solo, "solo" } }) { s->attach (*v.proc.apvts.getParameter (OctoPunchProcessor::armId (a, id))); s->setTooltip (s->getName()); addAndMakeVisible (s); }
    mute.setBounds (108, 3, 26, 24); solo.setBounds (108, 29, 26, 24);
}
void SheetRow::look_()
{
    const auto t = view.proc.takes (arm); String s = t == nullptr ? String ("empty") : t->list[0]->missing() ? "missing" : t->list[0]->name.upToLastOccurrenceOf (".", false, false); if (t != nullptr && s.isEmpty()) s = t->list[0]->name;
    if (t != nullptr && t->list.size() > 1) s = String (t->list.size()) + "x " + s;
    if (const bool c = view.proc.chosen == arm; c != chosen || s != sound || seen != view.proc.soundsChanged) { chosen = c; sound = s; seen = view.proc.soundsChanged; setTooltip ((t == nullptr ? String ("Empty") : t->list[0]->name) + ". Click to work on it."); repaint(); }
    const float l = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (view.proc.engine.seen[(size_t) arm].loud.load(), -60.0f) + 42) / 45); if (std::abs (l - ctls[0]->meter) > 0.01f) { ctls[0]->meter = l; ctls[0]->slider.repaint(); }
}
void SheetRow::paint (juce::Graphics& g)
{
    g.fillAll (dropping ? inks.halo : chosen ? inks.row : paper); g.setColour (inks.ink); g.fillRect (0, 0, getWidth(), 1); if (arm == octo::kDrums - 1) g.fillRect (0, getHeight() - 1, getWidth(), 1);
    if (const auto t = view.proc.takes (arm); t != nullptr && ! t->list[0]->shape.empty())
    {
        const octo::Sample::Ptr s = t->list[0]; const int n = (int) s->shape.size(); float top = 0.05f; for (const auto& v : s->shape) top = juce::jmax (top, v.getEnd(), -v.getStart());
        g.setColour (inks.eight ? inks.ink : inks.second);
        for (int k = 0; k < 25; ++k) { float m = 0; for (int q = k * n / 25; q < juce::jmax (k * n / 25 + 1, (k + 1) * n / 25) && q < n; ++q) m = juce::jmax (m, s->shape[(size_t) q].getEnd(), -s->shape[(size_t) q].getStart()); const float h = 3 + 29 * std::pow (m / top, 0.7f); g.fillRect (2.0f + (float) k * 4, 19 - h / 2, 2.8f, h); }
    }
    g.setColour (inks.ink); g.setFont (look::wordsOf (*this, 15, true)); g.drawFittedText (dropping ? String ("drop it!") : sound, 2, 35, 102, 18, juce::Justification::centredLeft, 1, 0.7f);
}
void SheetRow::mouseDown (const juce::MouseEvent& e)
{
    view.board.choose (arm); view.board.grabKeyboardFocus();
    if (e.mods.isPopupMenu()) { view.board.show (view.board.armMenu (arm), *this); return; }
    if (e.x < 106) { view.proc.engine.tap (arm, 0.85f); view.turnTo (Sheet::sound); }
}
void SheetRow::filesDropped (const juce::StringArray& s, int, int) { dropping = false; repaint(); view.board.choose (arm); const auto f = asFiles (s); if (anySound (f)) view.proc.load (arm, f, false); else view.proc.loadHeap (f); }

// ---------- the sheet ----------
Sheet::Sheet (Board& b, const Inks& k) : SkinView (b), inks (k), drummer (b, k)
{
    addAndMakeVisible (drummer); for (int i = 0; i < octo::kDrums; ++i) addChildComponent (rows.add (new SheetRow (*this, k, i)));
    tab ("TABLE", "Everybody at once", table).setBounds (20, 72, 78, 32); tab ("SOUND", "One drum at a time: its sample and what is done to it", sound).setBounds (102, 72, 78, 32); tab ("EFFECTS", "The echo, the cave, the smasher and what it's all played through", effectsPage).setBounds (184, 72, 86, 32);
    for (auto* c : macros) { c->words = paper; c->tint = k.skin; c->nameSize = 17; c->valueSize = 16; }
    for (auto* c : knobs) { c->words = k.ink; c->nameSize = 16; c->valueSize = 16; c->value.setJustificationType (juce::Justification::centredRight); } for (auto* c : effects) { c->words = k.ink; c->tint = k.skin; c->nameSize = 17; c->valueSize = 17; c->value.setJustificationType (juce::Justification::centredRight); }
}
void Sheet::chosenChanged() { for (auto* c : knobs) { c->tint = inks.arm (proc.chosen); c->repaint(); } }
void Sheet::layOut()
{
    drummer.setBounds (0, SheetScene::kTop, SheetScene::W, SheetScene::H); drummer.setVisible (true); drummer.toBack();
    put (prev, 462, 20, 30, 42); put (kit, 496, 20, 176, 42); put (next, 676, 20, 30, 42); put (save, 716, 20, 62, 42); put (folder, 786, 20, 80, 42); put (shuffle, 874, 20, 88, 42); put (undo, 970, 20, 62, 42); put (skin, 1040, 20, 60, 42);
    put (build, 274, 72, 57, 32); put (match, 335, 72, 58, 32);
    shuffle.setToggleState (true, juce::dontSendNotification);
    for (int j = 0; j < 7; ++j) { const int x = 24 + j * 108; put (*macros[j], { x, 678, 100, 20 }, { x, 704, 92, 26 }, { x, 734, 92, 20 }); }
    put (through, 792, 703, 136, 34); put (*macros[7], { 952, 678, 144, 20 }, { 952, 704, 144, 32 }, { 952, 740, 144, 20 });
    if (page == table) { for (int i = 0; i < octo::kDrums; ++i) put (*rows[i], 398, SheetScene::kTable + i * SheetScene::kRow, 722, SheetScene::kRow); return; }
    if (page == sound)
    {
        put (wave, 414, 124, 690, 206); put (reverse, 744, 300, 90, 30); put (lock, 840, 300, 64, 30); put (load, 910, 300, 72, 30); put (roll, 988, 300, 116, 30);
        for (int i = 0; i < 12; ++i) { const int x = 414 + (i % 4) * 176, y = 344 + (i / 4) * 56; put (*knobs[i], { x, y, 96, 20 }, { x, y + 22, 162, 24 }, { x + 92, y, 70, 20 }); }
        for (int i = 0; i < 5; ++i) put (*pickers[i], 414 + i * 140, 518, 130, 47);
        put (note, 414, 586, 130, 47); put (also, 554, 586, 130, 47); put (armThrough, 694, 603, 130, 30); put (mute, 834, 603, 130, 30); put (solo, 974, 603, 130, 30); return;
    }
    const int cols[] { 600, 772, 944 }; const auto at = [&] (int row, int col) { return juce::Point<int> (cols[col], 142 + row * 130); };
    const auto ctl = [&] (int which, int row, int col) { const auto p = at (row, col); put (*effects[which], { p.x, p.y, 84, 22 }, { p.x, p.y + 25, 156, 32 }, { p.x + 80, p.y, 76, 22 }); };
    put (time, at (0, 0).x, at (0, 0).y + 6, 156, 52); ctl (0, 0, 1); ctl (1, 0, 2); ctl (2, 1, 0); ctl (3, 1, 1); ctl (4, 1, 2); ctl (5, 2, 0); ctl (6, 2, 1); ctl (7, 2, 2);
    ctl (8, 3, 0); put (limit, at (3, 1).x, at (3, 1).y + 25, 156, 33); put (channel, at (3, 2).x, at (3, 2).y + 6, 156, 52);
}
void Sheet::look_()
{
    SkinView::look_(); if (page == table) for (auto* r : rows) r->look_();
    const auto show = [] (float gain) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (gain, -60.0f) + 42) / 45); };
    if (const float l = show (proc.engine.loudL), r = show (proc.engine.loudR); std::abs (l - left) + std::abs (r - right) > 0.01f) { left = l; right = r; macros[7]->slider.repaint(); }
    if (const auto n = drummer.newsNow(); n != news) { news = n; repaint (0, 768, getWidth(), 32); }
}
void Sheet::paint (juce::Graphics& g)
{
    g.fillAll (paper); g.setColour (inks.ink); g.fillRect (0, 664, getWidth(), 136);
    g.setFont (SheetLook::title (50)); g.drawFittedText ("OCTO PUNCH", 20, 8, 424, 58, juce::Justification::centredLeft, 1, 0.8f);
    const auto word = [&] (const String& s, int x, int y, int w, float size, C c, juce::Justification j = juce::Justification::centredLeft) { g.setColour (c); g.setFont (look::wordsOf (*this, size, true)); g.drawFittedText (s, x, y, w, 22, j, 1, 0.75f); };
    word ("PLAYED THROUGH", 792, 677, 150, 17, paper); if (news.isNotEmpty()) word (news, 24, 769, 1070, 17, inks.master);
    if (page == table)
    {
        word ("SAMPLE", 400, 82, 100, 16, inks.ink); for (const auto& c : columns) word (c.name, c.kind == Ctl::dot ? c.x - 4 : c.x, 82, c.kind == Ctl::dot ? 56 : c.w + 10, 16, inks.ink, c.kind == Ctl::dot ? juce::Justification::centred : juce::Justification::centredLeft);
        return;
    }
    g.setColour (inks.ink); g.fillRect (398, 111, 722, 2);
    const auto big = [&] (const String& s, int x, int y, int w, int h, float size) { g.setFont (SheetLook::title (size)); g.setColour (inks.ink); g.drawFittedText (s, x, y, w, h, juce::Justification::centredLeft, 1, 0.7f); };
    if (page == sound) { big (octo::arms()[(size_t) proc.chosen.load()].name, 414, 76, 400, 34, 26); word ("PLAYED THROUGH", 694, 583, 136, 15, inks.ink); return; }
    static constexpr const char *names[] { "ECHO", "CAVE", "SMASH", "OUTPUT" }, *what[] { "It comes back", "Big and wet", "Flattened underneath", "The whole kit" };
    for (int e = 0; e < 4; ++e) { const int y = 124 + e * 130; if (e > 0) { g.setColour (inks.ink); g.fillRect (398, y - 6, 722, 2); } big (names[e], 414, y + 12, 170, 40, 32); word (what[e], 414, y + 54, 172, 17, inks.ink); }
}
void Sheet::drawBar (juce::Graphics& g, R r, const Ctl& c)
{
    const float at = c.at(), zero = c.zero(); const bool on = c.slider.isMouseOverOrDragging() || c.slider.hasKeyboardFocus (true); const C K = inks.ink;
    if (c.kind == Ctl::dot)
    {
        const auto o = r.getCentre(); const auto e = disc (o, r.getWidth() / 2 - 2); g.setColour (paper); g.fillEllipse (e); g.setColour (c.tint); g.fillEllipse (disc (o, 3 + (r.getWidth() / 2 - 5) * std::sqrt (at))); g.setColour (K); g.drawEllipse (e, on ? 3.5f : 2.0f); return;
    }
    if (&c == macros[7])       // the master: how loud both sides are, with the level's mark across them
    {
        g.setColour (paper.withAlpha (0.22f)); g.fillRect (r.withHeight (14)); g.fillRect (r.withTop (r.getBottom() - 14)); g.setColour (inks.master); g.fillRect (r.withHeight (14).withWidth (r.getWidth() * left)); g.fillRect (r.withTop (r.getBottom() - 14).withWidth (r.getWidth() * right));
        g.setColour (K); g.fillRect (R (juce::jlimit (0.0f, r.getWidth() - 10, r.getWidth() * at - 5), 0, 10, r.getHeight())); g.setColour (inks.skin); g.fillRect (R (juce::jlimit (0.0f, r.getWidth() - 10, r.getWidth() * at - 5) + 2, 0, 6, r.getHeight()));
        if (c.ghost >= 0) { g.setColour (paper); g.fillRect (r.getWidth() * c.ghost - 1.5f, 0.0f, 3.0f, r.getHeight()); } return;
    }
    if (c.kind == Ctl::level)
    {
        const auto b = r.reduced (3, 6); g.setColour (paper); g.fillRect (b); g.setColour (c.tint); g.fillRect (b.withWidth (b.getWidth() * at)); g.setColour (K); g.fillRect (b.withWidth (b.getWidth() * at * c.meter)); g.drawRect (b.expanded (1), on ? 3.5f : 2.5f); g.fillRect (b.getX() + b.getWidth() * at - 3, 1.0f, 6.0f, r.getHeight() - 2); return;
    }
    const bool row = c.getParentComponent() != this;
    if (row)
    {
        const auto t = r.reduced (2, 0).withSizeKeepingCentre (r.getWidth() - 4, 8); const float x0 = t.getX() + 7, w = t.getWidth() - 14, x = x0 + w * at, z = zero > 0 ? x0 + w * zero : t.getX();
        g.setColour (paper); g.fillRect (t); g.setColour (c.tint); g.fillRect (juce::jmin (x, z), t.getY(), std::abs (x - z), 8.0f); g.setColour (K); g.drawRect (t, 2); g.setColour (c.tint); g.fillEllipse (disc ({ x, t.getCentreY() }, 9)); g.setColour (K); g.drawEllipse (disc ({ x, t.getCentreY() }, 9), on ? 4.0f : 3.0f); return;
    }
    // everywhere else: a plain block of ink
    const bool foot = c.getY() > 660; const auto b = foot ? r : r.reduced (1.5f); g.setColour (paper); g.fillRect (b); const float x = b.getX() + b.getWidth() * at, z = b.getX() + b.getWidth() * zero;
    g.setColour (c.tint); g.fillRect (juce::jmin (x, z), b.getY(), juce::jmax (2.0f, std::abs (x - z)), b.getHeight());
    if (! foot || on) { g.setColour (foot ? inks.halo : K); g.drawRect (b, on ? 3.5f : 2.5f); }
    g.setColour (K); g.fillRect (juce::jlimit (b.getX(), b.getRight() - 5, x - 2.5f), b.getY(), 5.0f, b.getHeight()); if (zero > 0) g.fillRect (z - 1, b.getBottom() - 6, 2.0f, 6.0f);
    if (c.ghost >= 0) { g.setColour (inks.alarm); g.fillRect (b.getX() + b.getWidth() * c.ghost - 1.5f, b.getY(), 3.0f, b.getHeight()); }
}
