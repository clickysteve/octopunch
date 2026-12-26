#include "Engine.h"

namespace octo
{
static inline float clip01 (float x) { return juce::jlimit (0.0f, 1.0f, x); }

// Louder in, squarer out. Quiet drives fade in, so 0 is nothing at all.
static inline float shape (float x, float pre, float post, float mix) { return x + mix * (std::tanh (x * pre) * post - x); }

Engine::Engine() { for (auto& c : cc) c = -1; prepare (44100); }

void Engine::prepare (double rate)
{
    sr = rate;
    water.assign ((size_t) (sr * 0.05) + 8, 0.0f);
    water.resize (water.size() * 2);
    cave.setSampleRate (sr);
    juce::Reverb::Parameters p; p.roomSize = 0.86f; p.damping = 0.75f; p.wetLevel = 0; p.dryLevel = 1; p.width = 1;
    cave.setParameters (p);
    through.prepare (sr);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) stop (v);
    for (auto& b : buses) { b.filter = {}; b.held = {}; b.holdCount = 0; b.busy = b.was = false; }
    deep = {}; deeper = {}; inkLow = {}; inkHeld = {}; inkCount = 0;
    std::fill (water.begin(), water.end(), 0.0f); waterAt = 0;
    env = 0; cave.reset(); caveWet = false; through.reset(); turn = {};
    for (auto& e : seen) { e.loud = 0; e.head = -1; }
}

void Engine::tap (int arm, float velocity, int take)
{
    const auto w = tapQueue.write (1);
    if (w.blockSize1 > 0) taps[(size_t) w.startIndex1] = { arm, velocity, take };
}

void Engine::noteOn (int note, float velocity)
{
    bool wanted = false;
    lastNote.store (note);
    for (int i = 0; i < kArms; ++i)
        if (const auto& a = s.arm[(size_t) i]; a.note == note || a.also == note) { hit (i, velocity, note); wanted = true; }
    if (! wanted) strayNote.store (note);
}

void Engine::noteOff (int note)
{
    for (auto& v : voices) if (v.on && v.note == note && v.held) { v.held = false; if (s.arm[(size_t) v.arm].play != Play::oneShot) kill (v); }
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
    if (v == nullptr)       // all 72 busy: take one that is on its way out, or else the oldest
        for (auto& c : voices) if (v == nullptr || std::make_pair (! c.dying, c.order) < std::make_pair (! v->dying, v->order)) v = &c;

    const double n = sample->length();
    const double lo = juce::jlimit (0.0f, 1.0f, juce::jmin (a.start, a.end)) * n, hi = juce::jlimit (0.0f, 1.0f, juce::jmax (a.start, a.end)) * n;
    v->first = juce::jlimit (0.0, juce::jmax (0.0, n - 16), lo);
    v->len = juce::jmax (juce::jmin (16.0, n), juce::jmin (hi, n) - v->first);
    v->reverse = a.reverse != (m.slop > 0.5f && random() < (m.slop - 0.5f) * 0.4f);
    v->pos = v->len * juce::jmin (0.9f, random() * (a.stumble * 0.5f + m.slop * 0.25f));
    v->semis = either() * a.wander + either() * m.slop * 4;
    const float vel = clip01 (velocity * (1 + either() * m.slop * 0.4f));
    v->gain = 1 - a.velocity + a.velocity * std::pow (vel, 1.5f);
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

    through.setTarget (m.through, 1.0f, 0.8f);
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

void Engine::process (const juce::MidiBuffer& midi, float* left, float* right, const std::array<std::array<float*, 2>, kArms>& own, int n, const Settings& now)
{
    s = now;
    shelf.collect (takes);
    {
        const auto r = tapQueue.read (tapQueue.getNumReady());
        r.forEach ([this] (int i) { const auto& t = taps[(size_t) i]; hit (t.arm, t.velocity, -1, t.take); });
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

        std::array<float, kChunk> mixL {}, mixR {};
        for (size_t i = 0; i < kArms; ++i)
        {
            auto& b = buses[i]; const auto& a = s.arm[i];
            const float to = a.silent ? 0 : a.level, tl = to * juce::jmin (1.0f, 1 - a.pan), tr = to * juce::jmin (1.0f, 1 + a.pan);
            float peak = 0;
            if (b.busy || b.was)
            {
                if (! b.was) { b.gl = tl; b.gr = tr; b.filter = {}; b.held = {}; b.holdCount = 1e6f; }
                dirty (b, a, size);
                const float sl = (tl - b.gl) / (float) size, sr_ = (tr - b.gr) / (float) size;
                for (size_t j = 0; j < (size_t) size; ++j)
                {
                    b.gl += sl; b.gr += sr_;
                    const float l = b.x[0][j] *= b.gl, r = b.x[1][j] *= b.gr;
                    peak = juce::jmax (peak, std::abs (l), std::abs (r));
                }
                const bool out = a.ownOut && own[i][0] != nullptr;
                if (! out) for (size_t j = 0; j < (size_t) size; ++j) { mixL[j] += b.x[0][j]; mixR[j] += b.x[1][j]; }
                b.was = b.busy || peak > 1e-5f;      // let a ringing filter finish
            }
            if (own[i][0] != nullptr)
                for (size_t c = 0; c < 2; ++c) if (auto* o = own[i][c])
                { if (a.ownOut) juce::FloatVectorOperations::copy (o + at, b.x[c].data(), size); else juce::FloatVectorOperations::clear (o + at, size); }
            seen[i].loud.store (juce::jmax (peak, seen[i].loud.load (std::memory_order_relaxed) * meterFall), std::memory_order_relaxed);
        }
        master (mixL.data(), mixR.data(), size);
        juce::FloatVectorOperations::copy (left + at, mixL.data(), size);
        juce::FloatVectorOperations::copy (right + at, mixR.data(), size);
    }

    std::array<juce::uint32, kArms> newest {}; std::array<float, kArms> head; head.fill (-1);
    for (auto& v : voices) if (v.on && v.order >= newest[(size_t) v.arm])
    {
        newest[(size_t) v.arm] = v.order;
        const double p = v.reverse ? v.first + v.len - v.pos : v.first + v.pos;
        head[(size_t) v.arm] = (float) (p / juce::jmax (1, v.sample->length()));
    }
    for (size_t i = 0; i < kArms; ++i) seen[i].head.store (head[i], std::memory_order_relaxed);
}
} // namespace octo
