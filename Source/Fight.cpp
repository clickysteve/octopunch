#include "Fight.h"
using juce::String; using juce::Path; using juce::AffineTransform; using C = juce::Colour; using P = juce::Point<float>; using R = juce::Rectangle<float>;
using look::pen; using look::disc; using skins::shape;
static constexpr float kPi = juce::MathConstants<float>::pi, kTau = juce::MathConstants<float>::twoPi;

namespace
{
const C line { 0xff3b0a14 }, navy { 0xff0a1030 }, gold { 0xffffcf3a }, yellow { 0xffffe11c }, white { 0xffffffff }, night { 0xff050817 };
struct Shades { C base, shade, light; };
const std::array<Shades, octo::kDrums> shades { { { C (0xfff0303a), C (0xffa8101f), C (0xffff8b84) }, { C (0xff17a84c), C (0xff0a6a2c), C (0xff7df0a0) }, { C (0xffff9a1f), C (0xffc25a00), C (0xffffd08a) }, { C (0xffffd91c), C (0xffc79200), C (0xfffff3a0) },
    { C (0xff2f7bff), C (0xff1243b8), C (0xff9cc8ff) }, { C (0xff9a4dff), C (0xff5a1fb0), C (0xffd5b0ff) }, { C (0xffff4aa8), C (0xffb8186c), C (0xffffb0d8) }, { C (0xfff2f4fb), C (0xffa9b2cf), C (0xffffffff) },
    { C (0xffb07a3c), C (0xff70451a), C (0xffecc78c) }, { C (0xff1fc6dd), C (0xff0b7f96), C (0xffb4f6ff) } } };
bool lightWords (int i) { return i == 0 || i == 1 || i == 4 || i == 5 || i == octo::kRideDrum; }
float mix (float a, float b, float t) { return a + (b - a) * t; }
P mix (P a, P b, float t) { return a + (b - a) * t; }
void fill (juce::Graphics& g, const Path& p, C c) { g.setColour (c); g.fillPath (p); }
void stroke (juce::Graphics& g, const Path& p, C c, float w) { g.setColour (c); g.strokePath (p, pen (w)); }
void shapeLine (juce::Graphics& g, const char* d, float w = 7, C c = line) { stroke (g, shape (d), c, w); }
juce::ColourGradient down (float y0, float y1, std::initializer_list<std::pair<double, C>> stops) { juce::ColourGradient q (stops.begin()->second, 0, y0, (stops.end() - 1)->second, 0, y1, false); for (auto& [t, c] : stops) if (t > 0 && t < 1) q.addColour (t, c); return q; }
juce::ColourGradient power (float y0, float y1) { return down (y0, y1, { { 0, C (0xfffffbc0) }, { 0.45, C (0xffffd91c) }, { 0.55, C (0xffffb400) }, { 1, C (0xffff8a00) } }); }
juce::ColourGradient danger (float y0, float y1) { return down (y0, y1, { { 0, C (0xffffb0a0) }, { 0.45, C (0xffff3a30) }, { 1, C (0xffb00a18) } }); }
juce::ColourGradient metal (float y0, float y1) { return down (y0, y1, { { 0, C (0xff1c2c74) }, { 0.12, C (0xff121c50) }, { 1, C (0xff080c28) } }); }
juce::ColourGradient glowAt (P c, float r) { juce::ColourGradient q (white, c.x, c.y, C (0x005aa8ff), c.x + r, c.y, true); q.addColour (0.25, C (0xbfcfeaff)); return q; }

// One solid colour, one hard shadow and one rim of light, all cut from the same shape.
void cel (juce::Graphics& g, const Path& d, Shades c, P sh, P rim, float w, C outline = line)
{
    { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (d); g.setColour (c.light); g.fillPath (d); g.setColour (c.shade); g.fillPath (d, AffineTransform::translation (rim)); g.setColour (c.base); g.fillPath (d, AffineTransform::translation (sh)); }
    stroke (g, d, outline, w);
}
const Shades cloth { white, C (0xffb9c6e6), C (0xff7fe6ff) }, teeth { white, C (0xffc8d4ee), white }, flesh { C (0xffff8a1f), C (0xffc4460c), C (0xffffe08a) }, leather { shades[0] };
Path star (P c, float r, int k, float turn) { Path p; for (int a = 0; a < 2 * k; ++a) { const float q = (a % 2 == 0 ? r : r * (k == 4 ? 0.26f : 0.5f)), t = (float) a * kPi / (float) k + turn; const P at (c.x + q * std::cos (t), c.y + 0.74f * q * std::sin (t)); if (a == 0) p.startNewSubPath (at); else p.lineTo (at); } p.closeSubPath(); return p; }

void paintFist (juce::Graphics& g, bool up)       // knuckles towards us, with the cuff above it, or below
{
    cel (g, shape (up ? "M-31 30H31L27 60H-27Z" : "M-27 -62H27L31 -32H-31Z"), cloth, { -12, 0 }, { -6, -2 }, 5); shapeLine (g, up ? "M-27 48H27" : "M-27 -50H27", 7, leather.base);
    cel (g, shape ("M-46 -4C-50 -48 -26 -48 0 -48C28 -48 50 -46 47 -2C46 30 28 42 0 42C-28 42 -44 28 -46 -4Z"), leather, { -13, -10 }, { -6, -2 }, 6);
    cel (g, shape ("M-50 4C-62 -14 -44 -34 -28 -22C-14 -12 -12 10 -24 18C-36 24 -46 18 -50 4Z"), leather, { -6, -6 }, { -6, -2 }, 5);
    shapeLine (g, "M-6 -30Q14 -36 28 -22", 8, white); g.setColour (white); g.fillEllipse (disc ({ 37, -10 }, 4)); shapeLine (g, "M-8 18Q8 26 28 18", 5, leather.shade);
}
void paintArm (juce::Graphics& g, P a, P b, P c, P d, float w0 = 78, float w1 = 46)
{
    constexpr int N = 24; std::array<P, N + 1> mid, nor; std::array<float, N + 1> w;
    for (int k = 0; k <= N; ++k)
    {
        const float t = (float) k / N, u = 1 - t; const auto at = (size_t) k; mid[at] = a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
        const P v = (b - a) * (3 * u * u) + (c - b) * (6 * u * t) + (d - c) * (3 * t * t); const float l = juce::jmax (0.01f, v.getDistanceFromOrigin()); nor[at] = { -v.y / l, v.x / l }; w[at] = mix (w0, w1, std::pow (t, 0.8f)) * 0.5f;
    }
    Path p; p.startNewSubPath (mid[0] + nor[0] * w[0]); for (size_t k = 1; k <= N; ++k) p.lineTo (mid[k] + nor[k] * w[k]); for (int k = N; k >= 0; --k) p.lineTo (mid[(size_t) k] - nor[(size_t) k] * w[(size_t) k]); p.closeSubPath();
    cel (g, p, flesh, { -9, -8 }, { -3, -2 }, 6);
    for (int q = 0; q < 5; ++q)
    {
        const auto k = (size_t) juce::roundToInt ((0.24f + 0.13f * (float) q) * N); const P n = nor[k].y < 0 ? P() - nor[k] : nor[k], e = mid[k] + n * (w[k] * 0.38f); const float r = 11 - 1.1f * (float) q;
        const auto o = R (2 * r, 1.7f * r).withCentre (e); g.setColour (C (0xffffd9b0)); g.fillEllipse (o); g.setColour (line); g.drawEllipse (o, 3.5f); g.setColour (C (0xffe08a5a)); g.fillEllipse (disc (e, r * 0.4f));
    }
}
void paintHead (juce::Graphics& g)
{
    static const char* skull = "M560 98C688 98 752 186 738 286C732 326 768 356 756 424C746 488 684 540 560 540C436 540 374 488 364 424C352 356 388 326 382 286C368 186 432 98 560 98Z";
    fill (g, shape ("M716 208L806 176L790 214L822 246L722 250Z"), white); shapeLine (g, "M716 208L806 176L790 214L822 246L722 250Z", 6); shapeLine (g, "M730 232L800 238", 7, cloth.shade);
    cel (g, shape (skull), { flesh.base, C (0xffcf4c0e), flesh.light }, { -44, -22 }, { -10, -3 }, 8);
    { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (shape (skull)); const auto oval = [&] (P c, float rx, float ry, float turn, C col) { Path p; p.addEllipse (R (2 * rx, 2 * ry).withCentre (c)); g.setColour (col); g.fillPath (p, AffineTransform::rotation (juce::degreesToRadians (turn), c.x, c.y)); };
      oval ({ 478, 142 }, 66, 30, -28, C (0xffffc27a)); oval ({ 462, 150 }, 26, 11, -36, white);
      g.setColour (C (0xffcf4c0e)); for (auto [x, y, r] : { std::tuple { 612.0f, 136.0f, 17.0f }, { 650.0f, 168.0f, 11.0f }, { 574.0f, 122.0f, 8.0f }, { 410.0f, 410.0f, 13.0f }, { 436.0f, 440.0f, 8.0f } }) g.fillEllipse (disc ({ x, y }, r)); }
    cel (g, shape ("M376 232Q560 178 744 232L742 270Q560 218 379 270Z"), cloth, { -26, 0 }, { -6, -2 }, 6); shapeLine (g, "M379 250Q560 197 742 250", 13, C (0xffe3202b));
}
// lidL and lidR: how far down the lid comes at each side of the eye, from -1 (out of sight) to 1 (shut)
void paintEye (juce::Graphics& g, P c, P look, float r, float iris, float lidL, float lidR)
{
    const auto e = R (2 * r, 1.88f * r).withCentre (c);
    { juce::Graphics::ScopedSaveState s (g); Path clip; clip.addEllipse (e); g.reduceClipRegion (clip); g.setColour (white); g.fillRect (e); Path sh; sh.startNewSubPath (c.x - 60, c.y - 60); sh.lineTo (c.x + 60, c.y - 60); sh.lineTo (c.x + 60, c.y - 14); sh.quadraticTo (c.x, c.y - 34, c.x - 60, c.y - 14); sh.closeSubPath(); fill (g, sh, C (0xffb9d2ee));
      const P i = c + look; g.setColour (C (0xff18a08a)); g.fillEllipse (disc (i, iris)); g.setColour (line); g.drawEllipse (disc (i, iris), 4); g.fillEllipse (disc (i, iris * 0.5f)); g.setColour (white); g.fillEllipse (disc (i - P (iris, iris) * 0.4f, iris * 0.32f));
      if (lidL > -1 || lidR > -1) { Path l; l.startNewSubPath (c.x - 60, c.y - 70); l.lineTo (c.x + 60, c.y - 70); l.lineTo (c.x + r, c.y + lidR * r); l.quadraticTo (c.x, c.y + (lidL + lidR) * 0.5f * r + 10 * juce::jmax (0.0f, juce::jmin (lidL, lidR)), c.x - r, c.y + lidL * r); l.closeSubPath(); fill (g, l, C (0xffe8640f)); stroke (g, l, line, 6); } }
    g.setColour (line); g.drawEllipse (e, 6);
}
void brows (juce::Graphics& g, const char* d, float dy = 0) { auto p = shape (d); p.applyTransform (AffineTransform::translation (0, dy)); fill (g, p, line); stroke (g, p, line, 5); }
void plaster (juce::Graphics& g) { juce::Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::rotation (juce::degreesToRadians (-20.0f), 660, 372)); g.setColour (C (0xffffe3c4)); g.fillRoundedRectangle (646, 362, 54, 22, 9); g.setColour (C (0xfff0ae86)); g.fillRect (664, 363, 18, 20); g.setColour (line); g.drawRoundedRectangle (646, 362, 54, 22, 9, 5); }
void drop (juce::Graphics& g, P c, float s) { Path p = shape ("M0 0C14 18 10 34 0 34C-10 34 -14 18 0 0Z"); p.applyTransform (AffineTransform::scale (s).translated (c)); fill (g, p, C (0xffc9f2ff)); stroke (g, p, line, 4); }
Sprite sprite (R box, float scale, const std::function<void (juce::Graphics&)>& paint)
{
    Sprite s; s.box = box; s.scale = scale; s.im = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (box.getWidth() * scale)), juce::jmax (1, juce::roundToInt (box.getHeight() * scale)), true);
    juce::Graphics g (s.im); g.addTransform (AffineTransform::translation (P() - box.getPosition()).scaled (scale)); paint (g); return s;
}
}
void Sprite::draw (juce::Graphics& g, AffineTransform t, float alpha) const { if (alpha <= 0.003f) return; g.setOpacity (alpha); g.drawImageTransformed (im, AffineTransform::scale (1 / scale).translated (box.getPosition()).followedBy (t)); }

// ---------- what the controls wear ----------
static look::Paint fightPaint()
{
    look::Paint p; p.label = yellow; p.value = white; p.face = C (0xfff4f8ff); p.faceOver = white; p.faceOn = C (0xffffd91c); p.words = p.edge = navy; p.alarm = C (0xffd3121f); p.well = C (0xff060a20); p.wellLit = C (0xff16225a); p.wellWords = white;
    p.handle = C (0xffff5a4a); p.chip = white; p.chipOn = C (0xffffd91c); p.chipMore = C (0xff3b52b8); p.chipMoreWords = white; p.round = 5; p.line = 2; return p;
}
FightLook::FightLook() : Look (fightPaint()) {}
juce::Font FightLook::words (float size, bool bold) const
{
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Avenir Next Condensed", bold ? "Heavy Italic" : "Bold", size * 1.27f));
   #elif JUCE_WINDOWS
    return juce::Font (juce::FontOptions ("Arial Narrow", size * 1.12f, bold ? juce::Font::bold | juce::Font::italic : juce::Font::bold));
   #else
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), size, bold ? juce::Font::bold | juce::Font::italic : juce::Font::bold));
   #endif
}
juce::Font FightLook::title (float size)
{
   #if JUCE_LINUX
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), size, juce::Font::bold));
   #else
    return juce::Font (juce::FontOptions ("Arial Black", size * 1.25f, juce::Font::plain));
   #endif
}
C FightLook::arm (int i) const { return i == 4 ? shades[4].light : shades[(size_t) i].base; }
void FightLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const C&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.5f); Path p; p.startNewSubPath (r.getX() + 5, r.getY()); p.lineTo (r.getRight(), r.getY()); p.lineTo (r.getRight() - 5, r.getBottom()); p.lineTo (r.getX(), r.getBottom()); p.closeSubPath(); p = p.createPathWithRoundedCorners (4);
    const bool on = b.getToggleState() || down; auto q = on ? ::down (0, r.getBottom(), { { 0, C (0xfffff6a8) }, { 0.5, C (0xffffd91c) }, { 1, C (0xffffae00) } }) : ::down (0, r.getBottom(), { { 0, white }, { 0.5, over ? white : C (0xffdfe8fb) }, { 1, over ? C (0xffd3e0fb) : C (0xffb4c6ec) } });
    if (! b.isEnabled()) q.multiplyOpacity (0.45f); g.setGradientFill (q); g.fillPath (p); stroke (g, p, b.hasKeyboardFocus (true) ? yellow : navy, b.hasKeyboardFocus (true) ? 3.0f : 2.0f);
}
void FightLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) { g.setColour (navy.withAlpha (b.isEnabled() ? 1.0f : 0.6f)); g.setFont (words (b.getHeight() > 40 ? 23.0f : 19.0f, true)); g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (5, 1), juce::Justification::centred, 1, 0.75f); }

// ---------- the ring ----------
Ring::Ring (Board& b) : Scene (b, W, H) { blank = navy; finest = 1.5f; wanted = 1.5f; notes.fill (-99); arms.ride = { 3, 2, 1, 0 }; arms.crash = { 6, 7, 5, 4 }; for (auto& f : fists) f.lift.x = f.whip.x = 1; words(); }
void Ring::words()
{
    const auto outline = [] (const juce::Font& f, const String& s, R r) { juce::GlyphArrangement a; a.addFittedText (f, s, r.getX(), r.getY(), r.getWidth(), r.getHeight(), juce::Justification::centred, 1, 0.7f); Path p; a.createPath (p); return p; };
    for (int i = 0; i < octo::kDrums; ++i) if (const int n = juce::roundToInt (proc.value (i, "note")); n != notes[(size_t) i])
    {
        notes[(size_t) i] = n; ++lettering; names[(size_t) i] = outline (FightLook::title (20), octo::arms()[(size_t) i].name, { -62, 34, 124, 28 });
        noteNames[(size_t) i] = outline (FightLook().words (20, false), n < 0 ? String ("no note") : juce::MidiMessage::getMidiNoteName (n, true, true, 3), { -60, 60, 120, 24 });
    }
}
int Ring::drumAt (P p) const
{
    p.y += kTop; const int m = mode; if (m == mixer) return -1;
    for (int i = octo::kArms; i < octo::kDrums; ++i) { float s; const P c = p - hung (i, m, &s); if (juce::square (c.x / (92 * s)) + juce::square (c.y / (52 * s)) < 1) return i; }
    if (p.y > 462) { const int i = juce::roundToInt ((p.x - 78) / 138); return i >= 0 && i < octo::kArms && std::abs (p.x - drumX (i)) < 69 ? i : -1; }
    return -1;
}
float Ring::middle (int i, P p) const { return 1 - 0.7f * juce::jmin (1.0f, std::abs (p.x - spot (i, mode).x) / 62); }
P Ring::hung (int i, int m, float* size) { if (size != nullptr) *size = m == sound ? 0.66f : 1.0f; const bool ride = i == octo::kRideDrum; return m == sound ? P (ride ? 824.0f : 1052.0f, 150) : P (ride ? 214.0f : 906.0f, 172); }
P Ring::spot (int i, int m) const { return i >= octo::kArms ? hung (i, m) : m == mixer ? P ((float) channelX (i) + 55, 392) : P (drumX (i), 470); }
static int ring3 (int i) { return (int) (std::abs ((float) i - 3.5f) - 0.5f); }      // 0 for the two in the middle, 3 for the ends

void Ring::strike (int i, float v)
{
    const int m = mode; const P where = spot (i, m); const bool cymbal = i >= octo::kArms;
    auto& f = fists[(size_t) arms.strike (i, now)]; const float side = where.x < 560 ? -1.0f : 1.0f, far = juce::jmin (1.0f, std::abs (where.x - 560) / 483);
    if (cymbal) { f.toward = i; f.reach.x = 1; f.reach.v = 0; } else { f.reach.x = f.reach.v = 0; f.lift.x = 0; f.lift.v = 0; f.hold = 0.030f + 0.030f * v; }
    f.whip.v += 9 * v; dips[(size_t) i].v += (cymbal ? -side * 6.5f : 330.0f) * (0.4f + v); spins[(size_t) i] = dice.nextFloat() * 0.5f - 0.25f;
    lookX = juce::jlimit (-13.0f, 13.0f, (where.x - 560) / 34); lookY = cymbal ? -12.0f : 13.0f; wince = juce::jmax (wince, v);
    duck.v += (i == 0 ? 330.0f : 150.0f) * (0.25f + v); sideways.v += side * (120 + 160 * far) * v; roll.v += side * (0.55f + 0.7f * far) * v; squash.v += (i == 0 ? 2.6f : 1.3f) * v; crabby.v += 60 * v;
    jump.v -= (i == 0 || i == 1 ? 150.0f : 50.0f) * v; if (i == 0 || i == 1 || v > 0.9f) shake = juce::jmax (shake, (i == 0 ? 1.0f : 0.6f) * v * v);
    const int n = 2 + (int) (6 * v);
    for (int k = 0; k < n; ++k) { const float a = -kPi * (0.08f + 0.84f * dice.nextFloat()), s = 260 + 420 * v * dice.nextFloat(); sparks[nextSpark++ % sparks.size()] = { where, { s * std::cos (a), s * std::sin (a) }, 0, 0.28f + 0.3f * dice.nextFloat(), 6 + 7 * dice.nextFloat(), dice.nextFloat() * 6, 0 }; }
    if (v > 0.75f && mode != sound) for (int k = 0; k < 2; ++k) sparks[nextSpark++ % sparks.size()] = { { 560 - side * (150 + 40 * dice.nextFloat()), 170 + 90 * dice.nextFloat() }, { -side * (120 + 160 * dice.nextFloat()), -190 - 120 * dice.nextFloat() }, 0, 0.8f, 0.5f + 0.35f * dice.nextFloat(), 0, 1 };
}
void Ring::move (float dt)
{
    words(); drawnMode = mode; chosen = proc.chosen; spin += dt * (0.05f + 0.25f * frenzy); shakeSeed += dt * 60;
    arms.settle (now); for (int i = 0; i < octo::kDrums; ++i) for (int k = 0; k < 4; ++k) { if (i < octo::kArms) dips[(size_t) i].step (0, 32, 0.24f, dt / 4); else dips[(size_t) i].step (0, 11, 0.10f, dt / 4); }
    for (int i = 0; i < octo::kArms; ++i)
    {
        auto& f = fists[(size_t) i]; const auto& l = limbs[(size_t) i]; const float s = since (i), d = due (i);
        // It knows when the next one is coming if it has been keeping time: back it goes, and then over the top.
        float up = s < 0.13f ? 1.35f + 0.75f * l.power : 1.0f, stiff = s < 0.35f ? 30.0f : 15.0f;
        if (d < 0.20f && d > 0.030f) { up = 2.15f; stiff = 24; } else if (d <= 0.030f && d > -0.03f) { up = 0.35f; stiff = 60; }
        if (l.muted || l.empty) up = 0.75f;
        if (f.hold > 0) f.hold -= dt; else for (int k = 0; k < 4; ++k) f.lift.step (up, stiff, 0.42f, dt / 4);
        f.lift.x = juce::jlimit (0.0f, 2.6f, f.lift.x);
        for (int k = 0; k < 4; ++k) { f.whip.step (f.lift.x, 19, 0.3f, dt / 4); f.reach.step (arms.at[(size_t) i] == i ? 0.0f : 1.0f, 17, 0.8f, dt / 4); }
    }
    for (int k = 0; k < 4; ++k)
    {
        const float q = dt / 4, t = (float) now; duck.step (5 * std::sin (t * 2.3f), 17, 0.36f, q); sideways.step (9 * std::sin (t * 1.15f) * (1 - drowsy), 14, 0.42f, q); roll.step (0.020f * std::sin (t * 1.15f + 0.6f) + 0.06f * drowsy, 15, 0.36f, q);
        squash.step (0.010f * std::sin (t * 2.3f), 22, 0.30f, q); jump.step (0, 15, 0.45f, q); crabby.step (0, 14, 0.4f, q);
        const bool bored = now - hitLast > 1.6; gazeX.step (over >= 0 && bored ? (spot (over, drawnMode).x - 560) / 34 : bored ? 7 * std::sin (t * 0.6f) : lookX, 26, 0.8f, q); gazeY.step (over >= 0 && bored ? (over < octo::kArms ? 14.0f : -10.0f) : bored ? 4.0f : lookY, 26, 0.8f, q);
    }
    shake *= std::exp (-dt * 9); wince *= std::exp (-dt * 9);
    for (auto& s : sparks) if (s.age < s.life) { s.age += dt; s.v.y += (s.kind == 1 ? 900.0f : 1100.0f) * dt; s.at += s.v * dt; s.turn += dt * 9; }
    for (auto& f : flashes) if (f.age < 1) f.age += dt * 6;
    flashOwed += dt * (0.25f + heat * 0.35f + 9 * frenzy) * (1 - drowsy); while (flashOwed > 1) { flashOwed -= 1; flashes[nextFlash++ % flashes.size()] = { { dice.nextFloat() * 1120, 165 + 120 * dice.nextFloat() }, 0 }; }
}
AffineTransform Ring::body() const
{
    const float q = juce::jlimit (-0.12f, 0.12f, squash.x), sc = drawnMode == sound ? 0.62f : 1 + 0.07f * frenzy; const P at = drawnMode == sound ? P (938, 392) : drawnMode == mixer ? P (560, 424) : P (560, 440 + 14 * drowsy);
    return AffineTransform::translation (-560, -540).scaled (sc * (1 + q), sc * (1 - q)).rotated (roll.x).translated (at + P (0, 100 * sc) + P (sideways.x, juce::jlimit (-16.0f, 40.0f, duck.x)) * sc);
}
P Ring::glove (int i, float& size, float& turn, float& flat) const
{
    const auto& f = fists[(size_t) i]; const auto& l = limbs[(size_t) i]; const int k = ring3 (i); const float side = i < 4 ? -1.0f : 1.0f, x = gloveX (i), low = juce::jmin (1.0f, f.lift.x), high = juce::jmax (0.0f, f.lift.x - 1);
    static constexpr float guard[] { 432, 428, 414, 408 }, tired[] { 442, 436, 420, 410 }; const bool ledge = drawnMode == mixer;
    const float bobbing = 3 * std::sin ((float) now * 2.3f + (float) i * 1.7f) * (1 - drowsy), rest = ledge ? (k == 0 ? 402.0f : 386.0f) : mix (guard[k], tired[k], drowsy) + bobbing;
    const float land = 1.12f + 0.40f * l.power; size = ledge ? mix (1.12f + 0.12f * l.power, 0.93f, low) : mix (land, 1.0f, std::sqrt (low)) + 0.14f * high; turn = side * mix (0.0f, -0.10f, low) - side * 0.40f * high; flat = 1 - 0.20f * juce::jmax (0.0f, 1 - f.lift.x * 5) * l.power;
    return { x - side * 16 * high, mix (ledge ? 392.0f : 450.0f, rest, low) - (ledge ? 60.0f : k == 0 ? 52.0f : 96.0f) * high };
}
void Ring::limb (juce::Graphics& g, int i, bool gloveOnly)
{
    const int k = ring3 (i); const float side = i < 4 ? -1.0f : 1.0f, x = gloveX (i); float size, turn, flat; const P h = glove (i, size, turn, flat); const auto& f = fists[(size_t) i]; const auto b = body();
    const bool ledge = drawnMode == mixer, idle = limbs[(size_t) i].muted || limbs[(size_t) i].empty; const float swing = f.whip.x - 1, up = juce::jmax (0.0f, f.lift.x - 1);
    const bool lifted = k == 0 && (since (i) < 0.30f || up > 0.45f);         // the middle two come over the top only when they mean it
    const auto on = [&] (P p) { return p.transformedBy (b); };
    if (const float r = juce::jlimit (0.0f, 1.0f, f.reach.x); r > 0.04f)       // an uppercut, for the cymbals: straight there, and back in its own time
    {
        const P there = hung (f.toward, drawnMode) + P (0, 84), at = P (mix (h.x, there.x, r), mix (h.y, there.y, r)); const float big = mix (size, 1.12f, r), lean = 0.12f * side * r, arc = std::sin (kPi * r);
        if (gloveOnly) { gloveUp.draw (g, AffineTransform::scale (big * (at.x > 560 ? -1.0f : 1.0f), big).rotated (lean).translated (at), 1); return; }
        const P d = at + P (-std::sin (lean), 1) * (44 * big), a = on ({ 560 + side * (k == 0 ? 70.0f : 120.0f), k == 0 ? 440.0f : 430.0f });
        paintArm (g, a, { mix (a.x, d.x, 0.45f), a.y + 30 + 40 * arc }, d + P (-side * 10, 90 + 30 * arc), d, k == 0 ? 60.0f : 78.0f, 44); return;
    }
    if (gloveOnly)
    {
        const auto t = AffineTransform::scale (size * (x > 560 ? -1.0f : 1.0f), size * flat).rotated (turn + (f.lift.x < 0.4f ? spins[(size_t) i] * 0.4f : 0.0f)).translated (h);
        (k == 0 && ! lifted ? gloveUp : gloveDown).draw (g, t, 1); if (idle) { g.setColour (navy.withAlpha (0.45f)); g.fillEllipse (disc (h, 42 * size)); }
        return;
    }
    const P wrist = h + P (-std::sin (turn), -std::cos (turn)).withY (-std::cos (turn)) * (44 * size) + P (std::sin (turn) * 44 * size * 2, 0);
    if (k == 0)
    {
        if (lifted) paintArm (g, on ({ 560 + side * 66, 452 }), on ({ 560 + side * 74, 392 - 40 * up }), { x + side * 4, wrist.y - 44 - 20 * swing }, wrist, 50, 40);
        else paintArm (g, { x + side * 46, 640 }, { x + side * 30, 580 }, { x, 540 }, { x, h.y + 40 }, 50, 44);
        return;
    }
    static constexpr float from[] { 0, 446, 410, 372 }, fromL[] { 0, 410, 380, 350 }, top[] { 0, 316, 282, 276 }, topT[] { 0, 340, 318, 308 }, topL[] { 0, 300, 240, 200 }, out[] { 0, 190, 240, 330 };
    const float t = (ledge ? topL[k] : mix (top[k], topT[k], drowsy)) - 34 * swing;
    paintArm (g, on ({ 560 + side * 120, (ledge ? fromL[k] : from[k]) }), P (560 + side * out[k], t - 10 * (float) k + 10) + P (sideways.x, 0), { x + side * (8 + 26 * up), juce::jmin (t, wrist.y - 30) }, wrist);
}
void Ring::sprites (float scale)
{
    scale = juce::jlimit (1.0f, 2.0f, scale); if (std::abs (scale - spriteScale) > 0.01f)
    {
        spriteScale = scale; lettered = -1; const R all (-20, 90, 1160, 520);
        const auto sky = sprite (all, scale, [&] (auto& g) { g.setGradientFill (down (90, 600, { { 0, C (0xff050a26) }, { 0.6, C (0xff16348f) }, { 1, C (0xff2a5ccc) } })); g.fillRect (all); });
        const auto crowd = [&] (std::array<C, 3> cs, int cheering) { return sprite ({ -40, 100, 1200, 330 }, 0.42f, [&] (auto& g)       // drawn small, so it is out of focus
        {
            for (int r = 0; r < 3; ++r) for (int i = 0; i < 21; ++i)
            {
                const float x = -40.0f + (float) i * 64 + (float) r * 21, y = 196.0f + (float) r * 44 - (cheering == 2 ? (float) ((i * 7 + r) % 4) * 7 : 0); g.setColour (cs[(size_t) ((i + r) % 3)]); const auto k = (float) ((i * 3 + r) % 4);
                if ((i + r) % cheering == 0) for (float q : { -1.0f, 1.0f }) { Path p; p.addQuadrilateral (x + q * 24, y + 34, x + q * 36, y - 22, x + q * 24, y - 24, x + q * 10, y + 20); g.fillPath (p); }
                g.fillEllipse (R (40 + 4 * k, 46 - 2 * k).withCentre ({ x, y })); Path p; p.startNewSubPath (x - 32, y + 120); p.quadraticTo (x - 32, y + 18, x, y + 18); p.quadraticTo (x + 32, y + 18, x + 32, y + 120); p.closeSubPath(); g.fillPath (p); if (k == 1) { Path hat; hat.addTriangle (x - 8, y - 18, x + 4, y - 42, x + 14, y - 16); g.fillPath (hat); }
            }
        }); };
        const auto crowdBlue = crowd ({ C (0xff0d1f63), C (0xff122a7c), C (0xff0a184f) }, 5); crowdRed = crowd ({ C (0xff8a1420), C (0xffa81c22), C (0xff741020) }, 2);
        const auto lights = sprite (all, scale * 0.5f, [&] (auto& g)
        {
            for (auto [x, dx] : { std::pair { 110.0f, 150.0f }, { 330.0f, 90.0f }, { 790.0f, -90.0f }, { 1010.0f, -150.0f } }) { Path p; p.addQuadrilateral (x - 16, 112, x + 16, 112, x + dx + 120, 520, x + dx - 120, 520); g.setGradientFill (down (112, 520, { { 0, C (0x8cdff2ff) }, { 1, C (0x008fc8ff) } })); g.fillPath (p); }
            for (float x : { 110.0f, 220.0f, 330.0f, 790.0f, 900.0f, 1010.0f }) { g.setGradientFill (glowAt ({ x, 114 }, 58)); g.fillEllipse (disc ({ x, 114 }, 58)); }
        });
        const auto floor = [&] (bool hot) { return sprite ({ -20, 270, 1160, 342 }, scale, [&] (auto& g)
        {
            const Path p = shape ("M-20 392Q560 372 1140 392V612H-20Z"); if (hot) g.setColour (C (0xffffe88a)); else { juce::ColourGradient q (C (0xffe6f6ff), 560, 420, C (0xff28559f), 1240, 420, true); q.addColour (0.5, C (0xff7fb8ee)); g.setGradientFill (q); } g.fillPath (p); shapeLine (g, "M-20 392Q560 372 1140 392", 5, navy);
            for (auto [y, b, h] : { std::tuple { 288.0f, C (0xffe3202b), C (0xffff8f86) }, { 326.0f, C (0xffeef3ff), white }, { 364.0f, C (0xff2468ff), C (0xff8fc0ff) } }) { const auto rope = [y = y] (float d) { Path r; r.startNewSubPath (-30, y + 6 + d); r.quadraticTo (560, y - 10 + d, 1150, y + 6 + d); return r; }; stroke (g, rope (0), navy, 17); stroke (g, rope (0), b, 11); stroke (g, rope (-3), h, 3); }
        }); };
        const auto mat = floor (false); matHot = floor (true);
        for (size_t i = 0; i < calm.size(); ++i) calm[i] = sprite (all, scale, [&] (auto& g) { sky.draw (g); crowdBlue.draw (g, AffineTransform::translation (0, -6 * (float) i)); lights.draw (g); mat.draw (g); });
        head = sprite ({ 340, 86, 500, 466 }, scale, paintHead); gloveDown = sprite ({ -72, -72, 144, 144 }, scale * 1.4f, [] (auto& g) { paintFist (g, false); }); gloveUp = sprite ({ -72, -72, 144, 144 }, scale * 1.1f, [] (auto& g) { paintFist (g, true); });
        const Path barrel = shape ("M-64 0V80A64 17 0 0 0 64 80V0Z"); chosenDrum = sprite ({ -80, -34, 160, 150 }, scale, [&] (auto& g) { stroke (g, barrel, yellow, 22); g.setColour (yellow); g.drawEllipse (-64, -18, 128, 36, 22); });
        screen = sprite ({ 10, 96, 760, 356 }, scale, [] (auto& g) { shapeLine (g, "M150 96V124M640 96V124", 14, navy); Path f; f.addRoundedRectangle (24, 122, 732, 318, 16); cel (g, f, { C (0xffc7d2ee), C (0xff8496c8), white }, { -8, -8 }, { -3, -2 }, 6, navy); });
    }
    if (lettered == lettering) return;
    lettered = lettering; const Path barrel = shape ("M-64 0V80A64 17 0 0 0 64 80V0Z");
    for (size_t i = octo::kArms; i < octo::kDrums; ++i) barrels[i] = sprite ({ -100, -62, 200, 124 }, scale, [&] (auto& g)
    {
        const auto& c = shades[i]; Path dish; dish.addEllipse (-90, -48, 180, 96);
        cel (g, dish, c, { 0, -9 }, { 0, -3 }, 6, navy); g.setColour (c.shade.withAlpha (0.55f)); for (float q : { 78.0f, 64.0f }) g.drawEllipse (R (2 * q, 1.04f * q).withCentre ({ 0, -4 }), 2.5f);
        Path shine; shine.startNewSubPath (-10, -8); shine.lineTo (-88, -30); shine.lineTo (-66, -44); shine.closeSubPath(); shine.startNewSubPath (10, -8); shine.lineTo (88, 12); shine.lineTo (70, 30); shine.closeSubPath(); { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (dish); fill (g, shine, c.light.withAlpha (0.55f)); }
        Path bell; bell.addEllipse (-27, -36, 54, 28); cel (g, bell, { c.light, c.base, white }, { 0, -5 }, { 0, -2 }, 4, navy); g.setColour (navy); g.fillEllipse (disc ({ 0, -25 }, 4));
        const C w = lightWords ((int) i) ? white : navy; for (const auto& [from, up] : { std::pair { &names[i], -42.0f }, { &noteNames[i], -48.0f } }) { auto p = *from; p.applyTransform (AffineTransform::translation (0, up)); if (lightWords ((int) i)) stroke (g, p, navy, 5); fill (g, p, w); }
    });
    for (int i = 0; i < octo::kArms; ++i) barrels[(size_t) i] = sprite ({ -74, -26, 148, 134 }, scale, [&] (auto& g)
    {
        const auto& c = shades[(size_t) i]; cel (g, barrel, c, { -20, 0 }, { -6, 0 }, 5, navy); g.setColour (c.light); g.drawLine (-55, 24, -55, 74, 6);
        g.setColour (C (0xffc7d2ee)); g.fillEllipse (-67, -19, 134, 38); g.setColour (navy); g.drawEllipse (-67, -19, 134, 38, 5); g.setColour (white); g.fillEllipse (-57, -15, 114, 26); shapeLine (g, "M-40 3Q0 12 44 2", 4, C (0xffa9c0ea));
        const C w = lightWords (i) ? white : navy; for (const auto* p : { &names[(size_t) i], &noteNames[(size_t) i] }) { if (lightWords (i)) stroke (g, *p, navy, 5); fill (g, *p, w); }
    });
}
void Ring::arena (juce::Graphics& g)
{
    const float bounce = juce::jlimit (-26.0f, 4.0f, jump.x) - 7 * juce::jmin (1.0f, heat / 8) * std::abs (std::sin ((float) now * 7)); const R all (-20, 90, 1160, 520);
    const auto flicker = [&] { for (const auto& f : flashes) if (f.age < 1) { const float r = 34 * (1 - f.age); fill (g, star (f.at, r, 4, 0.4f), white.withAlpha (1 - f.age * 0.6f)); g.setColour (white.withAlpha (0.35f * (1 - f.age))); g.fillEllipse (disc (f.at, r * 0.8f)); } };
    // Sky, crowd, lights and ropes are one picture, or every frame would lay five of them over each other. There is one for each height the crowd jumps to.
    if (frenzy < 1) { juce::Graphics::ScopedSaveState s (g); g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); calm[(size_t) juce::jlimit (0, (int) calm.size() - 1, juce::roundToInt (-bounce / 6))].draw (g); }
    if (drowsy < 0.5f && frenzy <= 0) flicker();
    if (frenzy > 0)
    {
        if (frenzy < 1) g.beginTransparencyLayer (frenzy);
        g.setColour (C (0xffff8a00)); g.fillRect (-20, 90, 1160, 320); static const std::array<C, 3> cs { C (0xfffff6a8), C (0xffffd91c), white };
        for (int i = 0; i < 30; ++i) { const float a = (float) i * kPi / 15 + (float) (i % 3) * 0.05f + spin, w = 0.035f + (float) (i % 4) * 0.016f; Path p; p.addTriangle ({ 560, 330 }, P (560, 330) + P (std::cos (a - w), std::sin (a - w)) * 700.0f, P (560, 330) + P (std::cos (a + w), std::sin (a + w)) * 700.0f); fill (g, p, cs[(size_t) (i % 3)]); }
        crowdRed.draw (g, AffineTransform::translation (0, bounce * 1.4f)); flicker(); matHot.draw (g);
        if (frenzy < 1) g.endTransparencyLayer();
    }
    if (drowsy > 0.01f)
    {
        g.setColour (C (0xff030716).withAlpha (0.62f * drowsy)); g.fillRect (all); Path p; p.addQuadrilateral (536, 100, 584, 100, 850, 600, 270, 600);
        g.setGradientFill (down (100, 600, { { 0, C (0xffdff2ff).withAlpha (0.42f * drowsy) }, { 1, C (0xff8fc8ff).withAlpha (0.08f * drowsy) } })); g.fillPath (p); if (drawnMode == fight) crab (g);
    }
}
void Ring::crab (juce::Graphics& g)       // comes out with the towel when nobody has played for a while
{
    juce::Graphics::ScopedSaveState s (g); const float wave = std::sin ((float) now * 5); g.addTransform (AffineTransform::scale (1.12f).translated (236, 250 + 160 * (1 - drowsy) + 3 * wave));
    const C shell (0xffff5a4a); const auto leg = [&] (const char* d, float q) { auto p = shape (d); p.applyTransform (AffineTransform::scale (q, 1)); stroke (g, p, line, 14); stroke (g, p, shell, 7); };
    for (float q : { -1.0f, 1.0f }) { leg ("M16 24L26 46", q); leg ("M28 18L42 38", q); leg ("M30 0Q52 -10 48 -36", q); }
    auto towel = shape ("M46 -52C70 -70 84 -44 108 -62L112 -22C88 -6 72 -30 50 -14Z"); towel.applyTransform (AffineTransform::rotation (0.28f * wave, 48, -34)); fill (g, towel, white); stroke (g, towel, line, 4.5f);
    for (float q : { -1.0f, 1.0f }) { auto p = shape ("M48 -34C30 -42 32 -64 42 -66L48 -52L56 -67C68 -60 66 -40 48 -34Z"); p.applyTransform (AffineTransform::scale (q, 1)); fill (g, p, shell); stroke (g, p, line, 4.5f); }
    g.setColour (shell); g.fillEllipse (-38, -17, 76, 50); g.setColour (line); g.drawEllipse (-38, -17, 76, 50, 5);
    for (float q : { -11.0f, 11.0f }) { g.setColour (line); g.drawLine (q, -12, q, -24, 6); g.setColour (white); g.fillEllipse (disc ({ q, -30 }, 9)); g.setColour (line); g.drawEllipse (disc ({ q, -30 }, 9), 4); g.fillEllipse (disc ({ q + 2, -28 }, 3.4f)); }
    fill (g, shape ("M0 18L-16 10V28ZM0 18L16 10V28Z"), line);
}
static void paintFace (juce::Graphics& g, int mode, P gaze, float wild, float tired, float blink, float wince, float pant)
{
    const float shut = juce::jmax (blink, tired); const auto lid = [&] (float rest) { return juce::jlimit (-1.0f, 1.0f, mix (rest + 0.35f * wince, 0.55f, shut)); };
    if (wild > 0.5f)
    {
        const float gape = 1 + 0.10f * std::sin (pant * 9) + 0.10f * wince; paintEye (g, { 488, 312 }, gaze * 0.8f, 50, 13, -1.1f + 2 * blink, -1.1f + 2 * blink); paintEye (g, { 632, 312 }, gaze * 0.8f, 50, 13, -1.1f + 2 * blink, -1.1f + 2 * blink);
        brows (g, "M410 232Q476 226 552 274L542 298Q474 256 414 258ZM710 232Q644 226 568 274L578 298Q646 256 706 258Z", 7 * wince);
        juce::Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::scale (1, gape, 560, 366)); const auto mouth = shape ("M466 372Q560 346 654 372Q674 470 560 474Q446 470 466 372Z"); fill (g, mouth, C (0xff5a0716)); fill (g, shape ("M500 456Q560 414 620 456Q560 478 500 456Z"), C (0xffff6a7c)); fill (g, shape ("M474 376Q560 352 646 376L644 402Q560 382 476 402Z"), C (0xff2f7bff)); shapeLine (g, "M482 381Q560 360 610 370", 6, C (0xffbfe0ff)); stroke (g, mouth, line, 8); return;
    }
    if (tired > 0.5f)
    {
        for (float x : { 494.0f, 626.0f }) { const R e = R (88, 80).withCentre ({ x, 316 }); g.setColour (C (0xffe8640f)); g.fillEllipse (e); g.setColour (line); g.drawEllipse (e, 6); Path p; p.startNewSubPath (x - 40, 326); p.quadraticTo (x, 350, x + 40, 326); stroke (g, p, line, 8); }
        brows (g, "M436 272Q480 250 530 262L532 278Q484 268 442 288ZM684 272Q640 250 590 262L588 278Q636 268 678 288Z"); const float o = 1 + 0.25f * std::sin (pant * 2.6f); juce::Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::scale (1, o, 560, 392)); const auto m = shape ("M520 392Q560 376 600 392Q604 420 560 420Q516 420 520 392Z"); fill (g, m, C (0xff5a0716)); stroke (g, m, line, 7); return;
    }
    if (mode == Ring::mixer) { paintEye (g, { 494, 316 }, gaze + P (0, 6), 48, 20, lid (-1.1f), lid (-1.1f)); paintEye (g, { 626, 316 }, gaze + P (0, 6), 48, 20, lid (-1.1f), lid (-1.1f)); brows (g, "M432 262Q480 232 536 250L534 268Q484 254 438 280ZM688 262Q640 232 584 250L586 268Q636 254 682 280Z", 12 * wince); shapeLine (g, "M526 398Q562 386 598 402", 8); }
    else if (mode == Ring::sound) { paintEye (g, { 494, 316 }, P (-22, 8) + gaze * 0.3f, 48, 20, lid (-0.35f), lid (-0.50f)); paintEye (g, { 626, 316 }, P (-22, 8) + gaze * 0.3f, 48, 20, lid (-0.35f), lid (-0.50f)); brows (g, "M432 268Q480 244 536 262L534 280Q484 266 438 288ZM688 246Q640 222 584 244L586 262Q636 244 682 264Z", 12 * wince); shapeLine (g, "M510 398Q560 420 612 384", 9); }
    else
    {
        paintEye (g, { 494, 318 }, gaze, 44, 19, lid (-0.72f), lid (0.0f)); paintEye (g, { 626, 318 }, gaze, 44, 19, lid (0.0f), lid (-0.72f)); brows (g, "M424 262Q480 262 540 306L532 326Q478 290 426 286ZM696 262Q640 262 580 306L588 326Q642 290 694 286Z", 9 * wince);
        cel (g, shape ("M484 384Q560 366 636 384Q640 424 560 424Q480 424 484 384Z"), teeth, { -10, -6 }, { 0, 0 }, 7); for (const char* d : { "M516 382V420", "M546 378V423", "M576 378V423", "M606 382V420" }) shapeLine (g, d, 4); shapeLine (g, "M470 378L486 388M650 378L634 388");
    }
    plaster (g);
}
void Ring::bursts (juce::Graphics& g)
{
    for (int i = 0; i < octo::kDrums; ++i)
    {
        const float s = since (i), v = limbs[(size_t) i].power; if (s > 0.24f || limbs[(size_t) i].muted) continue; const bool cymbal = i >= octo::kArms; float small = 1; const P c = cymbal ? hung (i, drawnMode, &small) + P (0, 40 * small) : P (gloveX (i), drawnMode == mixer ? 372.0f : 428.0f);
        if (s < 0.10f && drawnMode == fight && ! cymbal) { const float a = (1 - s / 0.10f) * v; Path p; p.startNewSubPath (c.x - 10, 200); p.quadraticTo (c.x - 36, 330, c.x - 44, 440); p.lineTo (c.x + 44, 440); p.quadraticTo (c.x + 36, 330, c.x + 10, 200); p.closeSubPath(); g.setGradientFill (down (200, 440, { { 0, white.withAlpha (0.0f) }, { 1, white.withAlpha (0.9f * a) } })); g.fillPath (p); }
        const float in = juce::jmin (1.0f, 0.62f + s / 0.05f), out = s < 0.10f ? 1.0f : 1 - (s - 0.10f) / 0.14f, big = (0.62f + 0.80f * v) * in * std::sqrt (juce::jmax (0.0f, out)) * (drawnMode == mixer ? 0.7f : cymbal ? (small < 1 ? 0.42f : 0.8f) : 1.0f), t = spins[(size_t) i];
        for (int a = 0; a < 12; ++a) { const float q = -kPi * ((float) a + 0.5f) / 12 + t * 0.3f, fly = 1 + 1.4f * s; const P way (std::cos (q), 0.78f * std::sin (q)); if (const auto tip = c + way * (170 * big * fly); std::abs (tip.x - 560) < 190 && tip.y < 440) continue;       /* not across the face */ g.setColour (white.withAlpha (juce::jlimit (0.0f, 1.0f, out))); g.drawLine ({ c + way * (100 * big * fly), c + way * ((136 + (float) (a % 3) * 18) * big * fly) }, 6.0f - (float) (a % 2) * 2); }
        const auto o = star (c, 104 * big, 11, t); fill (g, o, C (0xffff7a00)); stroke (g, o, line, 6); fill (g, star (c, 84 * big, 11, t + 0.1f), yellow); fill (g, star (c, 58 * big, 9, t + 0.2f), white);
    }
}
void Ring::cymbals (juce::Graphics& g)        // on chains from the lights
{
    for (int i = octo::kArms; i < octo::kDrums; ++i)
    {
        const auto n = (size_t) i; float size; const P at = hung (i, drawnMode, &size); const float swing = juce::jlimit (-0.5f, 0.5f, dips[n].x), lean = i == octo::kRideDrum ? -0.10f : 0.10f; const P c = at + P (swing * 26, -std::abs (swing) * 14) * size;
        const auto t = AffineTransform::scale (size).rotated (lean + swing).translated (c); const P bell = P (0, -34).transformedBy (t);
        { Path chain; chain.startNewSubPath (at.x, 88); chain.lineTo (bell); stroke (g, chain, navy, 9 * size); g.setColour (gold); const float l = bell.getDistanceFrom ({ at.x, 88 }); for (float q = 4; q < l; q += 11 * size) g.fillEllipse (disc (P (at.x, 88) + (bell - P (at.x, 88)) * (q / l), 3.6f * size)); }
        const auto dish = [&] (float grow) { Path p; p.addEllipse (-90 - grow, -48 - grow, 180 + 2 * grow, 96 + 2 * grow); p.applyTransform (t); return p; };
        if (i == chosen) stroke (g, dish (4), yellow, 13 * size); barrels[n].draw (g, t); if (i == over && i != chosen) stroke (g, dish (2), white, 5 * size);
        if (limbs[n].muted || limbs[n].empty) fill (g, dish (2), navy.withAlpha (0.55f));
        if (const float s = since (i); s < 0.30f && ! limbs[n].muted) { const float q = s / 0.30f; stroke (g, dish (46 * q), shades[n].light.withAlpha (1 - q), 7 * (1 - q) + 1); }
    }
}
void Ring::drums (juce::Graphics& g)
{
    for (int i = 0; i < octo::kArms; ++i)
    {
        const auto n = (size_t) i; const float x = drumX (i), dip = juce::jlimit (-8.0f, 15.0f, dips[n].x), fat = 1 + dip * 0.006f; g.setColour (navy.withAlpha (0.45f)); g.fillEllipse (x - 70, 564, 140, 28);
        const auto t = AffineTransform::scale (fat, 1 - dip * 0.003f).translated (x, 486 + dip); if (i == chosen) chosenDrum.draw (g, t); barrels[n].draw (g, t); if (i == over && i != chosen) { g.setColour (white); g.drawEllipse (R (134 * fat, 38).withCentre ({ x, 486 + dip }), 5); }
        if (limbs[n].muted || limbs[n].empty) { Path p = shape ("M-66 0A66 19 0 0 1 66 0V80A64 17 0 0 1 -66 80Z"); p.applyTransform (t); fill (g, p, navy.withAlpha (0.55f)); }
        if (const float s = since (i); s < 0.25f && ! limbs[n].muted) { const float q = s / 0.25f; g.setColour (shades[n].light.withAlpha (1 - q)); g.drawEllipse (R (134 + 90 * q, 38 + 30 * q).withCentre ({ x, 486 + dip }), 7 * (1 - q) + 1); }
    }
}
void Ring::draw (juce::Graphics& g)
{
    sprites (wanted.load()); g.fillAll (navy); juce::Graphics::ScopedSaveState whole (g); 
    const float k = 8 * shake; g.addTransform (AffineTransform::translation (k * std::sin ((float) shakeSeed * 1.9f), k * std::cos ((float) shakeSeed * 2.7f)).followedBy (AffineTransform::scale (1 + 0.014f * shake, 1 + 0.014f * shake, 560, 380)).translated (0, -(float) kTop));
    arena (g); const auto b = body(); const bool aside = drawnMode == sound;
    if (aside)      // out of the way of the big screen, holding on to it
    {
        const float up = 26 * juce::jlimit (-0.4f, 1.0f, 1 - since (chosen) * 4); const P r (1080 + 5 * std::sin ((float) now * 2), 250 - up + 6 * std::sin ((float) now * 3.1f));
        paintArm (g, P (1000, 380), P (1062, 420), P (1090, 360), r + P (0, 30), 46, 28); paintArm (g, P (900, 392), P (850, 372), P (820, 312), P (788, 300), 44, 28); paintArm (g, P (900, 430), P (850, 436), P (826, 412), P (796, 408), 44, 28); gloveUp.draw (g, AffineTransform::scale (0.68f).rotated (0.14f).translated (r));
    }
    else for (int i = 0; i < octo::kArms; ++i) if (ring3 (i) != 0) limb (g, i, false);
    {
        juce::Graphics::ScopedSaveState s (g); g.addTransform (b); head.draw (g); paintFace (g, drawnMode, { gazeX.x, gazeY.x }, frenzy, drowsy, blink, wince, (float) now);
        if (drowsy > 0.6f) for (int i = 0; i < 3; ++i) { const float t = std::fmod ((float) now * 0.5f + (float) i * 0.37f, 1.0f); drop (g, P (i == 0 ? 420.0f : i == 1 ? 690.0f : 436.0f, (i == 0 ? 212.0f : i == 1 ? 330.0f : 360.0f) + 46 * t * t), 1 - 0.3f * t); }
    }
    if (! aside) for (int i : { 3, 4 }) if (drawnMode == fight || fists[(size_t) i].reach.x > 0.04f) limb (g, i, false);
    cymbals (g); bursts (g);
    if (drawnMode != mixer) drums (g);
    for (const auto& s : sparks) if (s.age < s.life) { const float left = 1 - s.age / s.life; if (s.kind == 1) drop (g, s.at, s.size); else { const auto p = star (s.at, s.size * (0.4f + left), 4, s.turn); fill (g, p, left > 0.5f ? white : yellow); } }
    if (aside)
    {
        screen.draw (g); const float pull = 3 * std::sin ((float) now * 2.3f); gloveDown.draw (g, AffineTransform::scale (0.66f).rotated (1.08f).translated (764 + pull, 290)); gloveDown.draw (g, AffineTransform::scale (0.66f).rotated (1.47f).translated (770 + pull, 406));
    }
    else for (int i : { 0, 7, 1, 6, 2, 5, 3, 4 }) limb (g, i, true);
    const Path nub = shape ("M414 96H706L700 100L676 112H444L420 100Z"); fill (g, nub, C (0xff0a1034)); shapeLine (g, "M414 100H420L444 112H676L700 100H706", 4, gold);
}
void Ring::poster (juce::Graphics& g)
{
    g.fillAll (C (0xffb00a18)); for (int i = 0; i < 18; ++i) { const float a = (float) i * kPi / 9; Path p; p.addTriangle ({ 290, 420 }, P (290, 420) + P (std::cos (a - 0.09f), std::sin (a - 0.09f)) * 1000.0f, P (290, 420) + P (std::cos (a + 0.09f), std::sin (a + 0.09f)) * 1000.0f); fill (g, p, C (0xffe3202b)); }
    { auto q = glowAt ({ 290, 400 }, 330); q.multiplyOpacity (0.6f); g.setGradientFill (q); g.fillEllipse (disc ({ 290, 400 }, 330)); }
    juce::Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::translation (-560, -440).scaled (0.74f).translated (286, 440));
    static constexpr float xs[] { 150, 262, 318, 300 }, ys[] { 30, 110, 250, 420 }, a[] { 330, 360, 400, 440 }, o[] { 210, 290, 330, 300 }, b[] { 330, 390, 460, 520 }, e[] { 30, 40, 30, 30 }, c[] { 190, 250, 370, 500 }, turn[] { 8, 14, 16, 10 };
    for (int i = 0; i < octo::kArms; ++i) { const int k = ring3 (i); const float q = i < 4 ? -1.0f : 1.0f, x = 560 + q * xs[k]; paintArm (g, { 560 + q * 110, a[k] }, { 560 + q * o[k], b[k] }, { x + q * e[k], c[k] }, { x, ys[k] + 44 }); }
    for (int i = 0; i < octo::kArms; ++i) { const int k = ring3 (i); const float q = i < 4 ? -1.0f : 1.0f; juce::Graphics::ScopedSaveState t (g); g.addTransform (AffineTransform::scale (-q * 1.02f, 1.02f).rotated (juce::degreesToRadians (q * turn[k])).translated (560 + q * xs[k], ys[k])); paintFist (g, true); }
    g.addTransform (AffineTransform::rotation (-0.05f, 560, 440)); paintHead (g);
    paintEye (g, { 494, 318 }, { 4, 8 }, 44, 19, -0.1f, -0.2f); paintEye (g, { 626, 318 }, { 4, 8 }, 44, 19, -0.2f, -0.1f); brows (g, "M432 272Q480 246 536 264L534 282Q484 268 438 292ZM690 246Q642 220 584 246L586 264Q638 244 684 264Z");
    cel (g, shape ("M486 380Q566 408 640 366Q636 432 566 434Q500 432 486 380Z"), teeth, { -8, -6 }, { 0, 0 }, 7); shapeLine (g, "M526 392V426M566 396V434M604 386V424", 4); plaster (g);
}

// ---------- lettering ----------
static void bigWords (juce::Graphics& g, const String& s, juce::Rectangle<int> r, float size, C c, C under = navy, float deep = 4, juce::Justification j = juce::Justification::centredLeft)
{
    juce::Graphics::ScopedSaveState st (g); g.addTransform (AffineTransform::shear (-0.14f, 0).translated (0.14f * (float) r.getCentreY(), 0)); g.setFont (FightLook::title (size));
    g.setColour (under); for (float d = deep; d > 0; d -= 1) g.drawFittedText (s, r.translated (0, juce::roundToInt (d)), j, 1, 0.7f); g.setColour (c); g.drawFittedText (s, r, j, 1, 0.7f);
}
static void words (juce::Graphics& g, const juce::Component& c, const String& s, juce::Rectangle<int> r, float size, C col, bool bold = false, juce::Justification j = juce::Justification::centredLeft) { g.setColour (col); g.setFont (look::wordsOf (c, size, bold)); g.drawFittedText (s, r, j, 1, 0.75f); }

// ---------- a channel of the mixer ----------
Channel::Channel (SkinView& v, int a) : view (v), arm (a), through (v.proc, OctoPunchProcessor::armId (a, "through"), "What this drum alone is played through")
{
    setTitle (octo::arms()[(size_t) a].name); const auto id = [a] (const char* s) { return OctoPunchProcessor::armId (a, s); };
    auto* f = ctls.add (new Ctl (v, id ("level"), "LEVEL", "How loud this drum is. Double-click for 0 dB.", Ctl::fader)); f->value.setJustificationType (juce::Justification::centred); f->valueSize = 17;
    for (const auto& s : { KnobSpec { "echo", "ECHO", "How much goes to the echo" }, { "cave", "CAVE", "How much goes to the cave" }, { "smash", "SMASH", "How much goes to the smasher, which puts a flattened copy underneath" }, { "pan", "PAN", "Left or right" } }) ctls.add (new Ctl (v, id (s.id), s.label, s.tip));
    for (auto* c : ctls) { c->arm = a; c->words = white; c->nameSize = 17; addAndMakeVisible (c); }
    f->place ({}, { 3, 50, 46, 206 }, { 5, 256, 100, 20 }); for (int j = 1; j < 5; ++j) { const int y = 2 + j * 50 - 2; ctls[j]->valueSize = 15; ctls[j]->value.setVisible (false); ctls[j]->place ({ 53, y, 56, 20 }, { 51, y + 21, 56, 22 }, { 51, y + 21, 1, 1 }); }
    addAndMakeVisible (through); through.setBounds (5, 281, 100, 29); for (auto [s, n] : { std::pair { &mute, "mute" }, { &solo, "solo" } }) { s->attach (*v.proc.apvts.getParameter (id (n))); addAndMakeVisible (s); } mute.setBounds (5, 316, 49, 34); solo.setBounds (56, 316, 49, 34);
}
void Channel::look_()
{
    through.show(); if (const bool c = view.proc.chosen == arm; c != chosen) { chosen = c; repaint(); }
    const float l = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (view.proc.engine.seen[(size_t) arm].loud.load(), -60.0f) + 42) / 45), was = ctls[0]->meter, to = juce::jmax (l, was - 0.05f); if (std::abs (to - was) > 0.004f) { ctls[0]->meter = to; ctls[0]->slider.repaint(); }
}
void Channel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2); g.setColour (C (chosen || dropping ? 0xff3b52b8 : 0xff23327e)); g.fillRoundedRectangle (r, 9); g.setColour (chosen ? yellow : night); g.drawRoundedRectangle (r, 9, chosen ? 4.0f : 3.0f);
    Path top; top.addRoundedRectangle (6, 6, 98, 38, 7); cel (g, top, shades[(size_t) arm], { -14, -8 }, { -4, -1 }, 3, navy);
    const auto n = dropping ? String ("DROP IT") : String (octo::arms()[(size_t) arm].name); const juce::Rectangle<int> w (7, 6, 96, 38); g.setFont (FightLook::title (16.5f)); if (lightWords (arm)) { g.setColour (navy); g.drawText (n, w.translated (0, 2), juce::Justification::centred, false); } g.setColour (lightWords (arm) ? white : navy); g.drawText (n, w, juce::Justification::centred, false);
}
void Channel::mouseDown (const juce::MouseEvent& e) { view.board.choose (arm); view.board.grabKeyboardFocus(); if (e.mods.isPopupMenu()) view.board.show (view.board.armMenu (arm), *this); else if (e.y < 48) view.proc.engine.tap (arm, 0.85f); }
void Channel::filesDropped (const juce::StringArray& s, int, int) { dropping = false; repaint(); view.board.choose (arm); const auto f = asFiles (s); if (anySound (f)) view.proc.load (arm, f, false); else view.proc.loadHeap (f); }

// ---------- tonight's card ----------
Bill::Bill (SkinView& v) : view (v)
{
    setOpaque (true); addAndMakeVisible (poster); addAndMakeVisible (port); port.setViewedComponent (&list, false); port.setScrollBarsShown (true, false); port.setScrollBarThickness (12); for (auto* b : { &open, &empty, &back }) addAndMakeVisible (b);
    open.onClick = [this] { view.board.browseKit(); }; empty.onClick = [this] { view.proc.emptyKit(); view.turnTo (Fight::ringPage); }; back.onClick = [this] { view.turnTo (Fight::ringPage); }; back.setToggleState (true, juce::dontSendNotification);
}
void Bill::Poster::paint (juce::Graphics& g)
{
    Ring::poster (g); const auto side = shape ("M652 0H1120V800H532Z"); g.setGradientFill (metal (0, 800)); g.fillPath (side); shapeLine (g, "M652 -5L531 805", 10, gold); fill (g, shape ("M0 672H551L532 800H0Z"), C (0xffffd91c)); shapeLine (g, "M0 672H548", 6, navy);
    bigWords (g, "OCTO PUNCH", { 24, 12, 580, 66 }, 50, yellow, C (0xff7a1400), 6); bigWords (g, "TONIGHT'S CARD", { 676, 16, 420, 46 }, 30, white);
}
void Bill::resized() { poster.setBounds (getLocalBounds()); port.setBounds (610, 74, 500, 594); open.setBounds (590, 684, 250, 48); empty.setBounds (846, 684, 256, 48); back.setBounds (582, 740, 520, 48); }
void Bill::look_()
{
    const auto n = view.proc.kitName(); const int s = view.proc.soundsChanged; if (n == now && s == sounds) return;
    const auto mine = view.proc.savedKits(); now = n; sounds = s;
    if (rows.isEmpty() || mine.size() != saved)
    {
        saved = mine.size(); rows.clear(); static constexpr const char* what[] { "Bouncy and close", "Short, bright, a bit broken", "Psychedelic hand percussion", "Everything is a can", "Long, deep and polite" };
        const auto add = [&] (const String& name, const String& w, std::function<void()> go) { auto* r = rows.add (new Row (name, w)); list.addAndMakeVisible (r); r->onClick = std::move (go); };
        const auto& f = octo::factoryKitNames(); for (int i = 0; i < f.size(); ++i) add (f[i], what[juce::jmin (i, 4)], [this, i] { view.proc.loadFactory (i); });
        for (const auto& m : mine) add (m, "One of yours", [this, m] { view.proc.loadKitFile (OctoPunchProcessor::kitFile (m)); });
        add ("My folder", "Ten sounds picked from your samples", [this] { view.board.reroll (-1); });
        list.setSize (486, rows.size() * 98); for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * 98, 486, 92);
    }
    for (auto* r : rows) { r->on = r->getName() == now; r->repaint(); } repaint();
}
void Bill::Row::paintButton (juce::Graphics& g, bool over, bool down)
{
    Path p; p.addQuadrilateral (14, 3, (float) getWidth() - 3, 3, (float) getWidth() - 14, (float) getHeight() - 3, 3, (float) getHeight() - 3); if (on || down) g.setGradientFill (power (0, (float) getHeight())); else g.setColour (C (over ? 0xff3b52b8 : 0xff23327e)); g.fillPath (p); stroke (g, p, on || hasKeyboardFocus (true) ? white : night, 4);
    const C c = on || down ? navy : white; g.setColour (c); g.setFont (FightLook::title (22)); g.drawFittedText (getName().toUpperCase(), 26, 8, getWidth() - (on ? 90 : 50), 32, juce::Justification::centredLeft, 1, 0.7f); words (g, *this, what, { 24, 40, getWidth() - 90, 26 }, 20, c);
    for (int q = 0; q < octo::kDrums; ++q) { const R r (22.0f + (float) q * 18, 70, 15, 10); g.setColour (shades[(size_t) q].base); g.fillRect (r); g.setColour (navy); g.drawRect (r, 1.5f); } if (on) words (g, *this, "IN", { getWidth() - 70, 30, 44, 32 }, 28, navy, true, juce::Justification::centred);
}
void Bill::paint (juce::Graphics& g)
{
    g.fillAll (C (0xffb00a18));
}
void Bill::paintOverChildren (juce::Graphics& g)
{
    if (! g.getClipBounds().intersects (juce::Rectangle<int> (0, 672, 540, 128))) return;
    int sounds_ = 0, drums = 0; for (int i = 0; i < octo::kDrums; ++i) if (const auto t = view.proc.takes (i)) { ++drums; sounds_ += t->list.size(); }
    bigWords (g, now.toUpperCase(), { 24, 682, 500, 56 }, 40, navy, C (0xffffd91c), 0); words (g, *this, String (drums) + (drums == 1 ? " drum, " : " drums, ") + String (sounds_) + (sounds_ == 1 ? " sound" : " sounds"), { 26, 742, 480, 34 }, 26, navy);
}

// ---------- the skin ----------
Fight::Fight (Board& b) : SkinView (b), ring (b), bill (*this)
{
    addAndMakeVisible (ring); addAndMakeVisible (press); addChildComponent (bill); for (int i = 0; i < octo::kDrums; ++i) addChildComponent (channels.add (new Channel (*this, i)));
    int x = 10; for (auto [n, tip] : { std::pair { "FIGHT", "The drummer, and what is done to the chosen sound" }, { "SOUND", "The chosen sound itself: its sample, its notes and how it plays" }, { "MIXER", "Everybody at once" }, { "EFFECTS", "The echo, the cave and the smasher" }, { "KIT", "The whole kit, and what it's played through" } })
    { const int w = String (n) == "EFFECTS" ? 88 : String (n) == "KIT" ? 58 : 76; tab (n, tip, tabs.size()).setBounds (x, 60, w, 34); x += w + 3; }
    press.setTooltip ("Work on this sound"); press.onClick = [this] { turnTo (soundPage); }; press.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    for (auto* list : { &knobs, &macros, &effects }) for (auto* c : *list) { c->words = white; c->nameSize = 19; c->valueSize = 19; c->value.setJustificationType (juce::Justification::centredRight); }
    addChildComponent (name); name.setTitle ("Kit"); name.setTooltip ("Every kit there is"); name.onClick = [this] { turnTo (billPage); };
}
void Fight::chosenChanged() {}
void Fight::layOut()
{
    proc.mixing = page == mixerPage; for (auto* t : tabs) t->setVisible (page != billPage); if (page == billPage) { bill.setBounds (getLocalBounds()); bill.setVisible (true); bill.now = {}; bill.sounds = -2; bill.look_(); bill.toFront (false); return; }
    ring.setMode (page == mixerPage ? Ring::mixer : page == soundPage ? Ring::sound : Ring::fight); ring.setBounds (0, Ring::kTop, Ring::W, page == mixerPage ? 312 : Ring::H); ring.setVisible (true); ring.toBack();
    put (prev, 404, 60, 28, 34); put (name, 434, 60, 150, 34); put (next, 586, 60, 28, 34); put (build, 622, 60, 70, 34); put (shuffle, 694, 60, 86, 34); put (folder, 782, 60, 78, 34); put (save, 862, 60, 58, 34); put (undo, 922, 60, 60, 34); put (skin, 984, 60, 56, 34); put (more, 1042, 60, 66, 34);
    const auto bar = [&] (Ctl& c, int col, int row) { const int bx = 334 + col * 262, y = 609 + row * 46; put (c, { bx, y, 84, 32 }, { bx + 84, y, 96, 32 }, { bx + 180, y, 66, 32 }); };
    if (page == mixerPage) { for (int i = 0; i < octo::kDrums; ++i) put (*channels[i], Ring::channelX (i), 440, 110, 356); return; }
    if (page == ringPage || page == soundPage) for (int i = 0; i < 12; ++i) bar (*knobs[i], i / 4, i % 4);
    if (page == ringPage) put (press, 0, 596, 280, 204);
    if (page == soundPage)
    {
        put (wave, 38, 134, 704, 294); put (reverse, 402, 398, 94, 30); put (lock, 500, 398, 60, 30); put (load, 564, 398, 72, 30); put (roll, 638, 398, 104, 30);
        juce::Component* eight[] { pickers[0], pickers[1], pickers[2], pickers[3], &note, &also, pickers[4] }; for (int j = 0; j < 7; ++j) put (*eight[j], 16 + (j % 2) * 146, 600 + (j / 2) * 49, 140, 47); put (mute, 162, 764, 68, 30); put (solo, 234, 764, 68, 30);
    }
    if (page == effectsPage) { put (time, 334, 640, 240, 48); bar (*effects[0], 0, 2); bar (*effects[1], 0, 3); for (int j = 0; j < 6; ++j) bar (*effects[2 + j], 1 + j / 3, 1 + j % 3); }
    if (page == kitPage) { for (int j = 0; j < 8; ++j) bar (*macros[j], j / 4, j % 4); bar (*effects[8], 2, 0); put (limit, 858, 656, 120, 38); put (match, 982, 656, 120, 38); put (channel, 858, 704, 244, 48); put (through, 20, 690, 236, 40); }
}
void Fight::look_()
{
    if (proc.mixing != (page == mixerPage)) { turnTo (proc.mixing ? mixerPage : ringPage); return; }
    SkinView::look_(); if (page == mixerPage) for (auto* c : channels) c->look_(); if (page == billPage) { bill.look_(); return; }
    if (name.getButtonText() != proc.kitName()) name.setButtonText (proc.kitName());
    for (size_t s = 0; s < 2; ++s)
    {
        const float l = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels ((s == 0 ? proc.engine.loudL : proc.engine.loudR).load(), -60.0f) + 42) / 45), to = juce::jmax (l, loud[s] - 0.035f); float br = bruise[s]; if (to >= br) { br = to; wait[s] = 14; } else if (--wait[s] < 0) br = juce::jmax (to, br - 0.02f);
        if (std::abs (to - loud[s]) + std::abs (br - bruise[s]) > 0.003f) repaint (s == 0 ? juce::Rectangle<int> (60, 10, 350, 46) : juce::Rectangle<int> (710, 10, 350, 46)); loud[s] = to; bruise[s] = br;
    }
    if (const auto n = ring.newsNow(); n != news) { news = n; repaint (0, 772, 330, 28); }
}
void Fight::health (juce::Graphics& g, bool right)
{
    const auto X = [right] (float q) { return right ? 1120 - q : q; }; const auto slab = [&] (float a, float b, float y0, float y1, float lean) { Path p; const float d = right ? -1.0f : 1.0f; juce::ignoreUnused (d); p.addQuadrilateral (X (a) + lean, y0, X (b) + lean, y0, X (b), y1, X (a), y1); return p; };
    const auto frame = slab (66, 398, 14, 50, 10); fill (g, frame, night); const float v = loud[right ? 1 : 0], b = bruise[right ? 1 : 0];
    if (b > v + 0.004f) fill (g, slab (398 - 330 * b, 398 - 330 * v, 18, 46, 8), C (0xffff3a30)); if (v > 0.01f) { g.setGradientFill (v > 0.93f ? danger (18, 46) : power (18, 46)); g.fillPath (slab (398 - 330 * v, 398, 18, 46, 8)); }
    g.setColour (night.withAlpha (0.55f)); for (int q = 1; q < 8; ++q) g.drawLine (X (66 + (float) q * 41) + 9, 16, X (66 + (float) q * 41), 48, 2.5f); stroke (g, frame, white, 4);
}
void Fight::paint (juce::Graphics& g)
{
    if (page == billPage) return;
    if (g.getClipBounds().getY() < Ring::kTop)
    {
        g.setGradientFill (metal (0, 112)); g.fillRect (0, 0, 1120, 100); g.setColour (gold); g.fillRect (0, 98, 414, 4); g.fillRect (706, 98, 414, 4); health (g, false); health (g, true);
        for (int s = 0; s < 2; ++s) { const auto c = disc ({ s == 0 ? 40.0f : 1080.0f, 33 }, 24); g.setColour (s == 0 ? flesh.base : shades[4].base); g.fillEllipse (c); g.setColour (white); g.drawEllipse (c, 4); g.setFont (FightLook::title (25)); g.drawText (s == 0 ? "L" : "R", c, juce::Justification::centred, false); }
        if (g.getClipBounds().intersects (juce::Rectangle<int> (410, 0, 300, 60))) bigWords (g, "OCTO PUNCH", { 412, 6, 296, 46 }, 34, yellow, C (0xff7a1400), 4, juce::Justification::centred);
    }
    if (g.getClipBounds().getBottom() <= 412) return;
    const int top = page == mixerPage ? 412 : 592; g.setGradientFill (metal ((float) top, 800)); g.fillRect (0, top, 1120, 800 - top); g.setColour (gold); g.fillRect (0, top, 1120, 5); if (page == mixerPage || page == soundPage) return;
    const auto& c = page == ringPage ? shades[(size_t) proc.chosen.load()] : page == effectsPage ? shades[5] : shades[0]; fill (g, shape ("M0 597H318L278 800H0Z"), c.shade); fill (g, shape ("M0 597H318L308 648H0Z"), c.base.withAlpha (0.55f)); shapeLine (g, "M318 597L278 800", 5, gold);
    const auto t = proc.takes (proc.chosen); const int a = proc.chosen;
    if (page == ringPage)
    {
        bigWords (g, octo::arms()[(size_t) a].name, { 18, 598, 284, 48 }, 36, white); const int n = t == nullptr ? 0 : t->list.size();
        words (g, *this, n == 0 ? String ("Empty. Drop a sample on it.") : t->list[0]->name.upToLastOccurrenceOf (".", false, false) + (n > 1 ? ", 1 of " + String (n) : String()), { 20, 652, 268, 28 }, 21, white); const int key = juce::roundToInt (proc.value (a, "note"));
        words (g, *this, (key < 0 ? String ("No note") : juce::MidiMessage::getMidiNoteName (key, true, true, 3)) + ", " + (proc.value (a, "out") > 0.5f ? "own output" : "main mix"), { 20, 680, 262, 26 }, 20, white);
        if (n > 0 && ! t->list[0]->shape.empty()) { const octo::Sample::Ptr s = t->list[0]; const int m = (int) s->shape.size(); float peak = 0.05f; for (const auto& v : s->shape) peak = juce::jmax (peak, v.getEnd(), -v.getStart()); g.setColour (white); for (int k = 0; k < 48; ++k) { float v = 0; for (int q = k * m / 48; q < juce::jmax (k * m / 48 + 1, (k + 1) * m / 48) && q < m; ++q) v = juce::jmax (v, s->shape[(size_t) q].getEnd(), -s->shape[(size_t) q].getStart()); const float h = 3 + 52 * std::pow (v / peak, 0.7f); g.fillRect (20 + (float) k * 5, 740 - h / 2, 3.2f, h); } }
    }
    if (page == effectsPage) { bigWords (g, "EFFECTS", { 18, 598, 284, 48 }, 34, white); words (g, *this, "Shared by every drum.", { 20, 656, 262, 28 }, 21, white); words (g, *this, "Send to them in the mixer.", { 20, 684, 262, 28 }, 21, white); static constexpr const char* n[] { "ECHO", "CAVE", "SMASH" }; for (int i = 0; i < 3; ++i) bigWords (g, n[i], { 334 + i * 262, 602, 240, 36 }, 24, yellow, night, 3); }
    if (page == kitPage) { bigWords (g, "WHOLE KIT", { 18, 598, 284, 48 }, 31, white); words (g, *this, "Played through", { 20, 658, 250, 28 }, 21, white); }
    if (news.isNotEmpty()) words (g, *this, news, { 14, 772, 266, 26 }, 19, yellow);
}
void Fight::drawBar (juce::Graphics& g, R r, const Ctl& c)
{
    const float at = c.at(), zero = c.zero(); const bool on = c.slider.isMouseOverOrDragging() || c.slider.hasKeyboardFocus (true);
    if (c.kind == Ctl::fader)
    {
        const float h = r.getHeight() - 24, y0 = r.getBottom() - 12; for (int q = 0; q < 13; ++q) { const bool lit = (float) q < c.meter * 13; g.setColour (lit ? q > 10 ? C (0xffff3a30) : q > 8 ? C (0xffffd91c) : C (0xff36e07a) : C (0xff0a1030)); g.fillRect (R (r.getX() + 10, y0 - (float) (q + 1) * h / 13 + 2, r.getWidth() - 20, h / 13 - 4)); }
        const float y = y0 - h * at, z = y0 - h * (float) c.slider.valueToProportionOfLength (0); g.setColour (white); g.fillRect (r.getX(), z - 1, 7.0f, 3.0f); g.fillRect (r.getRight() - 7, z - 1, 7.0f, 3.0f);
        const auto cap = R (r.getWidth() - 4, 20).withCentre ({ r.getCentreX(), y }); g.setColour (on ? yellow : white); g.fillRoundedRectangle (cap, 6); g.setColour (navy); g.drawRoundedRectangle (cap, 6, 4); g.setColour (C (0xffe3202b)); g.fillRect (cap.reduced (9, 8)); return;
    }
    const float w = r.getWidth() - 7, cell = 12, n = std::floor (w / cell), wide = n * cell, tall = juce::jmin (27.0f, r.getHeight() - 2), y = r.getCentreY() - tall / 2, lean = tall * 0.26f; const float a = juce::jmin (at, zero) * wide, b = juce::jmax (at, zero) * wide;
    Path all, lit; for (float q = 0; q < n; ++q)
    {
        const auto slab = [&] (Path& p, float x0, float x1) { p.addQuadrilateral (r.getX() + x0 + lean, y, r.getX() + x1 + lean, y, r.getX() + x1, y + tall, r.getX() + x0, y + tall); };
        const float x0 = q * cell, x1 = x0 + 9; slab (all, x0, x1); const float l0 = juce::jmax (x0, a), l1 = juce::jmin (x1, b); if (l1 > l0) slab (lit, l0, l1);
    }
    fill (g, all, on ? C (0xff44559f) : c.getParentComponent() != this ? navy : C (0xff2a3670)); g.setGradientFill (power (y, y + tall)); g.fillPath (lit);
    const auto mark = [&] (float p, C col, float t) { g.setColour (col); g.drawLine (r.getX() + p * wide + lean, y - 1, r.getX() + p * wide, y + tall + 1, t); };
    if (zero > 0) mark (zero, white.withAlpha (0.7f), 2); if (zero > 0 || on) mark (juce::jlimit (0.02f, 0.99f, at), white, 4); if (c.ghost >= 0) mark (c.ghost, C (0xff7fe6ff), 4);
}
