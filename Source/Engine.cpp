#include "Engine.h"

namespace octo
{
static constexpr double kLongestEcho = 3.0;     // seconds
static inline float clip01 (float x) { return juce::jlimit (0.0f, 1.0f, x); }

// Louder in, squarer out. Quiet drives fade in, so 0 is nothing at all.
static inline float shape (float x, float pre, float post, float mix) { return x + mix * (std::tanh (x * pre) * post - x); }

Engine::Engine() { for (auto& c : cc) c = -1; for (auto& e : effectLoud) e = 0; prepare (44100); }

void Engine::prepare (double rate)
{
    sr = rate;
    water.assign ((size_t) (sr * 0.05) + 8, 0.0f);
    water.resize (water.size() * 2);
    cave.setSampleRate (sr);
    juce::Reverb::Parameters p; p.roomSize = 0.86f; p.damping = 0.75f; p.wetLevel = 0; p.dryLevel = 1; p.width = 1;
    cave.setParameters (p);
    through.prepare (sr); for (auto& b : buses) b.through.prepare (sr);
    tape.assign ((size_t) (sr * kLongestEcho + 8) * 2, 0.0f); hall.setSampleRate (sr);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) stop (v);
    for (auto& b : buses) { b.filter = {}; b.held = {}; b.holdCount = 0; b.busy = b.was = false; b.send = {}; b.gate = 0; b.through.reset(); }
    std::fill (tape.begin(), tape.end(), 0.0f); tapeAt = 0; tapeBack = 0; tapeTop = tapeRumble = {}; hall.reset(); smashEnv = 0; giveBack = {}; for (auto& q : quiet) q = 1 << 30; for (auto& e : effectLoud) e = 0;
    deep = {}; deeper = {}; inkLow = {}; inkHeld = {}; inkCount = 0;
    std::fill (water.begin(), water.end(), 0.0f); waterAt = 0;
    env = 0; cave.reset(); caveWet = false; through.reset(); turn = {};
    for (auto& e : seen) { e.loud = 0; e.head = -1; }
}

void Engine::tap (int arm, float velocity, int take, int key) { queue ({ arm, velocity, take, key }); }
void Engine::release (int key) { queue ({ -1, 0, -1, key }); }
void Engine::queue (const Tap& t)
{
    const juce::SpinLock::ScopedLockType sl (tapping);      // never the audio thread
    const auto w = tapQueue.write (1);
    if (w.blockSize1 > 0) taps[(size_t) w.startIndex1] = t;
    else if (w.blockSize2 > 0) taps[(size_t) w.startIndex2] = t;
}

void Engine::noteOn (int note, float velocity)
{
    bool wanted = false;
    lastNote.store (note);
    for (int i = 0; i < kDrums; ++i)
    {
        const auto& a = s.arm[(size_t) i]; if (a.note != note && a.also != note) continue;
        // The open hat stands in for the ride, and the effects for the crash, until there is one. Projects from before there were
        // either sound as they did, and a drum that somebody else is covering for doesn't pretend to have been hit.
        if (const int c = arms()[(size_t) i].covers; c >= 0 && a.note != note && s.arm[(size_t) c].note == note && has (c)) continue;
        if (! has (i) && a.note == note && std::any_of (arms().begin(), arms().end(), [&] (const Arm& o) { return o.covers == i && s.arm[(size_t) (&o - arms().data())].also == note; })) continue;
        hit (i, velocity, note); wanted = true;
    }
    if (! wanted) strayNote.store (note);
}

void Engine::noteOff (int note)
{
    for (auto& v : voices) if (v.on && v.note == note && v.held) { v.held = false; if (s.arm[(size_t) v.arm].play != Play::oneShot) kill (v); }
}

// What it takes to make a sound as loud as this arm's sounds usually are. The usual is the average of the factory kits', so those hardly change.
float Engine::matched (int arm, const Sample& s) const
{
    static constexpr std::array<float, kDrums> usual { -4.5f, -5, -13.5f, -9, -5, -5, -5.5f, -8, -6.5f, -7.5f };       // dB, by Sample::loud's reckoning
    float loud = s.loud, peak = s.peak;
    // Layers are meant to differ: they all move together, by as much as the loudest needs.
    if (this->s.arm[(size_t) arm].pick == Pick::byVelocity) for (const auto* t : takes[(size_t) arm]->list) if (t->loud > loud) { loud = t->loud; peak = t->peak; }
    if (loud < 1.0e-9f || peak <= 0) return 1;
    const float g = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, usual[(size_t) arm] - 10 * std::log10 (loud)));
    return g > 1 ? juce::jmax (1.0f, juce::jmin (g, 1 / peak)) : g;      // turned up only as far as it goes without clipping
}

void Engine::hit (int arm, float velocity, int note, int wantedTake)
{
    const auto& a = s.arm[(size_t) arm]; const auto& m = s.master;
    auto& look = seen[(size_t) arm];
    look.velocity.store (velocity); look.hits.fetch_add (1);

    // Whoever shares a choke group stops, whether or not this arm has anything to play.
    if (a.choke > 0) for (auto& v : voices) if (v.on && v.arm != arm && s.arm[(size_t) v.arm].choke == a.choke) kill (v);

    const auto& set = takes[(size_t) arm];
    const int count = set != nullptr ? set->list.size() : 0;
    if (count == 0) return;

    int take = 0; auto& t = turn[(size_t) arm];
    if (wantedTake >= 0) take = juce::jmin (wantedTake, count - 1);
    else if (count > 1) switch (a.pick)
    {
        case Pick::inTurn:     take = t % count; t = (take + 1) % count; break;
        case Pick::random:     take = (t + 1 + juce::jmin (count - 2, (int) (random() * (float) (count - 1)))) % count; t = take; break;   // never the same twice running
        case Pick::byVelocity: take = juce::jmin (count - 1, (int) (velocity * (float) count)); break;
    }
    const auto* sample = set->list.getObjectPointerUnchecked (take);
    look.take.store (take);
    if (sample->length() == 0) return;      // a sound that has gone missing

    // Too many of its own already? The oldest goes.
    for (;;)
    {
        Voice* oldest = nullptr; int ringing = 0;
        for (auto& v : voices) if (v.on && ! v.dying && v.arm == arm) { ++ringing; if (oldest == nullptr || v.order < oldest->order) oldest = &v; }
        if (ringing < a.overlap || oldest == nullptr) break;
        kill (*oldest);
    }

    Voice* v = nullptr;
    for (auto& c : voices) if (! c.on) { v = &c; break; }
    if (v == nullptr)       // all of them busy: take one that is on its way out, or else the oldest
        for (auto& c : voices) if (v == nullptr || std::make_pair (! c.dying, c.order) < std::make_pair (! v->dying, v->order)) v = &c;

    // The arm's start and end are within the variation's own.
    const auto& own = sample->trim; const double n = sample->length(), first = own.start * n, room = (own.end - own.start) * n;
    const double lo = first + juce::jlimit (0.0f, 1.0f, juce::jmin (a.start, a.end)) * room, hi = first + juce::jlimit (0.0f, 1.0f, juce::jmax (a.start, a.end)) * room;
    v->first = juce::jlimit (0.0, juce::jmax (0.0, n - 16), lo);
    v->len = juce::jmax (juce::jmin (16.0, n), juce::jmin (hi, n) - v->first);
    v->reverse = a.reverse != (m.slop > 0.5f && random() < (m.slop - 0.5f) * 0.4f);
    v->pos = v->len * juce::jmin (0.9f, random() * (a.stumble * 0.5f + m.slop * 0.25f));
    v->semis = own.pitch + either() * a.wander + either() * m.slop * 4;
    const float vel = clip01 (velocity * (1 + either() * m.slop * 0.4f));
    v->gain = (1 - a.velocity + a.velocity * std::pow (vel, 1.5f)) * juce::Decibels::decibelsToGain (own.level) * (m.match ? matched (arm, *sample) : 1.0f);
    v->hold = set; v->sample = sample; v->arm = arm; v->take = take; v->note = note; v->order = ++order;
    v->env = v->punch = v->fade = 1; v->age = 0; v->dying = false; v->held = note >= 0; v->on = true;
}

void Engine::renderVoice (Voice& v, int from, int to)
{
    const auto& a = s.arm[(size_t) v.arm]; const auto& m = s.master; const auto& smp = *v.sample;
    auto& bus = buses[(size_t) v.arm]; bus.busy = true;
    const float* const src[2] { smp.audio.getReadPointer (0), smp.audio.getReadPointer (smp.audio.getNumChannels() - 1) };
    const bool stereo = smp.audio.getNumChannels() > 1;
    const int size = smp.length();
    const double rate = std::exp2 ((a.pitch + m.pitch + v.semis) / 12.0) * smp.rate / sr;
    const bool loop = a.play == Play::loop && (v.held || v.dying);     // a tap from the window has no key to hold, so it plays once

    const float attack = (float) (a.attack * sr), startFade = v.first > 0 || v.reverse || v.pos > 0 || loop ? (float) (0.0005 * sr) : 0.0f, rise = juce::jmax (attack, startFade);
    const float endFade = (float) (0.0015 * sr);
    const bool whole = a.decay >= kWholeSample * 0.999f;
    float decay = 1;
    if (! whole || m.snip > 0)
    {
        double secs = whole ? juce::jmin ((double) kWholeSample, v.len / (rate * sr)) : (double) a.decay;
        secs = juce::jmax (0.006, secs * std::pow (0.02, (double) m.snip));
        decay = (float) std::exp (-6.9 / (secs * sr));       // down 60 dB in that time
    }
    const float punchFall = (float) std::exp (-1.0 / (0.010 * sr)), dieStep = (float) (1.0 / (0.004 * sr));
    const double seam = loop ? juce::jmin (256.0, v.len * 0.25) : 0;

    const auto at = [&] (const float* d, double logical)
    {
        const double p = v.reverse ? v.first + v.len - 1 - logical : v.first + logical;
        const int i = (int) std::floor (p); const float f = (float) (p - i);
        const auto get = [&] (int j) { return j >= 0 && j < size ? d[j] : 0.0f; };
        float y0, y1, y2, y3;
        if (i >= 1 && i + 2 < size) { y0 = d[i - 1]; y1 = d[i]; y2 = d[i + 1]; y3 = d[i + 2]; }
        else { y0 = get (i - 1); y1 = get (i); y2 = get (i + 1); y3 = get (i + 2); }
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    };

    for (int i = from; i < to; ++i)
    {
        if (v.pos >= v.len) { if (loop) v.pos = std::fmod (v.pos, v.len); else { stop (v); return; } }
        float g = v.gain * v.env * v.fade;
        if ((float) v.age < rise) g *= (float) v.age / rise; else v.env *= decay;
        if (! loop) g *= juce::jmin (1.0f, (float) ((v.len - v.pos) / rate) / endFade);
        g *= (1 + 1.5f * m.punch * v.punch) * (1 - 0.25f * m.punch * (1 - v.punch));
        v.punch *= punchFall;

        float l = at (src[0], v.pos), r = stereo ? at (src[1], v.pos) : l;
        if (loop && v.pos > v.len - seam)      // the join: fade into what comes before the start
        {
            const float x = (float) ((v.pos - (v.len - seam)) / seam);
            const float l2 = at (src[0], v.pos - v.len), r2 = stereo ? at (src[1], v.pos - v.len) : l2;
            l += x * (l2 - l); r += x * (r2 - r);
        }
        bus.x[0][(size_t) i] += l * g; bus.x[1][(size_t) i] += r * g;
        v.pos += rate; ++v.age;
        if (v.dying && (v.fade -= dieStep) <= 0) { stop (v); return; }
        if (v.env < 0.0005f) { stop (v); return; }
    }
}

void Engine::render (int from, int to) { if (to > from) for (auto& v : voices) if (v.on) renderVoice (v, from, to); }

// Drive, then crush, then tone: one lot for each arm.
void Engine::dirty (Bus& b, const ArmSettings& a, int n)
{
    if (a.drive > 0)
    {
        const float pre = 1 + a.drive * a.drive * 30, post = 1 / std::pow (pre, 0.55f), mix = juce::jmin (1.0f, a.drive * 8);
        for (auto& c : b.x) for (int i = 0; i < n; ++i) c[(size_t) i] = shape (c[(size_t) i], pre, post, mix);
    }
    if (a.crush > 0)
    {
        const float every = 1 + a.crush * a.crush * 24 * (float) (sr / 48000), steps = std::exp2 (15 - a.crush * 11.5f);
        for (int i = 0; i < n; ++i)
        {
            b.holdCount += 1;
            if (b.holdCount >= every) { b.holdCount = b.holdCount >= 2 * every ? 0 : b.holdCount - every; for (size_t c = 0; c < 2; ++c) b.held[c] = std::round (b.x[c][(size_t) i] * steps) / steps; }
            for (size_t c = 0; c < 2; ++c) b.x[c][(size_t) i] = b.held[c];
        }
    }
    if (std::abs (a.tone) > 0.004f)
    {
        const bool low = a.tone < 0;
        const double hz = low ? 20000 * std::pow (70.0 / 20000, (double) -a.tone) : 20 * std::pow (9000.0 / 20, (double) a.tone);
        const float g = (float) std::tan (juce::MathConstants<double>::pi * juce::jmin (0.45, hz / sr)), k = 1.414f - 1.32f * a.peak;
        for (size_t c = 0; c < 2; ++c) for (int i = 0; i < n; ++i)
        {
            float lo, hi; b.filter[c].step (b.x[c][(size_t) i], g, k, lo, hi);
            b.x[c][(size_t) i] = low ? lo : hi;
        }
    }
}

// An arm's own output stage. Some of them hiss, so it only runs while there is something to hear, and closes softly afterwards.
void Engine::colour (Bus& b, int mode, int n)
{
    b.through.setTarget (mode, 1.0f, 0.8f);
    if (mode == 0 && b.through.getMode() == 0 && b.gate == 0) { return; }
    const float open = (float) (1 / (0.002 * sr)), close = (float) (1 / (0.25 * sr));
    for (size_t i = 0; i < (size_t) n; ++i)
    {
        b.gate = b.busy ? juce::jmin (1.0f, b.gate + open) : juce::jmax (0.0f, b.gate - close);
        const float l = b.x[0][i], r = b.x[1][i];
        b.through.process (b.x[0][i], b.x[1][i]);
        b.x[0][i] = l + b.gate * (b.x[0][i] - l); b.x[1][i] = r + b.gate * (b.x[1][i] - r);
    }
}

// Echo, cave and smash: whatever the arms send them, added to the mix. Each rests once it has died away.
void Engine::effects (float* l, float* r, int n)
{
    const auto& m = s.master; float* const out[2] { l, r };
    const std::array<float, kEffects> levels { m.echoLevel, m.caveLevel, m.smashLevel };
    const float fall = std::exp (-(float) n / (float) (0.12 * sr));
    for (size_t e = 0; e < kEffects; ++e)
    {
        auto& x = sent[e]; float in = 0, back = 0;
        for (const auto& c : x) for (int i = 0; i < n; ++i) in = juce::jmax (in, std::abs (c[(size_t) i]));
        if (in > 1e-6f)
        {
            if (quiet[e] > (int) (kLongestEcho * sr) + n) giveBack[e] = levels[e];       // it was asleep
            quiet[e] = 0;
        }
        if (quiet[e] <= (int) (kLongestEcho * sr) + n)
        {
            if (e == kEcho)
            {
                const int half = (int) tape.size() / 2;
                const double want = juce::jlimit (32.0, (double) half - 4, m.echoSecs * sr), chase = 1 - std::exp (-1 / (0.06 * sr));
                if (tapeBack <= 0 || (quiet[e] == 0 && effectLoud[e].load (std::memory_order_relaxed) < 1e-5f)) tapeBack = want;
                const float dark = 1 - std::exp (-6.2832f * 4200 / (float) sr), rumble = 1 - std::exp (-6.2832f * 110 / (float) sr), again = juce::jmin (0.96f, m.echoRepeats);
                for (int i = 0; i < n; ++i)
                {
                    tapeBack += chase * (want - tapeBack);       // the heads slide, so a new time bends the pitch on the way
                    double p = tapeAt - tapeBack; if (p < 0) p += half;
                    const int j = juce::jmin (half - 1, (int) p); const float f = (float) (p - j);
                    for (size_t c = 0; c < 2; ++c)
                    {
                        float* line = tape.data() + (int) c * half;
                        const float y = line[j] + f * (line[j + 1 < half ? j + 1 : 0] - line[j]);
                        tapeTop[c] += dark * (y - tapeTop[c]); tapeRumble[c] += rumble * (tapeTop[c] - tapeRumble[c]);
                        line[tapeAt] = x[c][(size_t) i] + std::tanh ((tapeTop[c] - tapeRumble[c]) * again);
                        x[c][(size_t) i] = y;
                    }
                    if (++tapeAt >= half) tapeAt = 0;
                }
            }
            else if (e == kCave)
            {
                juce::Reverb::Parameters p; p.roomSize = 0.35f + 0.62f * m.caveSize; p.damping = 0.95f - 0.9f * m.caveTone; p.wetLevel = 0.55f; p.dryLevel = 0; p.width = 1;
                hall.setParameters (p); hall.processStereo (x[0].data(), x[1].data(), n);
            }
            else        // squashed flat and driven, to sit underneath the real thing
            {
                const float up = 1 - std::exp (-1 / (float) (0.0008 * sr)), down = 1 - std::exp (-1 / (float) ((0.35 - 0.31 * m.smashPump) * sr));
                const float pre = 1 + m.smashGrit * m.smashGrit * 14, post = 1 / std::pow (pre, 0.5f);
                for (size_t i = 0; i < (size_t) n; ++i)
                {
                    const float level = juce::jmax (std::abs (x[0][i]), std::abs (x[1][i]));
                    smashEnv += (level > smashEnv ? up : down) * (level - smashEnv);
                    const float g = 0.5f / juce::jmax (0.035f, smashEnv);        // everything over -29 dB comes out as loud as everything else
                    for (auto& c : x) c[i] = std::tanh (c[i] * g * pre) * post;
                }
            }
            const float step = (levels[e] - giveBack[e]) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                giveBack[e] += step;
                for (size_t c = 0; c < 2; ++c) { const float y = x[c][(size_t) i] * giveBack[e]; back = juce::jmax (back, std::abs (x[c][(size_t) i])); out[c][i] += y; }
            }
            giveBack[e] = levels[e];
            quiet[e] = back > 1e-5f || in > 1e-6f ? 0 : quiet[e] + n;
            back *= levels[e];
        }
        effectLoud[e].store (juce::jmax (back, effectLoud[e].load (std::memory_order_relaxed) * fall), std::memory_order_relaxed);
    }
}

void Engine::master (float* l, float* r, int n)
{
    const auto& m = s.master;
    const float ease = 1 - std::exp (-(float) n / (float) (0.03 * sr));
    const auto glide = [ease] (float& now, float to) { now += ease * (to - now); if (std::abs (to - now) < 0.0005f) now = to; };
    glide (inkNow, m.ink); glide (diveNow, m.dive); glide (squeezeNow, m.squeeze);
    float* const out[2] { l, r };

    if (inkNow > 0)     // thick and dark: driven, a little crushed, with the top rolled off
    {
        const float pre = 1 + inkNow * inkNow * 18, post = 1 / std::pow (pre, 0.6f), mix = juce::jmin (1.0f, inkNow * 6), crush = juce::jmax (0.0f, inkNow - 0.35f);
        const float every = 1 + crush * 9 * (float) (sr / 48000), fall = 1 - std::exp (-6.2832f * 20000 * std::pow (0.2f, inkNow) / (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const bool fresh = (inkCount += 1) >= every; if (fresh) inkCount -= every;
            for (size_t c = 0; c < 2; ++c)
            {
                if (fresh) inkHeld[c] = shape (out[c][i] + 0.12f * inkNow * out[c][i] * out[c][i], pre, post, mix);
                inkLow[c] += fall * (inkHeld[c] - inkLow[c]); out[c][i] = inkLow[c];
            }
        }
    }
    if (diveNow > 0)    // under the water: muffled, seasick, and further away
    {
        const int half = (int) water.size() / 2;
        const double hz = 19000 * std::pow (170.0 / 19000, (double) diveNow) * (1 + 0.25 * diveNow * std::sin (swell * 0.61));
        const float g = (float) std::tan (juce::MathConstants<double>::pi * juce::jmin (0.45, hz / sr));
        for (int i = 0; i < n; ++i)
        {
            swell += 6.283185 * 0.8 / sr;
            for (size_t c = 0; c < 2; ++c)
            {
                float* line = water.data() + (int) c * half;
                line[waterAt] = out[c][i];
                const double back = diveNow * sr * (0.004 + 0.0022 * std::sin (swell + (double) c * 1.1));
                double p = waterAt - back; if (p < 0) p += half;
                const int j = (int) p; const float f = (float) (p - j);
                const float x = line[j] + f * (line[j + 1 < half ? j + 1 : 0] - line[j]);
                float lo, hi; deep[c].step (x, g, 0.9f, lo, hi); deeper[c].step (lo, g, 1.6f, lo, hi);
                out[c][i] = lo * (1 + 0.5f * diveNow);
            }
            if (++waterAt >= half) waterAt = 0;
        }
        auto p = cave.getParameters(); p.wetLevel = 0.30f * diveNow; p.dryLevel = 1 - 0.3f * diveNow; cave.setParameters (p);
        cave.processStereo (l, r, n); caveWet = true;
    }
    else if (caveWet) { cave.reset(); caveWet = false; deep = {}; deeper = {}; std::fill (water.begin(), water.end(), 0.0f); }

    float most = 0;
    if (squeezeNow > 0)
    {
        const float threshold = -4 - 24 * squeezeNow, slope = 1 - 1 / (1 + 7 * squeezeNow), makeup = -threshold * slope * 0.55f;
        const float up = 1 - std::exp (-1 / (float) (0.004 * sr)), down = 1 - std::exp (-1 / (float) (0.11 * sr));
        for (int i = 0; i < n; ++i)
        {
            const float level = juce::jmax (std::abs (l[i]), std::abs (r[i]));
            env += (level > env ? up : down) * (level - env);
            const float over = juce::jmax (0.0f, juce::Decibels::gainToDecibels (env, -100.0f) - threshold) * slope;
            const float g = juce::Decibels::decibelsToGain (makeup - over);
            most = juce::jmax (most, over); l[i] *= g; r[i] *= g;
        }
    }
    squeezedDb.store (most, std::memory_order_relaxed);

    through.setTarget (m.through, 1.0f, m.amount);
    if (m.through != 0 || through.getMode() != 0) for (int i = 0; i < n; ++i) through.process (l[i], r[i]);

    const float step = (m.level - outGain) / (float) n;
    float pl = 0, pr = 0;
    for (int i = 0; i < n; ++i)
    {
        outGain += step; l[i] *= outGain; r[i] *= outGain;
        if (m.limit) for (auto* c : out) if (const float x = std::abs (c[i]); x > 0.8f) c[i] = std::copysign (0.8f + 0.2f * std::tanh ((x - 0.8f) / 0.2f), c[i]);
        pl = juce::jmax (pl, std::abs (l[i])); pr = juce::jmax (pr, std::abs (r[i]));
    }
    outGain = m.level;
    const float fall = std::exp (-(float) n / (float) (0.12 * sr));
    loudL.store (juce::jmax (pl, loudL.load (std::memory_order_relaxed) * fall), std::memory_order_relaxed);
    loudR.store (juce::jmax (pr, loudR.load (std::memory_order_relaxed) * fall), std::memory_order_relaxed);
}

void Engine::process (const juce::MidiBuffer& midi, float* left, float* right, const std::array<std::array<float*, 2>, kDrums>& own, int n, const Settings& now)
{
    s = now;
    shelf.collect (takes);
    {
        const auto r = tapQueue.read (tapQueue.getNumReady());
        r.forEach ([this] (int i) { const auto& t = taps[(size_t) i]; if (t.arm < 0) noteOff (t.key); else hit (t.arm, t.velocity, t.key, t.take); });
        if (quietPlease.exchange (false)) { for (auto& v : voices) if (v.on) kill (v); }
    }

    auto event = midi.begin(); const auto last = midi.end();
    const float meterFall = std::exp (-(float) kChunk / (float) (0.10 * sr));
    for (int at = 0; at < n; at += kChunk)
    {
        const int size = juce::jmin (kChunk, n - at); int done = 0;
        for (auto& b : buses) { for (auto& c : b.x) c.fill (0); b.busy = false; }
        for (; event != last; ++event)
        {
            const auto e = *event; const int when = e.samplePosition - at;
            if (when >= size && at + size < n) break;       // anything late goes in the last chunk
            const int to = juce::jlimit (done, size, when);
            render (done, to); done = to;
            const auto* d = e.data;                         // read as bytes: a MidiMessage would copy, and long ones allocate
            if (e.numBytes < 2 || e.numBytes > 3 || d[0] >= 0xf0) continue;
            if (s.master.channel != 0 && (d[0] & 15) + 1 != s.master.channel) continue;
            const int kind = d[0] & 0xf0, one = d[1] & 127, two = e.numBytes > 2 ? d[2] & 127 : 0;
            if (kind == 0x90 && two > 0) noteOn (one, (float) two / 127);
            else if (kind == 0x90 || kind == 0x80) noteOff (one);
            else if (kind == 0xb0)
            {
                if (one >= kFirstCc && one < kFirstCc + kMacros) cc[(size_t) (one - kFirstCc)].store ((float) two / 127);
                else if (one == 120) { for (auto& v : voices) if (v.on) kill (v); }
                else if (one == 123) { for (auto& v : voices) if (v.on && s.arm[(size_t) v.arm].play != Play::oneShot) kill (v); }
            }
        }
        render (done, size);

        std::array<float, kChunk> mixL {}, mixR {}; for (auto& e : sent) for (auto& c : e) c.fill (0);
        for (size_t i = 0; i < kDrums; ++i)
        {
            auto& b = buses[i]; const auto& a = s.arm[i];
            const float to = a.silent ? 0 : a.level, tl = to * juce::jmin (1.0f, 1 - a.pan), tr = to * juce::jmin (1.0f, 1 + a.pan);
            float peak = 0;
            if (b.busy || b.was)
            {
                if (! b.was) { b.gl = tl; b.gr = tr; b.send = { a.echo, a.cave, a.smash }; b.filter = {}; b.held = {}; b.holdCount = 1e6f; }
                dirty (b, a, size); colour (b, a.through, size);
                const float sl = (tl - b.gl) / (float) size, sr_ = (tr - b.gr) / (float) size;
                for (size_t j = 0; j < (size_t) size; ++j)
                {
                    b.gl += sl; b.gr += sr_;
                    const float l = b.x[0][j] *= b.gl, r = b.x[1][j] *= b.gr;
                    peak = juce::jmax (peak, std::abs (l), std::abs (r));
                }
                const bool out = a.ownOut && own[i][0] != nullptr;
                if (! out) for (size_t j = 0; j < (size_t) size; ++j) { mixL[j] += b.x[0][j]; mixR[j] += b.x[1][j]; }
                const std::array<float, kEffects> sends { a.echo, a.cave, a.smash };
                for (size_t e = 0; e < kEffects; ++e)
                    if (sends[e] > 0 || b.send[e] > 0)
                    {
                        const float step = (sends[e] - b.send[e]) / (float) size;
                        for (size_t j = 0; j < (size_t) size; ++j) { b.send[e] += step; for (size_t c = 0; c < 2; ++c) sent[e][c][j] += b.x[c][j] * b.send[e]; }
                        b.send[e] = sends[e];
                    }
                b.was = b.busy || peak > 1e-5f;      // let a ringing filter finish
            }
            if (own[i][0] != nullptr)
                for (size_t c = 0; c < 2; ++c) if (auto* o = own[i][c])
                { if (a.ownOut) juce::FloatVectorOperations::copy (o + at, b.x[c].data(), size); else juce::FloatVectorOperations::clear (o + at, size); }
            seen[i].loud.store (juce::jmax (peak, seen[i].loud.load (std::memory_order_relaxed) * meterFall), std::memory_order_relaxed);
        }
        effects (mixL.data(), mixR.data(), size);
        master (mixL.data(), mixR.data(), size);
        juce::FloatVectorOperations::copy (left + at, mixL.data(), size);
        juce::FloatVectorOperations::copy (right + at, mixR.data(), size);
    }

    audition.render (left, right, n, sr);

    std::array<juce::uint32, kDrums> newest {}; std::array<float, kDrums> head; head.fill (-1);
    for (auto& v : voices) if (v.on && v.order >= newest[(size_t) v.arm])
    {
        newest[(size_t) v.arm] = v.order;
        const double p = v.reverse ? v.first + v.len - v.pos : v.first + v.pos;
        head[(size_t) v.arm] = (float) (p / juce::jmax (1, v.sample->length()));
    }
    for (size_t i = 0; i < kDrums; ++i) seen[i].head.store (head[i], std::memory_order_relaxed);
}
} // namespace octo
