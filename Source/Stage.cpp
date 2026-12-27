#include "Stage.h"
using namespace look;
using P = juce::Point<float>;
using juce::Path; using juce::AffineTransform;
static constexpr float kPi = juce::MathConstants<float>::pi, kTau = juce::MathConstants<float>::twoPi;

namespace
{
enum Held { glove, stick, mallet, hammer, slap };
// Where each arm works. `hit` is where what it holds lands, `down` and `up` the way it points then and when lifted.
struct Spot { P drum, hit; float reach; P down, up, raise; P shoulder, elbow; Held held; float size; int light; };
const std::array<Spot, octo::kDrums> spots { {
    //  drum          hit           reach  down             up                raise         shoulder      elbow         held    size  light
    { { 560, 372 }, { 556, 372 },   0,   {  0.55f, 0.83f }, {  0.75f, 0.66f }, { -78, -52 }, { -34, 82 },  { -62, 26 },  glove,  76, 1 },
    { { 316, 378 }, { 334, 366 },  64,   { -0.82f, 0.57f }, { -0.62f, -0.78f }, {  4, -30 }, { -74, 74 },  { -48, 30 },  stick,  64, 0 },
    { { 188, 262 }, { 214, 258 },  66,   { -0.84f, 0.54f }, { -0.58f, -0.81f }, {  6, -34 }, { -98, 48 },  { -92, -46 }, stick,  58, 0 },
    { { 932, 262 }, { 906, 256 },  66,   {  0.84f, 0.54f }, {  0.58f, -0.81f }, { -6, -34 }, {  98, 48 },  {  92, -46 }, stick,  58, 3 },
    { { 374, 264 }, { 382, 256 },  50,   { -0.55f, 0.83f }, { -0.62f, -0.78f }, {  2, -20 }, { -94, 62 },  { -30, -40 }, mallet, 50, 1 },
    { { 746, 264 }, { 738, 256 },  50,   {  0.55f, 0.83f }, {  0.62f, -0.78f }, { -2, -20 }, {  94, 62 },  {  30, -40 }, mallet, 50, 2 },
    { { 1042, 366 },{ 1012, 350 }, 66,   {  0.86f, 0.51f }, {  0.62f, -0.78f }, { -10, -18 }, { 86, 70 },  {  130, 34 }, hammer, 50, 3 },
    { { 806, 392 }, { 794, 368 },   0,   {  0.50f, 0.86f }, {  0.80f, -0.60f }, { -16, -58 }, { 66, 80 },  {  56, 26 },  slap,   58, 2 },
    // the ride and the crash have nobody of their own, so only the first few of these count
    { { 838, 190 }, { 816, 185 },   0,   {  0.80f, 0.60f }, {}, {}, {}, {}, stick, 62, 2 },
    { { 1044, 208 },{ 1020, 202 },  0,   {  0.80f, 0.60f }, {}, {}, {}, {}, stick, 60, 3 },
} };
const std::array<P, 4> lights { { { 66, 168 }, { 296, 162 }, { 742, 164 }, { 946, 160 } } };
const P home { 560, 184 };

P lerp (P a, P b, float t) { return a + (b - a) * t; }
P unit (P p) { const float d = p.getDistanceFromOrigin(); return d > 0.0001f ? p / d : P (0, 1); }
P across (P p) { return { -p.y, p.x }; }
void inked (juce::Graphics& g, const Path& p, juce::Colour c, float w = 3) { g.setColour (c); g.fillPath (p); g.setColour (ink); g.strokePath (p, pen (w)); }
Path oval (P c, float rx, float ry) { Path p; p.addEllipse (c.x - rx, c.y - ry, 2 * rx, 2 * ry); return p; }
}

Stage::Stage (OctoPunchProcessor& p) : Painted (W, H), proc (p)
{
    blank = sea; setTitle ("The drummer");
    for (size_t i = 0; i < octo::kDrums; ++i) { limbs[i].seen = p.engine.seen[i].hits.load(); limbs[i].lift.x = 0.7f; }
    newsSeen = p.newsCount.load(); p.engine.strayNote = octo::kNoNote;
    shadesDown = p.shades ? 1.0f : 0.0f;
    soundsChanged();
    for (int i = 0; i < octo::kArms; ++i) { place (i, 0); limbs[(size_t) i].lag = limbs[(size_t) i].hand; }
}

void Stage::soundsChanged()
{
    for (int i = 0; i < octo::kDrums; ++i) limbs[(size_t) i].empty = proc.takes (i) == nullptr;
    // Words are only ever drawn on this thread, so the painter gets a picture of them.
    const juce::Rectangle<float> r (4 * 104, 4 * 62); juce::Image im (juce::Image::ARGB, (int) r.getWidth(), (int) r.getHeight(), true);
    { juce::Graphics g (im); g.setColour (ink); g.setFont (font (76, true)); g.drawFittedText (proc.kitName().toUpperCase(), r.toNearestInt(), juce::Justification::centred, 3, 0.6f); }
    const juce::SpinLock::ScopedLockType sl (wordsLock); kit = im;
}

Stage::~Stage() { stopPainting(); }
bool Stage::anythingNew() const { for (size_t i = 0; i < octo::kDrums; ++i) if (proc.engine.seen[i].hits.load() != limbs[i].seen) return true; return false; }

// ---------- movement ----------
AffineTransform Stage::bodyMove() const
{
    const float squash = juce::jlimit (-0.12f, 0.12f, bob.x * 0.011f), breath = 0.012f * std::sin ((float) now * 1.7f);
    return AffineTransform::scale (1 + squash - breath, 1 - squash + breath, 0, 90).followedBy (AffineTransform::rotation (tilt.x, 0, 90)).translated (home.x, home.y + bob.x);
}
P Stage::shoulder (int arm) const { return spots[(size_t) arm].shoulder.transformedBy (bodyMove()); }

void Stage::strike (int arm, float velocity)       // or drum, really: which arm does it is for Reach to say
{
    auto& l = limbs[(size_t) arm]; const auto& s = spots[(size_t) arm]; const auto c = octo::armColour (arm);
    const double gap = now - l.lastHit;
    l.gapBefore = l.gap; l.gap = gap; l.lastHit = hitLast = now;
    l.power = velocity; l.asleep = 0;
    heat = juce::jmin (30.0f, heat + 1);
    if (l.muted) return;
    auto& a = limbs[(size_t) arms.strike (arm, now)]; a.struck = now; a.asleep = 0; a.lift.x = 0; a.lift.v = 0; a.hold = 0.020f + 0.012f * velocity;
    if (arm >= octo::kArms) { a.toward = arm; a.go.x = 1; } else a.go.x = 0;
    a.go.v = 0; l.flash = 0.35f + 0.65f * velocity;
    l.wobble.v += (cymbal (arm) ? 9.0f : 6.0f) * (0.3f + velocity) * ((l.wobble.v > 0) ? 1 : -1);
    gaze = unit (s.hit - home) * 9.0f;
    rings[nextRing++ % rings.size()] = { s.hit, 0, velocity, c, arm == 0 };
    const int froths = velocity > 0.4f ? 1 + (int) (velocity * 3) : 0;
    if (heat < 18 || dice.nextFloat() < 0.4f) bubbles (s.hit, c, froths, velocity);
    if (arm == 0) { bob.v += 95 * (0.35f + velocity); thump = juce::jmax (thump, velocity); }
    else { bob.v += 28 * velocity; tilt.v += (s.hit.x < home.x ? -0.55f : 0.55f) * velocity; }
    if (arm == 1) { lids = -0.25f * velocity; crab.v += 60 * velocity; }
}

void Stage::bubbles (P at, juce::Colour c, int count, float power)
{
    for (int i = 0; i < count; ++i)
        froth[nextBubble++ % froth.size()] = { at + P (dice.nextFloat() * 30 - 15, dice.nextFloat() * 10 - 5), { dice.nextFloat() * 90 - 45, -40 - 90 * power * dice.nextFloat() }, 2.5f + 6 * power * dice.nextFloat(), 0, 0.9f + 1.3f * dice.nextFloat(), c };
}

void Stage::place (int arm, float dt)
{
    auto& l = limbs[(size_t) arm]; const auto& s = spots[(size_t) arm];
    const auto& far = spots[(size_t) l.toward]; const float go = juce::jlimit (0.0f, 1.0f, l.go.x); const P hit = lerp (s.hit, far.hit, go), down = unit (lerp (s.down, far.down, go));
    const float t = l.lift.x, sway = std::sin ((float) now * 1.3f + (float) arm * 1.9f);
    const float a0 = std::atan2 (down.y, down.x), a1 = std::atan2 (s.up.y, s.up.x), turn = a0 + (a1 - a0) * t + 0.06f * sway * juce::jmin (1.0f, t * 3);
    const P way (std::cos (turn), std::sin (turn)), handDown = hit - down * s.reach;
    l.hand = handDown + s.raise * t + P (2.5f * sway, 2.0f * std::cos ((float) now * 1.1f + (float) arm)) * juce::jmin (1.0f, t * 3);
    if (l.asleep > 0) l.hand += (arm == 4 || arm == 5 ? P (0, 26) : P ((home.x - l.hand.x) * 0.22f, 34)) * l.asleep;       // nothing to do: let it hang
    l.bead = l.hand + way * s.reach;
    // The middle of the arm hurries after its hand and overshoots, which is what makes it an arm and not a stick.
    for (float left = dt; left > 0; left -= 1.0f / 240)
    {
        const float d = juce::jmin (left, 1.0f / 240);
        l.lagV += ((l.hand - l.lag) * 640.0f - l.lagV * 20.0f) * d; l.lag += l.lagV * d;
    }
}

void Stage::tick (double seconds)
{
    const float dt = (float) juce::jlimit (0.0, 0.10, seconds);
    now += dt;
    bool solo = false; for (int i = 0; i < octo::kDrums; ++i) solo = solo || proc.value (i, "solo") > 0.5f;
    arms.settle (now);
    for (int i = 0; i < octo::kDrums; ++i)
    {
        auto& l = limbs[(size_t) i]; auto& e = proc.engine.seen[(size_t) i];
        l.muted = proc.value (i, "mute") > 0.5f || (solo && proc.value (i, "solo") < 0.5f);
        if (const auto h = e.hits.load(); h != l.seen) { l.seen = h; strike (i, e.velocity.load()); }

        const float idle = (float) (now - juce::jmax (l.struck, l.lastHit));
        float up = idle < 2.5f ? 0.72f + 0.38f * l.power : 0.62f;
        // If this arm is keeping time, it knows when the next one is due: lift a little higher, and lean in.
        if (l.gap > 0.16 && l.gap < 1.3 && std::abs (l.gap - l.gapBefore) < 0.14 * l.gap)
        {
            const float due = (float) l.gap - idle;
            if (due < 0.14f && due > 0.035f) up = 1.30f; else if (due <= 0.035f && due > -0.03f) up = 0.45f;
        }
        l.asleep += (((l.muted || l.empty) && idle > 0.4f ? 1.0f : 0.0f) - l.asleep) * juce::jmin (1.0f, dt * 6);
        if (l.hold > 0) l.hold -= dt;
        else for (int k = 0; k < 4; ++k) l.lift.step (up, idle < 0.35f ? 27.0f : 14.0f, 0.62f, dt / 4);
        l.lift.x = juce::jmax (0.0f, l.lift.x);
        for (int k = 0; k < 4; ++k) { l.wobble.step (0, i >= octo::kArms ? 11.0f : cymbal (i) ? 17.0f : 30.0f, 0.13f, dt / 4); if (i < octo::kArms) l.go.step (arms.at[(size_t) i] == i ? 0.0f : 1.0f, 16, 0.8f, dt / 4); }
        l.flash = juce::jmax (0.0f, l.flash - dt * (l.flash > 0.5f ? 5.0f : 2.8f));
    }
    for (int k = 0; k < 4; ++k)
    {
        bob.step (0, 19, 0.42f, dt / 4); tilt.step (0.02f * std::sin ((float) now * 0.9f), 12, 0.45f, dt / 4); crab.step (0, 16, 0.35f, dt / 4);
        const bool bored = now - hitLast > 1.6;
        const P want = dragging ? P (0, 9) : over >= 0 && over < octo::kDrums && bored ? unit (spots[(size_t) over].drum - home) * 9.0f : bored ? P (5 * std::sin ((float) now * 0.5f), 2) : gaze;
        gazeX.step (want.x, 24, 0.8f, dt / 4); gazeY.step (want.y, 24, 0.8f, dt / 4);
    }
    for (int i = 0; i < octo::kArms; ++i) place (i, dt);

    heat *= std::exp (-dt / 0.9f);                          // about how many hits in the last second
    const auto ease = [dt] (float& v, float to, float rate) { v += (to - v) * juce::jmin (1.0f, dt * rate); };
    ease (frenzy, heat > 13 ? 1.0f : heat < 9 ? 0.0f : (frenzy > 0.5f ? 1.0f : 0.0f), 2.5f);
    ease (drowsy, now - hitLast > 7 ? 1.0f : 0.0f, now - hitLast > 7 ? 0.6f : 9.0f);
    ease (shadesDown, proc.shades ? 1.0f : 0.0f, 9);
    ease (thump, 0, 6);
    if (now > blinkAt) { lids = 1; blinkAt = now + 1.8 + 3.5 * dice.nextFloat(); }
    ease (lids, 0, 11);
    rays += dt * (0.02f + 0.010f * juce::jmin (heat, 20.0f)); pant += dt * (2 + heat * 0.4f);

    for (auto& b : froth) if (b.age < b.life) { b.age += dt; b.v.x *= 1 - 1.5f * dt; b.v.y -= 40 * dt; b.at += b.v * dt; b.at.x += std::sin (b.age * 9 + b.r) * 14 * dt; }
    for (auto& r : rings) if (r.age < 1) r.age += dt * (r.big ? 1.9f : 4.2f);

    if (const int n = proc.newsCount.load(); n != newsSeen) { newsSeen = n; news = proc.news(); newsAt = now; }
    if (const int n = proc.engine.strayNote.exchange (octo::kNoNote); n != octo::kNoNote && (n != strayShown || now - newsAt > 3)) { strayShown = n; news = "Nobody plays " + octo::noteName (n) + "."; newsAt = now; }
    repaint();
}

// ---------- painting ----------
void Stage::draw (juce::Graphics& g)
{
    // rays, slowly turning, quicker the harder it plays
    g.fillAll (sea);
    {
        Path p; const P c (home.x, home.y + 20); const int n = 18;
        for (int i = 0; i < n; ++i)
        {
            const float a = rays + (float) i * kTau / n, w = kTau / n * (0.5f + 0.10f * thump), bend = 0.20f;
            const auto far = [&] (float x, float r) { return c.getPointOnCircumference (r, x); };
            p.startNewSubPath (c); p.quadraticTo (far (a - bend, 380), far (a, 860)); p.lineTo (far (a + w, 860)); p.quadraticTo (far (a + w - bend, 380), c); p.closeSubPath();
        }
        g.setColour (seaLight.interpolatedWith (juce::Colour (0xff6b3f8f), 0.55f * frenzy)); g.fillPath (p);
        g.setColour (seaDeep.withAlpha (0.55f)); for (int i = 0; i < 3; ++i) { const float r = 128 + (float) i * 34 + 10 * thump; g.drawEllipse (disc (c, r), 5 - (float) i); }
    }
    for (const auto& r : rings) if (r.big && r.age < 1) { g.setColour (cream.withAlpha (0.30f * r.power * (1 - r.age))); g.drawEllipse (disc ({ home.x, home.y + 20 }, 120 + 560 * std::sqrt (r.age)), 10 * (1 - r.age) + 1); }

    const float scale = juce::jmax (1.0f, wanted.load());
    if (! set.isValid() || std::abs (scale - setScale) > 0.001f)
    {
        setScale = scale; set = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) W * scale), juce::roundToInt ((float) H * scale), true);
        juce::Graphics s (set); s.addTransform (AffineTransform::scale (scale)); paintSet (s);
    }
    paintLights (g);
    g.setOpacity (1);
    g.drawImageTransformed (set, AffineTransform::scale (1 / scale));
    paintCrab (g);

    paintBody (g);
    for (int i : { 8, 9, 2, 3, 6 }) paintDrum (g, i);
    paintArm (g, 6);                                    // the long way round, behind the tom
    for (int i : { 4, 5, 7, 1, 0 }) paintDrum (g, i);
    for (int i : { 2, 3, 4, 5, 7, 1, 0 }) paintArm (g, i);
    // the shoulders melt into the body
    {
        juce::Graphics::ScopedSaveState ss (g); g.addTransform (bodyMove());
        Path p; p.startNewSubPath (-92, 30); p.cubicTo (-104, 78, -60, 97, 0, 95); p.cubicTo (60, 97, 104, 78, 92, 30); p.cubicTo (40, 10, -40, 10, -92, 30); p.closeSubPath();
        g.setColour (coral.interpolatedWith (red, 0.35f * frenzy)); g.fillPath (p);
    }
    paintFace (g);
    for (int i = 0; i < octo::kArms; ++i) paintHeld (g, i);

    // sparks
    for (const auto& r : rings) if (r.age < 1 && (! r.big || r.age < 0.45f))
    {
        const float t = r.big ? r.age / 0.45f : r.age, out = 16 + 34 * r.power * std::sqrt (t), len = (5 + 15 * r.power) * (1 - t);
        g.setColour (ink); for (int k = 0; k < 9; ++k) { const float a = (float) k * kTau / 9 + r.power * 5; g.drawLine ({ r.at.getPointOnCircumference (out - 1.5f, a), r.at.getPointOnCircumference (out + len + 1.5f, a) }, 6.5f * (1 - t) + 1); }
        g.setColour (r.c.interpolatedWith (cream, 0.35f)); for (int k = 0; k < 9; ++k) { const float a = (float) k * kTau / 9 + r.power * 5; g.drawLine ({ r.at.getPointOnCircumference (out, a), r.at.getPointOnCircumference (out + len, a) }, 3.5f * (1 - t) + 0.5f); }
    }
    for (const auto& b : froth) if (b.age < b.life)
    {
        const float a = juce::jmin (1.0f, (b.life - b.age) * 3);
        g.setColour (b.c.interpolatedWith (cream, 0.45f).withAlpha (0.45f * a)); g.fillEllipse (disc (b.at, b.r));
        g.setColour (cream.withAlpha (0.9f * a)); g.drawEllipse (disc (b.at, b.r), 1.4f);
    }

    std::array<float, 9> jolt {}; for (size_t i = 0; i < 9; ++i) jolt[i] = limbs[i].flash * (limbs[i].muted ? 0.0f : 1.0f);
    drawLogo (g, { 34, 28, 400, 41 }, jolt);
}

void Stage::drawWords (juce::Graphics& g)
{
    const float fresh = (float) (now - newsAt);
    if (fresh < 7 && news.isNotEmpty())
    {
        const auto f = font (16, true); const float w = juce::jmin (404.0f, juce::GlyphArrangement::getStringWidth (f, news) + 22);
        const juce::Rectangle<float> r (28, 86, w, 27);
        const float a = juce::jlimit (0.0f, 1.0f, 7 - fresh);
        g.setColour (cream.withAlpha (a)); g.fillRoundedRectangle (r, 5); g.setColour (ink.withAlpha (a)); g.drawRoundedRectangle (r, 5, 2);
        g.setFont (f); g.drawFittedText (news, r.reduced (10, 2).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
    else { g.setColour (cream); g.setFont (font (16)); g.drawText ("Eight arms. No waiting.   v" JucePlugin_VersionString, 34, 86, 400, 27, juce::Justification::centredLeft); }

    if (dragging)
    {
        const auto r = juce::Rectangle<float> (300, 34).withCentre ({ 560, 30 });
        g.setColour (mustard); g.fillRoundedRectangle (r, 6); g.setColour (ink); g.drawRoundedRectangle (r, 6, 2.5f); g.setFont (font (16, true));
        g.drawText (dropOn >= 0 && dropOn < octo::kDrums ? "Drop it on " + juce::String (octo::arms()[(size_t) dropOn].name) : juce::String ("Drop, and I'll hand them out"), r, juce::Justification::centred);
    }
}

void Stage::paintSet (juce::Graphics& g)
{
    // weed and coral at the back
    const auto weed = [&g] (float x, float base, float h, float lean, juce::Colour c)
    {
        Path p; p.startNewSubPath (x, base);
        for (int i = 1; i <= 6; ++i) { const float t = (float) i / 6; p.quadraticTo (x + lean * t + ((i & 1) != 0 ? 13.0f : -13.0f), base - h * (t - 0.09f), x + lean * t, base - h * t); }
        g.setColour (ink); g.strokePath (p, pen (15)); g.setColour (c); g.strokePath (p, pen (10));
    };
    weed (22, 404, 150, 12, juce::Colour (0xff2f8f5b)); weed (46, 404, 96, -6, juce::Colour (0xff3fae6b));
    weed (1102, 404, 170, -14, juce::Colour (0xff2f8f5b)); weed (1078, 404, 92, 8, juce::Colour (0xff3fae6b));

    // boards, and a rug so the kick drum doesn't walk
    Path floor; floor.startNewSubPath (0, 398); for (int i = 0; i <= 14; ++i) floor.lineTo ((float) i * 80, 398 + 4 * std::sin ((float) i * 1.1f)); floor.lineTo ((float) W, (float) H); floor.lineTo (0, (float) H); floor.closeSubPath();
    g.setColour (floorA); g.fillPath (floor);
    {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (floor);
        g.setColour (floorB); for (int i = -12; i <= 12; i += 2) { Path b; const float x = 560 + (float) i * 62; b.addQuadrilateral (x, 390, x + 62, 390, 560 + (x + 62 - 560) * 1.25f, 460, 560 + (x - 560) * 1.25f, 460); g.fillPath (b); }
    }
    g.setColour (ink); g.strokePath (floor, pen (3));
    const auto rug = oval ({ 560, 428 }, 330, 25); inked (g, rug, juce::Colour (0xff8a2f5d));
    g.setColour (mustard); g.strokePath (oval ({ 560, 427 }, 312, 19), juce::PathStrokeType (3)); g.setColour (sucker); g.strokePath (oval ({ 560, 427 }, 296, 14), juce::PathStrokeType (2));

    // stands
    const auto stand = [&g] (float x, float top, float foot)
    {
        Path p; p.startNewSubPath (x, top); p.lineTo (x, foot - 22); p.startNewSubPath (x - 24, foot); p.lineTo (x, foot - 30); p.lineTo (x + 24, foot); p.startNewSubPath (x, foot - 30); p.lineTo (x, foot + 4);
        g.setColour (ink); g.strokePath (p, pen (9)); g.setColour (chrome); g.strokePath (p, pen (4));
    };
    stand (188, 262, 418); stand (932, 262, 418); stand (316, 392, 428); stand (1042, 372, 420); stand (838, 190, 418);
    { Path p; p.startNewSubPath (1044, 208); p.lineTo (1102, 262); p.lineTo (1102, 398); p.startNewSubPath (1084, 420); p.lineTo (1102, 392); p.lineTo (1116, 420); g.setColour (ink); g.strokePath (p, pen (9)); g.setColour (chrome); g.strokePath (p, pen (4)); }
    { Path p; p.startNewSubPath (392, 296); p.lineTo (500, 352); p.startNewSubPath (728, 296); p.lineTo (620, 352); g.setColour (ink); g.strokePath (p, pen (10)); g.setColour (chrome); g.strokePath (p, pen (5)); }

    // an amp for the crab to stand on
    const juce::Rectangle<float> amp (62, 352, 84, 66); Path a; a.addRoundedRectangle (amp, 7); inked (g, a, juce::Colour (0xff6d3b2a));
    Path grille; grille.addRoundedRectangle (amp.reduced (8).withTrimmedTop (10), 4); inked (g, grille, juce::Colour (0xffd8a35c), 2);
    g.setColour (ink.withAlpha (0.5f)); for (int i = 0; i < 6; ++i) g.drawLine (76 + (float) i * 11.5f, 372, 76 + (float) i * 11.5f, 408, 1.5f);
    for (int i = 0; i < 4; ++i) { g.setColour (i == 0 ? red : cream); g.fillEllipse (disc ({ 76 + (float) i * 11, 362 }, 2.8f)); }
}

// Four jellyfish on lighting duty. Each one shines on the drums below it, in the colour of whichever was hit.
void Stage::paintLights (juce::Graphics& g)
{
    for (int i = 0; i < octo::kDrums; ++i)
    {
        const auto& l = limbs[(size_t) i]; if (l.flash < 0.03f || l.muted) continue;
        const auto& s = spots[(size_t) i]; const P from = lights[(size_t) s.light], to = s.drum; const P n = across (unit (to - from));
        Path beam; beam.startNewSubPath (from + n * 10.0f); beam.lineTo (to + n * 74.0f); beam.lineTo (to - n * 74.0f); beam.lineTo (from - n * 10.0f); beam.closeSubPath();
        g.setColour (octo::armColour (i).interpolatedWith (cream, 0.25f).withAlpha (0.32f * l.flash)); g.fillPath (beam);
    }
    for (size_t k = 0; k < lights.size(); ++k)
    {
        float glow = 0; juce::Colour c (0xffb58bd8);
        for (size_t i = 0; i < octo::kDrums; ++i) if (spots[i].light == (int) k && ! limbs[i].muted && limbs[i].flash > glow) { glow = limbs[i].flash; c = juce::Colour (0xffb58bd8).interpolatedWith (octo::armColour ((int) i), juce::jmin (1.0f, glow * 1.6f)); }
        const float t = (float) now + (float) k * 1.7f, puff = 1 + 0.06f * std::sin (t * 1.6f) + 0.18f * glow;
        const P at = lights[k] + P (6 * std::sin (t * 0.7f), 5 * std::cos (t * 0.9f));
        for (int j = -2; j <= 2; ++j)
        {
            Path p; p.startNewSubPath (at.x + (float) j * 7.5f, at.y); p.cubicTo (at.x + (float) j * 8 + 7 * std::sin (t * 2 + (float) j), at.y + 14, at.x + (float) j * 8 - 7 * std::sin (t * 2 + (float) j), at.y + 26, at.x + (float) j * 9 + 5 * std::sin (t * 1.7f + (float) j), at.y + 38 - (float) std::abs (j) * 4);
            g.setColour (ink); g.strokePath (p, pen (5.5f)); g.setColour (c.brighter (0.4f)); g.strokePath (p, pen (2.6f));
        }
        Path cap; cap.startNewSubPath (-27, 4); cap.cubicTo (-27, -34, 27, -34, 27, 4); cap.quadraticTo (18, -3, 13.5f, 5); cap.quadraticTo (6, -3, 0, 5); cap.quadraticTo (-6, -3, -13.5f, 5); cap.quadraticTo (-18, -3, -27, 4); cap.closeSubPath();
        cap.applyTransform (AffineTransform::scale (puff, 2 - puff).translated (at)); inked (g, cap, c);
        g.setColour (cream.withAlpha (0.55f + 0.45f * glow)); g.fillEllipse (juce::Rectangle<float> (9, 5).withCentre (at + P (-9, -14)));
        g.setColour (ink); for (float x : { -6.0f, 6.0f }) g.fillEllipse (disc (at + P (x, -4), 2.3f));
    }
}

void Stage::paintCrab (juce::Graphics& g)
{
    const float hop = std::abs (crab.x) * 0.9f + 1.6f * juce::jmin (1.0f, heat * 0.2f) * std::abs (std::sin (pant * 2)), t = (float) now;
    const P at (104, 334 - hop); const auto c = juce::Colour (0xfff07f2e);
    g.setColour (ink); for (float s : { -1.0f, 1.0f }) for (int i = 0; i < 3; ++i) { Path p; p.startNewSubPath (at.x + s * 16, at.y + 4); p.quadraticTo (at.x + s * (28 + (float) i * 3), at.y + (float) i * 4, at.x + s * (24 + (float) i * 5), 351); g.strokePath (p, pen (3.6f)); }
    for (float s : { -1.0f, 1.0f })
    {
        const float wave = juce::jmin (1.0f, 0.25f + heat * 0.12f) * std::sin (t * (3 + heat * 0.4f) + s) * 7, snap = limbs[2].flash * 7;
        const P claw (at.x + s * 34 + wave, at.y - 24 - 5 * juce::jmin (1.0f, heat * 0.2f));
        Path arm; arm.startNewSubPath (at.x + s * 18, at.y); arm.quadraticTo (at.x + s * 36, at.y - 2, claw.x, claw.y + 6); g.setColour (ink); g.strokePath (arm, pen (8)); g.setColour (c); g.strokePath (arm, pen (4));
        Path cl; cl.addPieSegment (claw.x - 11, claw.y - 12, 22, 22, 0.30f + 0.3f - snap * 0.06f, kTau - 0.6f + 0.3f + snap * 0.06f, 0); inked (g, cl, c, 2.6f);
    }
    for (float s : { -1.0f, 1.0f }) { g.setColour (ink); g.drawLine (at.x + s * 8, at.y - 8, at.x + s * 9, at.y - 19, 4.5f); g.fillEllipse (disc ({ at.x + s * 9, at.y - 21 }, 7)); g.setColour (cream); g.fillEllipse (disc ({ at.x + s * 9, at.y - 21 }, 4.8f)); g.setColour (ink); g.fillEllipse (disc ({ at.x + s * 9 + 1.6f, at.y - 20.5f }, 2.3f)); }
    inked (g, oval (at + P (0, 1), 25, 14), c); g.setColour (juce::Colour (0xffffb067)); g.fillEllipse (at.x - 15, at.y - 8, 12, 5);
    Path m; m.addCentredArc (at.x, at.y + 3, 6, 4, 0, kPi * 0.5f, kPi * 1.5f, true); g.setColour (ink); g.strokePath (m, pen (2.2f));
}

static Path mantle()
{
    Path p; p.startNewSubPath (-84, 88);
    p.cubicTo (-104, 74, -104, 44, -93, 18); p.cubicTo (-142, -40, -104, -132, 4, -132); p.cubicTo (112, -130, 140, -40, 93, 18);
    p.cubicTo (104, 44, 104, 74, 84, 88); p.cubicTo (50, 108, -50, 108, -84, 88); p.closeSubPath();
    return p;
}

void Stage::paintBody (juce::Graphics& g)
{
    juce::Graphics::ScopedSaveState ss (g); g.addTransform (bodyMove());
    const auto flush = coral.interpolatedWith (red, 0.35f * frenzy);
    const auto p = mantle();
    g.setColour (ink); g.strokePath (p, pen (9));
    g.setColour (flush); g.fillPath (p);
    juce::Graphics::ScopedSaveState clip (g); g.reduceClipRegion (p);
    // shade down one side, shine on the other, and spots that come and go
    Path shade = p; shade.applyTransform (AffineTransform::translation (-22, -9)); Path side = p; side.addPath (shade); side.setUsingNonZeroWinding (false);
    g.setColour (coralDark); { juce::Graphics::ScopedSaveState s2 (g); Path right; right.addRectangle (10, -140, 140, 260); g.reduceClipRegion (right); g.fillPath (side); }
    struct Dot { float x, y, r; }; static constexpr Dot dots[] { { -58, -84, 13 }, { -30, -108, 8 }, { 50, -96, 11 }, { 74, -66, 7 }, { -80, -56, 7 }, { 20, -114, 6 }, { 24, -82, 6 } };
    for (int i = 0; i < 7; ++i) { const auto& d = dots[i]; g.setColour (coralDark.interpolatedWith (octo::armColour (i), 0.8f * juce::jmax (limbs[(size_t) i].flash * 0.8f, frenzy * 0.7f))); g.fillEllipse (juce::Rectangle<float> (d.r * 2, d.r * 1.8f).withCentre ({ d.x, d.y })); }
    Path shine; shine.startNewSubPath (-92, -46); shine.quadraticTo (-88, -94, -46, -118); g.setColour (coralLight); g.strokePath (shine, pen (8));
}

void Stage::paintFace (juce::Graphics& g)
{
    juce::Graphics::ScopedSaveState ss (g); g.addTransform (bodyMove());
    // sweatband
    {
        juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (mantle());
        Path b; b.startNewSubPath (-140, -40); b.quadraticTo (0, -66, 140, -40); b.lineTo (140, -12); b.quadraticTo (0, -38, -140, -12); b.closeSubPath(); inked (g, b, cream);
        Path r; r.startNewSubPath (-140, -30); r.quadraticTo (0, -56, 140, -30); g.setColour (red); g.strokePath (r, juce::PathStrokeType (5.5f));
        r.applyTransform (AffineTransform::translation (0, 8)); g.setColour (juce::Colour (0xff2b8f8a)); g.strokePath (r, juce::PathStrokeType (5.5f));
    }
    g.setColour (ink); { Path edge; edge.startNewSubPath (-114, -38); edge.lineTo (-110, -8); edge.startNewSubPath (114, -38); edge.lineTo (110, -8); g.strokePath (edge, pen (5)); }

    // eyes: slots, like a real one's
    const float shut = juce::jlimit (0.0f, 1.0f, juce::jmax (0.26f - 0.26f * juce::jmin (1.0f, frenzy * 2) + lids * (lids > 0 ? 1.0f : 0.8f), 0.80f * drowsy));
    for (float s : { -1.0f, 1.0f })
    {
        const P c (s * 38, 18); const float r = 28 + 3 * frenzy;
        g.setColour (ink); g.fillEllipse (disc (c, r + 3)); g.setColour (juce::Colours::white); g.fillEllipse (disc (c, r));
        if (frenzy > 0.5f)      // gone
        {
            Path sp; for (int i = 0; i <= 70; ++i) { const float a = (float) i * 0.24f, d = (float) i * (r - 4) / 70; const auto q = c.getPointOnCircumference (d, a * s - (float) now * 9 * s); if (i == 0) sp.startNewSubPath (q); else sp.lineTo (q); }
            g.setColour (juce::Colour (0xff8e24aa)); g.strokePath (sp, pen (4.2f));
        }
        else
        {
            const P e = c + P (gazeX.x, gazeY.x); g.setColour (mustard); g.fillEllipse (disc (e, 15.5f)); g.setColour (ink); g.drawEllipse (disc (e, 15.5f), 2);
            g.fillRoundedRectangle (juce::Rectangle<float> (23, 10).withCentre (e), 5); g.setColour (juce::Colours::white); g.fillEllipse (disc (e + P (-6, -7), 3.6f));
        }
        if (shut > 0.01f)
        {
            juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (oval (c, r + 1, r + 1));
            const float y = c.y - r - 2 + shut * (2 * r + 4), slope = s * 5 * (1 - drowsy);       // heavy, and slanted towards the nose: unimpressed
            Path lid; lid.startNewSubPath (c.x - r - 4, c.y - r - 6); lid.lineTo (c.x + r + 4, c.y - r - 6); lid.lineTo (c.x + r + 4, y - slope); lid.lineTo (c.x - r - 4, y + slope); lid.closeSubPath(); inked (g, lid, coralDark);
        }
    }
    // brows
    if (shadesDown < 0.5f) for (float s : { -1.0f, 1.0f }) { Path b; const float up = -5 * frenzy + 3 * juce::jmax (0.0f, -lids * 4); b.startNewSubPath (s * 16, -13 + up + 3); b.quadraticTo (s * 40, -23 + up, s * 63, -9 + up); g.setColour (ink); g.strokePath (b, pen (6.5f)); }

    // mouth
    {
        const P c (0, 62); Path m; const float playing = juce::jmin (1.0f, heat * 0.25f);
        if (frenzy > 0.5f) { m.addRoundedRectangle (juce::Rectangle<float> (40, 17).withCentre (c), 8); inked (g, m, juce::Colours::white); g.drawLine (c.x - 19, c.y, c.x + 19, c.y, 2); for (int i = -1; i <= 1; ++i) g.drawLine (c.x + (float) i * 10, c.y - 8, c.x + (float) i * 10, c.y + 8, 2); }
        else if (drowsy > 0.6f) { m.addEllipse (juce::Rectangle<float> (12, 9 + 3 * std::sin ((float) now * 1.7f)).withCentre (c)); g.setColour (ink); g.fillPath (m); }
        else
        {
            m.startNewSubPath (-19, 58); m.quadraticTo (-2, 72 + 3 * playing, 21, 53); g.setColour (ink); g.strokePath (m, pen (4));
            if (playing > 0.3f) { Path to; to.startNewSubPath (4, 65); to.cubicTo (3, 82 + bob.x * 0.2f, 21, 80 + bob.x * 0.2f, 17, 59); to.closeSubPath(); inked (g, to, juce::Colour (0xffff8fa3), 2.6f); }    // tongue out: concentrating
        }
    }
    if (shadesDown > 0.01f)
    {
        juce::Graphics::ScopedSaveState s2 (g); g.addTransform (AffineTransform::translation (0, -150 * (1 - shadesDown)).followedBy (AffineTransform::rotation (-0.03f)));
        Path f; for (float s : { -1.0f, 1.0f }) { Path l; l.startNewSubPath (s * 6, -4); l.lineTo (s * 74, -9); l.cubicTo (s * 78, 26, s * 62, 46, s * 40, 46); l.cubicTo (s * 18, 46, s * 8, 26, s * 6, -4); l.closeSubPath(); f.addPath (l); }
        g.setColour (ink); g.fillPath (f); g.strokePath (f, pen (5)); g.drawLine (-10, 0, 10, 0, 7); g.drawLine (-108, -14, -70, -5, 6); g.drawLine (108, -14, 70, -5, 6);
        juce::Graphics::ScopedSaveState s3 (g); g.reduceClipRegion (f);
        const float glint = std::fmod ((float) now * 60, 400.0f) - 160; Path gl; gl.addQuadrilateral (glint, -20, glint + 14, -20, glint - 18, 60, glint - 32, 60);
        g.setColour (juce::Colour (0xff6b3f8f)); g.fillRect (-80.0f, 22.0f, 160.0f, 30.0f); g.setColour (red); g.fillRect (-80.0f, 33.0f, 160.0f, 20.0f); g.setColour (cream.withAlpha (0.65f)); g.fillPath (gl);
    }
    if (drowsy > 0.7f) for (int i = 0; i < 3; ++i)
    {
        const float t = std::fmod ((float) now * 0.45f + (float) i / 3, 1.0f); const float z = 5 + 5 * t; const P c (104 + 34 * t + 5 * std::sin (t * 7), -70 - 62 * t);
        Path p; p.startNewSubPath (c.x - z * 0.6f, c.y - z * 0.6f); p.lineTo (c.x + z * 0.6f, c.y - z * 0.6f); p.lineTo (c.x - z * 0.6f, c.y + z * 0.6f); p.lineTo (c.x + z * 0.6f, c.y + z * 0.6f);
        g.setColour (cream.withAlpha (std::sin (t * kPi))); g.strokePath (p, pen (2 + 2 * t));
    }
}

void Stage::paintDrum (juce::Graphics& g, int i)
{
    const auto& l = limbs[(size_t) i]; const auto& s = spots[(size_t) i]; const auto col = octo::armColour (i);
    const float w = l.wobble.x, give = l.lift.x < 0.05f && now - l.lastHit < 0.12 && ! l.muted ? 0.6f + 0.4f * l.power : 0.0f;
    const bool marked = dropOn == i || proc.chosen.load() == i;
    const auto halo = [&] (const Path& p) { if (marked) { g.setColour (dropOn == i ? cream : mustard); g.strokePath (p, pen (11)); } else if (over == i) { g.setColour (cream.withAlpha (0.8f)); g.strokePath (p, pen (8)); } };
    const auto head = cream.interpolatedWith (col, (i == 0 ? 0.30f : 0.65f) * l.flash);
    juce::Graphics::ScopedSaveState ss (g);
    if (l.empty) g.beginTransparencyLayer (0.45f);

    if (i == 0)
    {
        const float r = s.size * (1 + 0.035f * w); const P c = s.drum;
        const auto rim = oval (c, r, r); halo (rim); inked (g, rim, col, 4);
        for (int k = 0; k < 8; ++k) { const auto q = c.getPointOnCircumference (r - 6, (float) k * kTau / 8 + 0.39f); g.setColour (chrome); g.fillEllipse (disc (q, 4)); g.setColour (ink); g.drawEllipse (disc (q, 4), 1.6f); }
        inked (g, oval (c, r - 13, r - 13), head, 3);
        g.setColour (coralDark.withAlpha (0.35f)); for (int k = 0; k < 3; ++k) g.drawEllipse (disc (c, (r - 18) - (float) k * 4.5f), 1.6f);
        // the band's name goes on the front, as is right
        { juce::Image words; { const juce::SpinLock::ScopedLockType sl (wordsLock); words = kit; } g.setOpacity (1); g.drawImage (words, juce::Rectangle<float> (104, 62).withCentre (c + P (0, 12))); }
        if (give > 0) { g.setColour (ink.withAlpha (0.16f)); g.fillEllipse (disc (s.hit, 40)); }
    }
    else if (i >= octo::kArms)       // one plate, bigger, and it takes its time to settle
    {
        const auto metal = brass.interpolatedWith (col, i == octo::kRideDrum ? 0.20f : 0.45f); const float r = s.size, tip = i == octo::kRideDrum ? 0.10f : -0.12f;
        const auto on = AffineTransform::rotation (tip + 0.085f * w - 0.10f * (now - l.lastHit < 0.12 && ! l.muted ? l.power : 0.0f)).translated (s.drum);
        Path p; p.addEllipse (-r, -r * 0.26f, 2 * r, r * 0.52f); p.applyTransform (on); halo (p); inked (g, p, metal.interpolatedWith (cream, 0.7f * l.flash));
        for (float q : { 0.80f, 0.60f }) { Path o; o.addEllipse (-r * q, -r * 0.26f * q, 2 * r * q, r * 0.52f * q); o.applyTransform (on); g.setColour (metal.darker (0.35f).withAlpha (0.7f)); g.strokePath (o, pen (1.8f)); }
        Path b; b.startNewSubPath (-16, 0); b.cubicTo (-12, -17, 12, -17, 16, 0); b.quadraticTo (0, 6, -16, 0); b.closeSubPath(); b.applyTransform (on); inked (g, b, metal.brighter (0.25f), 2.5f);
        const P top = P (0, -12).transformedBy (on); g.setColour (ink); g.drawLine (top.x, top.y + 2, top.x, top.y - 11, 7); g.setColour (col); g.drawLine (top.x, top.y, top.x, top.y - 9, 3.5f);
    }
    else if (i == 2 || i == 3)
    {
        const bool open = i == 3; const float apart = open ? 9 + 1.5f * std::abs (w) : 3.5f + juce::jmax (0.0f, 2 * w), side = s.hit.x < s.drum.x ? -1.0f : 1.0f;
        const auto plate = [&] (float y, float rock, juce::Colour c, bool top)
        {
            Path p; p.startNewSubPath (-s.size, 0); p.cubicTo (-s.size * 0.6f, top ? -8.0f : 8.0f, -14, top ? -7.0f : 7.0f, -11, top ? -13.0f : 13.0f); p.quadraticTo (0, top ? -19.0f : 19.0f, 11, top ? -13.0f : 13.0f); p.cubicTo (14, top ? -7.0f : 7.0f, s.size * 0.6f, top ? -8.0f : 8.0f, s.size, 0); p.closeSubPath();
            p.applyTransform (AffineTransform::rotation (rock).translated (s.drum.x, s.drum.y + y)); if (top) halo (p); inked (g, p, c);
        };
        const auto metal = brass.interpolatedWith (col, 0.35f);
        plate (apart, 0.02f * w, metal.darker (0.25f), false);
        plate (-apart, side * (0.05f * w + 0.10f * give) , metal.interpolatedWith (cream, 0.7f * l.flash), true);
        const P top = s.drum + P (0, -apart - 17); g.setColour (ink); g.drawLine (top.x, top.y + 3, top.x, top.y - 12, 7); g.setColour (col); g.drawLine (top.x, top.y + 1, top.x, top.y - 10, 3.5f);
    }
    else if (i == 1 || i == 4 || i == 5)
    {
        const float lean = i == 4 ? 0.10f : i == 5 ? -0.10f : 0, deep = i == 1 ? 38.0f : 46.0f, rx = s.size, ry = s.size * 0.27f;
        g.addTransform (AffineTransform::rotation (lean + 0.02f * w, s.drum.x, s.drum.y + deep).translated (0, 1.3f * w));
        Path shell; shell.startNewSubPath (s.drum.x - rx, s.drum.y); shell.lineTo (s.drum.x - rx * (i == 1 ? 1 : 0.94f), s.drum.y + deep); shell.addCentredArc (s.drum.x, s.drum.y + deep, rx * (i == 1 ? 1 : 0.94f), ry, 0, kPi * 1.5f, kPi * 0.5f); shell.lineTo (s.drum.x + rx, s.drum.y); shell.closeSubPath();
        Path whole = shell; whole.addEllipse (s.drum.x - rx, s.drum.y - ry, 2 * rx, 2 * ry); halo (whole);
        inked (g, shell, col);
        { juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (shell); g.setColour (ink.withAlpha (0.18f)); g.fillRect (s.drum.x + rx * 0.45f, s.drum.y, rx, deep + ry); g.setColour (cream.withAlpha (0.30f)); g.fillRect (s.drum.x - rx * 0.78f, s.drum.y, 8.0f, deep + ry); }
        for (int k = -1; k <= 1; ++k) { const float x = s.drum.x + (float) k * rx * 0.58f, y = s.drum.y + ry * std::sqrt (1 - 0.336f * (float) (k * k)); g.setColour (ink); g.drawLine (x, y + 5, x, y + deep - 7, 7); g.setColour (chrome); g.drawLine (x, y + 6, x, y + deep - 8, 3.2f); }
        inked (g, oval (s.drum, rx + 2, ry + 2), chrome); inked (g, oval (s.drum, rx - 5, ry - 4), head, 2);
        if (give > 0) { g.setColour (ink.withAlpha (0.14f)); g.fillEllipse (juce::Rectangle<float> (42, 14).withCentre (s.hit)); }
    }
    else if (i == 6)        // a pufferfish. It does not enjoy this.
    {
        const float puff = 27 + 23 * juce::jmin (1.0f, l.flash * 1.25f) + 2 * w; const P c = s.drum + P (0, 1.5f * std::sin ((float) now * 2));
        Path spikes; for (int k = 0; k < 18; ++k) { const float a = (float) k * kTau / 18, out = puff + 4 + 11 * l.flash; const auto t0 = c.getPointOnCircumference (puff - 3, a - 0.10f), t1 = c.getPointOnCircumference (out, a), t2 = c.getPointOnCircumference (puff - 3, a + 0.10f); spikes.startNewSubPath (t0); spikes.lineTo (t1); spikes.lineTo (t2); spikes.closeSubPath(); }
        const auto body = oval (c, puff, puff * 0.96f);
        for (float sd : { -1.0f, 1.0f }) { Path fin; const float f = 5 * std::sin ((float) now * 11); fin.startNewSubPath (c.x + sd * (puff - 3), c.y - 4); fin.quadraticTo (c.x + sd * (puff + 15), c.y - 15 + f, c.x + sd * (puff + 13), c.y + f); fin.quadraticTo (c.x + sd * (puff + 14), c.y + 11 + f, c.x + sd * (puff - 3), c.y + 7); fin.closeSubPath(); inked (g, fin, mustard); }
        halo (body); g.setColour (ink); g.fillPath (spikes); g.strokePath (spikes, pen (2)); inked (g, body, col, 3.5f);
        { juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (body); g.setColour (sucker); g.fillEllipse (juce::Rectangle<float> (puff * 1.9f, puff * 1.1f).withCentre (c + P (0, puff * 0.75f))); }
        g.setColour (ink); g.strokePath (body, pen (3.5f));
        for (float sd : { -1.0f, 1.0f }) { const P e = c + P (sd * puff * 0.42f, -puff * 0.20f); const float r = 6.5f + 4.5f * l.flash; g.setColour (ink); g.fillEllipse (disc (e, r + 2)); g.setColour (juce::Colours::white); g.fillEllipse (disc (e, r)); g.setColour (ink); g.fillEllipse (disc (e + P (-2 * (1 - l.flash), 0), 3.2f - 1.4f * l.flash)); }
        g.setColour (ink); g.fillEllipse (juce::Rectangle<float> (9 + 4 * l.flash, 5 + 10 * l.flash).withCentre (c + P (0, puff * 0.32f)));
    }
    else                    // a clam. It claps.
    {
        const float since = (float) (now - l.lastHit), open = l.muted || l.empty ? 0.10f : juce::jlimit (0.0f, 1.0f, (since - 0.05f) * 6) * (0.50f + 0.05f * std::sin ((float) now * 2.2f) + 0.02f * w);
        const auto shell = [&] (float angle, bool top)
        {
            Path p; const float r = s.size, y = top ? -1.0f : 1.0f; p.startNewSubPath (-r, 0);
            for (int k = 0; k < 6; ++k) { const float a0 = kPi * (float) k / 6, a1 = kPi * (float) (k + 1) / 6, am = (a0 + a1) * 0.5f; const auto q = [&] (float a, float rr) { return P (-std::cos (a) * rr, y * std::sin (a) * rr * 0.58f); }; p.quadraticTo (q (am, r * 1.14f), q (a1, r)); }
            p.closeSubPath(); p.applyTransform (AffineTransform::rotation (angle, r, 0).translated (s.drum)); return p;
        };
        const auto bottom = shell (0, false), top = shell (open, true);
        if (open > 0.05f)
        {
            Path in; in.startNewSubPath (s.drum + P (s.size, 0)); in.lineTo (s.drum + P (-s.size, 0)); in.lineTo (P (-s.size, 0).transformedBy (AffineTransform::rotation (open, s.size, 0)) + s.drum); in.closeSubPath(); g.setColour (juce::Colour (0xffb5416b)); g.fillPath (in); g.setColour (ink); g.strokePath (in, pen (3));
            const P pearl = s.drum + P (-8, -9 - 6 * open); g.setColour (ink); g.fillEllipse (disc (pearl, 11)); g.setColour (juce::Colours::white); g.fillEllipse (disc (pearl, 8.8f)); g.setColour (seaLight.withAlpha (0.35f)); g.fillEllipse (disc (pearl + P (2, 2), 5.5f)); g.setColour (juce::Colours::white); g.fillEllipse (disc (pearl + P (-2, -3), 2.6f));
        }
        Path both = bottom; both.addPath (top); halo (both);
        const auto c = col.interpolatedWith (sucker, 0.35f); inked (g, bottom, c.darker (0.08f)); inked (g, top, c.interpolatedWith (juce::Colours::white, 0.6f * l.flash));
        g.setColour (coralDark.withAlpha (0.55f)); for (int k = 1; k < 6; ++k) for (bool t : { true, false })
        { const float a = kPi * (float) k / 6, y = t ? -1.0f : 1.0f; const auto tr = AffineTransform::rotation (t ? open : 0, s.size, 0).translated (s.drum); g.drawLine ({ P (-std::cos (a) * s.size * 0.30f, y * std::sin (a) * s.size * 0.2f).transformedBy (tr), P (-std::cos (a) * s.size * 0.86f, y * std::sin (a) * s.size * 0.5f).transformedBy (tr) }, 2.2f); }
    }
    if (l.empty) g.endTransparencyLayer();
    if (l.muted)            // a towel over it, the way it has always been done
    {
        const float hw = juce::jmin (46.0f, s.size * 0.72f); const P c = s.drum + P (0, i == 0 ? -s.size + 6 : cymbal (i) ? -12.0f : i == 6 ? -22.0f : i == 7 ? -26.0f : -10.0f);
        Path t; t.startNewSubPath (c.x - hw, c.y); t.quadraticTo (c.x, c.y - 9, c.x + hw, c.y); t.lineTo (c.x + hw + 4, c.y + 44); t.quadraticTo (c.x + hw * 0.5f, c.y + 52, c.x, c.y + 45); t.quadraticTo (c.x - hw * 0.5f, c.y + 39, c.x - hw - 3, c.y + 47); t.closeSubPath(); inked (g, t, cream);
        juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (t); g.setColour (juce::Colour (0xff2b8f8a)); g.fillRect (c.x - 70, c.y + 26, 140.0f, 5.0f); g.fillRect (c.x - 70, c.y + 34, 140.0f, 5.0f);
    }
    else if (l.empty) { const P c = i == 0 ? s.drum + P (0, 40) : s.drum; g.setColour (ink); g.drawLine (c.x - 10, c.y, c.x + 10, c.y, 8); g.drawLine (c.x, c.y - 10, c.x, c.y + 10, 8); g.setColour (cream); g.drawLine (c.x - 9, c.y, c.x + 9, c.y, 4); g.drawLine (c.x, c.y - 9, c.x, c.y + 9, 4); }
}

void Stage::paintArm (juce::Graphics& g, int i)
{
    const auto& l = limbs[(size_t) i]; const auto& s = spots[(size_t) i];
    const P a = shoulder (i), d = l.hand, trail = l.lag - l.hand;
    const P back = s.held == slap || s.held == glove ? unit (P (a.x - d.x, -60)) : unit (l.hand - l.bead + P (0, 6));
    const float sway = std::sin ((float) now * 1.5f + (float) i * 1.3f) * 5;
    const P b = a + s.elbow + P (sway, sway * 0.6f) + trail * 0.35f, c = d + back * 46.0f + trail * 0.9f;

    constexpr int n = 26; std::array<P, n + 1> mid, nor; std::array<float, n + 1> w;
    for (int k = 0; k <= n; ++k)
    {
        const float t = (float) k / n, u = 1 - t; const auto at = (size_t) k;
        mid[at] = a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
        const P v = (b - a) * (3 * u * u) + (c - b) * (6 * u * t) + (d - c) * (3 * t * t); nor[at] = across (unit (v)); w[at] = 21 * std::pow (u, 0.8f) + 7;
    }
    const auto ribbon = [&] (int from, int to, float inner, float outer)       // a strip of the arm, between two fractions of its width
    {
        Path p; for (int k = from; k <= to; ++k) { const auto q = mid[(size_t) k] + nor[(size_t) k] * (w[(size_t) k] * outer); if (k == from) p.startNewSubPath (q); else p.lineTo (q); }
        for (int k = to; k >= from; --k) p.lineTo (mid[(size_t) k] + nor[(size_t) k] * (w[(size_t) k] * inner)); p.closeSubPath(); return p;
    };
    const auto flush = coral.interpolatedWith (red, 0.35f * frenzy);
    const float under = d.x < a.x ? -1.0f : 1.0f;       // which side the suckers are on: below
    auto arm = ribbon (0, n, -1, 1); arm.addEllipse (disc (d, w[n]));
    g.setColour (ink); g.strokePath (arm, pen (7)); g.setColour (flush); g.fillPath (arm);
    g.setColour (coralDark); g.fillPath (ribbon (0, n, 0.35f * under, under));
    g.setColour (coralLight); g.fillPath (ribbon (4, n - 2, -0.62f * under, -0.36f * under));
    float gone = 0; Path cups, dents;
    for (int k = 3; k <= n; ++k)
    {
        gone += mid[(size_t) k].getDistanceFrom (mid[(size_t) k - 1]); const float r = w[(size_t) k] * 0.37f;
        if (gone < r * 2 + 3.5f) continue;
        gone = 0; const P q = mid[(size_t) k] + nor[(size_t) k] * (w[(size_t) k] * 0.62f * under);
        cups.addEllipse (disc (q, r)); dents.addEllipse (disc (q, r * 0.42f));
    }
    g.setColour (sucker); g.fillPath (cups); g.setColour (coralDark); g.fillPath (dents);
    // a wristband in the arm's own colour, the same as its drum and its card
    const auto band = ribbon (n - 8, n - 4, -1.22f, 1.22f); inked (g, band, octo::armColour (i), 2.8f);
    g.setColour (cream.withAlpha (0.8f)); g.fillPath (ribbon (n - 7, n - 5, -0.25f, 0.25f));
}

void Stage::paintHeld (juce::Graphics& g, int i)
{
    const auto& l = limbs[(size_t) i]; const auto& s = spots[(size_t) i]; const auto col = octo::armColour (i);
    const P h = l.hand; const P way = s.reach > 0 ? unit (l.bead - l.hand) : P(); const float fresh = (float) (now - juce::jmax (l.struck, l.lastHit));
    if (s.held == glove)
    {
        // out of the way when lifted, and nearer to us, so bigger
        const float near = 0.95f + 0.22f * juce::jmin (1.2f, l.lift.x), flat = fresh < 0.07f && ! l.muted ? 0.16f : 0.0f;
        const auto t = AffineTransform::scale (near * (1 + flat), near * (1 - flat)).rotated (-0.5f * l.lift.x - 0.1f).translated (h);
        Path cuff; cuff.addRoundedRectangle (-19, -44, 38, 21, 6); cuff.applyTransform (t); inked (g, cuff, cream);
        Path p; p.startNewSubPath (-25, -24); p.cubicTo (-40, -6, -36, 27, -8, 30); p.cubicTo (24, 34, 38, 14, 33, -8); p.cubicTo (32, -20, 28, -26, 22, -27); p.closeSubPath(); p.applyTransform (t); inked (g, p, col, 3.6f);
        Path th; th.startNewSubPath (-27, -16); th.cubicTo (-44, -12, -44, 14, -26, 13); th.cubicTo (-12, 12, -13, -4, -16, -14); th.applyTransform (t); inked (g, th, col.brighter (0.15f), 3.2f);
        Path sh; sh.startNewSubPath (4, -16); sh.quadraticTo (22, -14, 23, 4); sh.applyTransform (t); g.setColour (cream.withAlpha (0.75f)); g.strokePath (sh, pen (5));
        return;
    }
    if (s.held == slap)
    {
        const float t = l.lift.x; Path tip; tip.startNewSubPath (h); const P o (0.75f, 0.66f - 1.5f * juce::jmin (1.0f, t));
        tip.cubicTo (h + unit (o) * 14.0f, h + P (26, 6 - 26 * t), h + P (18 - 6 * t, -9 - 20 * t)); g.setColour (ink); g.strokePath (tip, pen (17)); g.setColour (coral.interpolatedWith (red, 0.35f * frenzy)); g.strokePath (tip, pen (10.5f)); return;
    }
    const P b = l.bead, tail = h - way * 15.0f, n = across (way);
    if (s.held == stick)
    {
        // where it has just been, when it is moving fast
        g.setColour (ink); g.drawLine ({ tail, b }, 9.5f); g.fillEllipse (disc (b, 6)); g.setColour (juce::Colour (0xffe9c288)); g.drawLine ({ tail, b }, 5); g.fillEllipse (disc (b, 3.8f));
    }
    else if (s.held == mallet)
    {
        g.setColour (ink); g.drawLine ({ tail, b }, 7.5f); g.setColour (cream); g.drawLine ({ tail, b }, 3.4f);
        inked (g, oval (b, 13, 12), col); g.setColour (cream.withAlpha (0.6f)); g.fillEllipse (disc (b + P (-4, -4), 3));
    }
    else
    {
        g.setColour (ink); g.drawLine ({ tail, b }, 9); g.setColour (red); g.drawLine ({ tail, b }, 4.5f);
        const float squeeze = fresh < 0.08f && ! l.muted ? 0.6f : 1.0f; Path head; head.addRoundedRectangle (-14, -24 * squeeze, 28, 48 * squeeze, 5); head.applyTransform (AffineTransform::rotation (std::atan2 (way.y, way.x)).translated (b)); inked (g, head, mustard);
        for (float q : { -0.30f, 0.0f, 0.30f }) { const P m = b + n * (48 * squeeze * q); g.setColour (ink); g.drawLine ({ m - way * 13.0f, m + way * 13.0f }, 2); }
    }
    // the end of the arm, wrapped round the handle
    Path curl; const float turn = std::atan2 (way.y, way.x);
    for (int k = 0; k <= 16; ++k) { const float t = (float) k / 16, r = 9.5f - 4 * t; const auto q = h + P (std::cos (turn + kPi + t * 5.6f) * r, std::sin (turn + kPi + t * 5.6f) * r) + way * (3 * t); if (k == 0) curl.startNewSubPath (q); else curl.lineTo (q); }
    g.setColour (ink); g.strokePath (curl, pen (13)); g.setColour (coral.interpolatedWith (red, 0.35f * frenzy)); g.strokePath (curl, pen (7.5f));
}

// ---------- the mouse ----------
int Stage::drumAt (P p) const
{
    int best = -1; float nearest = 1.0f;
    for (int i = 0; i < octo::kDrums; ++i)
    {
        const auto& s = spots[(size_t) i]; const float r = cymbal (i) ? 62.0f : i == 7 ? 60.0f : s.size + 8;
        const P c = s.drum + P (0, i == 1 || i == 4 || i == 5 ? 18.0f : i == 7 ? -6.0f : 0.0f);
        if (const float d = p.getDistanceFrom (c) / r; d < nearest) { nearest = d; best = i; }
    }
    if (best < 0 && std::pow ((p.x - home.x) / 118, 2.0f) + std::pow ((p.y - home.y + 24) / 112, 2.0f) < 1) return kHead;
    return best;
}
void Stage::mouseMove (const juce::MouseEvent& e)
{
    over = drumAt (e.position);
    setMouseCursor (over >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
void Stage::mouseDown (const juce::MouseEvent& e)
{
    const int i = drumAt (e.position);
    if (i == kHead) { proc.shades = ! proc.shades; return; }
    if (i < 0) return;
    if (onChoose) onChoose (i);
    if (e.mods.isPopupMenu()) return;
    const float far = juce::jmin (1.0f, e.position.getDistanceFrom (spots[(size_t) i].hit) / 70);
    proc.engine.tap (i, 1 - 0.6f * far);       // the middle is loudest
}
juce::String Stage::getTooltip()
{
    if (over < 0) return {};
    if (over == kHead) return proc.shades ? "Too bright?" : "";
    const auto t = proc.takes (over);
    return juce::String (octo::arms()[(size_t) over].name) + ": " + (t == nullptr ? juce::String ("empty. Drop a sample here, or several to have variations.")
         : t->list.size() == 1 ? t->list[0]->name : juce::String (t->list.size()) + " variations") + (t == nullptr ? "" : ". Click to hit it, drop a sample to replace it.");
}
void Stage::filesDropped (const juce::StringArray& names, int x, int y)
{
    const int i = drumAt ({ (float) x, (float) y }); dragging = false; dropOn = -1;
    juce::Array<juce::File> files; for (const auto& n : names) files.add (juce::File (n));
    const bool sound = std::any_of (files.begin(), files.end(), [] (const auto& f) { return ! f.isDirectory() && octo::Sample::looksReadable (f); });
    if (i >= 0 && i < octo::kDrums && sound) { if (onChoose) onChoose (i); proc.load (i, files, false); }
    else proc.loadHeap (files);
}
