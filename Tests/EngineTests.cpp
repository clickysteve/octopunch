// The sound engine on its own: when things start, what stops them, and that it never does anything rude on the audio thread.
#include "Engine.h"
#include "Check.h"
#include <atomic>
#include <chrono>
#include <thread>
using namespace octo;

// Counts every allocation made by this thread while it is told to.
static std::atomic<bool> watching { false }; static std::atomic<int> allocations { 0 };
#if JUCE_MAC
#include <pthread.h>
static pthread_t audioThread;      // not a thread_local: making one of those allocates, and round it goes
extern "C" { typedef void (malloc_logger_t) (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t); extern malloc_logger_t* malloc_logger; }
static void counted (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) { if (watching && pthread_equal (pthread_self(), audioThread)) ++allocations; }
#endif

static Sample::Ptr sound (std::function<float (int)> f, int n, double rate = 48000, int channels = 1)
{
    Sample::Ptr s = new Sample; s->name = "test"; s->rate = rate; s->audio.setSize (channels, n);
    for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) s->audio.setSample (c, i, f (i));
    return s;
}
static Takes::Ptr takes (std::initializer_list<Sample::Ptr> l) { Takes::Ptr t = new Takes; for (auto& s : l) t->list.add (s); return t; }
static Sample::Ptr flat (float v, int n = 4800) { return sound ([v] (int) { return v; }, n); }

struct Rig
{
    Engine e; Settings s; double rate;
    explicit Rig (double r = 48000) : rate (r)
    {
        e.prepare (r); s.master.limit = false;
        for (int i = 0; i < kDrums; ++i) { auto& a = s.arm[(size_t) i]; a.note = arms()[(size_t) i].note; a.also = arms()[(size_t) i].also; a.velocity = 0; }
    }
    // Plays the notes ({sample, note, velocity}; velocity 0 lets go) in blocks of `block`.
    struct Note { int at, note; float v; int channel = 1; };
    juce::AudioBuffer<float> play (int n, std::vector<Note> notes, int block = 256, std::array<bool, kDrums> own = {})
    {
        juce::AudioBuffer<float> out (2 + 2 * kDrums, n); out.clear(); juce::MidiBuffer m; m.ensureSize (4096);
        for (int at = 0; at < n; at += block)
        {
            const int c = juce::jmin (block, n - at); m.clear();
            for (auto& x : notes) if (x.at >= at && x.at < at + c) m.addEvent (x.v > 0 ? juce::MidiMessage::noteOn (x.channel, x.note, x.v) : juce::MidiMessage::noteOff (x.channel, x.note), x.at - at);
            std::array<std::array<float*, 2>, kDrums> buses {};
            for (int i = 0; i < kDrums; ++i) if (own[(size_t) i]) buses[(size_t) i] = { out.getWritePointer (2 + 2 * i, at), out.getWritePointer (3 + 2 * i, at) };
            watching = true; e.process (m, out.getWritePointer (0, at), out.getWritePointer (1, at), buses, c, s); watching = false;
        }
        return out;
    }
};
static float peak (const juce::AudioBuffer<float>& b, int from, int to, int ch = 0) { return b.getMagnitude (ch, from, to - from); }
static int firstSound (const juce::AudioBuffer<float>& b, float over = 1.0e-4f, int ch = 0) { for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (ch, i)) > over) return i; return -1; }

static void timing()
{
    for (int block : { 1, 32, 64, 100, 511, 1024 }) for (int at : { 0, 1, 63, 64, 777, 1500 })
    {
        Rig r; r.e.shelf.put (0, takes ({ flat (0.5f) }));
        NEAR (firstSound (r.play (2048, { { at, 36, 1 } }, block)), at, 0);
    }
    // the same whatever the block size
    Rig a, b; for (auto* r : { &a, &b }) { r->e.shelf.put (0, takes ({ sound ([] (int i) { return std::sin ((float) i * 0.05f); }, 6000) })); r->s.arm[0].drive = 0.4f; r->s.arm[0].tone = -0.4f; }
    const auto x = a.play (8192, { { 100, 36, 1 }, { 3000, 36, 0.5f } }, 64), y = b.play (8192, { { 100, 36, 1 }, { 3000, 36, 0.5f } }, 333);
    float worst = 0; for (int i = 0; i < 8192; ++i) worst = juce::jmax (worst, std::abs (x.getSample (0, i) - y.getSample (0, i)));
    CHECK (worst < 0.01f);
}
static void notes()
{
    Rig r; for (int i = 0; i < kDrums; ++i) r.e.shelf.put (i, takes ({ flat (0.3f) }));
    std::array<bool, kDrums> own; own.fill (true); for (auto& a : r.s.arm) a.ownOut = true;
    for (int i = 0; i < kDrums; ++i) for (int n : { arms()[(size_t) i].note, arms()[(size_t) i].also })
    {
        const int whose = n == 51 ? kRideDrum : n == 49 ? kCrashDrum : i;       // OPEN and FX leave these alone when there is a ride and a crash
        r.e.reset(); const auto b = r.play (512, { { 0, n, 1 } }, 256, own);
        for (int k = 0; k < kDrums; ++k) CHECK ((peak (b, 0, 512, 2 + 2 * k) > 0.01f) == (k == whose));
    }
    // With no ride, OPEN stands in for it, and FX for the crash; and nobody pretends to have hit the one that isn't there. Anybody else who listens to that note goes on doing so.
    const auto who = [&] (int note) { r.e.reset(); std::array<juce::uint32, kDrums> was {}; for (size_t i = 0; i < kDrums; ++i) was[i] = r.e.seen[i].hits.load(); r.play (64, { { 0, note, 1 } }); juce::String s; for (size_t i = 0; i < kDrums; ++i) if (r.e.seen[i].hits.load() != was[i]) s << (int) i; return s; };
    CHECK (who (51) == "8"); CHECK (who (49) == "9"); CHECK (who (46) == "3"); r.s.arm[0].also = 51; CHECK (who (51) == "08"); r.s.arm[0].also = 35;
    r.e.shelf.put (kRideDrum, nullptr); CHECK (who (51) == "3"); CHECK (who (59) == "8"); CHECK (who (49) == "9"); r.s.arm[3].also = kNoNote; CHECK (who (51) == "8"); r.s.arm[3].also = 51;
    r.e.shelf.put (kCrashDrum, nullptr); CHECK (who (49) == "6"); r.s.arm[kRideDrum].note = 70; r.e.shelf.put (kRideDrum, takes ({ flat (0.3f) })); CHECK (who (51) == "3"); CHECK (who (70) == "8"); r.s.arm[kRideDrum].note = 51;
    // who reaches for a cymbal: the usual one, unless it has just hit something else
    { Reach a; CHECK (a.strike (0, 1) == 0); CHECK (a.strike (kRideDrum, 1) == 3); CHECK (a.strike (kCrashDrum, 1) == 6); a.settle (1.1); CHECK (a.at[3] == kRideDrum); a.settle (2); CHECK (a.at[3] == 3); a.strike (3, 3); CHECK (a.strike (kRideDrum, 3) == 7); a.strike (kRideDrum, 3.02); CHECK (a.at[3] == 3); }
    r.e.strayNote = kNoNote; r.play (64, { { 0, 100, 1 } }); NEAR (r.e.strayNote.load(), 100, 0); NEAR (r.e.lastNote.load(), 100, 0);
    r.e.reset(); r.s.master.channel = 3;
    CHECK (firstSound (r.play (256, { { 0, 36, 1, 2 } })) < 0); CHECK (firstSound (r.play (256, { { 0, 36, 1, 3 } })) >= 0);
}
static std::vector<float> levels (Rig& r, int arm, int hits, std::function<float (int)> v)
{
    std::vector<float> out; for (int i = 0; i < hits; ++i) { r.e.reset(); const auto b = r.play (512, { { 0, arms()[(size_t) arm].note, v (i) } }); out.push_back (peak (b, 100, 400)); } return out;
}
static void variations()
{
    const auto four = takes ({ flat (0.1f), flat (0.2f), flat (0.3f), flat (0.4f) });
    const auto which = [] (Rig& r, int hits, std::function<float (int)> v)       // without a reset, which would start the turns again
    { std::vector<int> t; for (int i = 0; i < hits; ++i) { r.play (64, { { 0, 36, v (i) } }); t.push_back (r.e.seen[0].take.load()); } return t; };
    { Rig r; r.e.shelf.put (0, four); CHECK ((which (r, 6, [] (int) { return 1.0f; }) == std::vector<int> { 0, 1, 2, 3, 0, 1 })); }
    { Rig r; r.e.shelf.put (0, four); r.s.arm[0].pick = Pick::byVelocity; CHECK ((which (r, 4, [] (int i) { return 0.12f + 0.25f * (float) i; }) == std::vector<int> { 0, 1, 2, 3 })); CHECK (which (r, 1, [] (int) { return 1.0f; })[0] == 3); }
    {
        Rig r; r.e.shelf.put (0, four); r.s.arm[0].pick = Pick::random; const auto t = which (r, 200, [] (int) { return 1.0f; }); std::array<int, 4> n {};
        bool twice = false; for (size_t i = 0; i < t.size(); ++i) { ++n[(size_t) t[i]]; twice = twice || (i > 0 && t[i] == t[i - 1]); }
        CHECK (! twice); for (int c : n) CHECK (c > 25);
    }
    // each has a part, a tuning and a level of its own, and shares its audio with the one it was made from
    {
        const auto ramp = sound ([] (int i) { return (float) i / 48000; }, 48000); Rig r; r.e.shelf.put (0, takes ({ ramp, ramp->with ({ 0.5f, 0.75f, 0, 0 }), ramp->with ({ 0, 1, 12, 0 }), ramp->with ({ 0, 1, 0, -6.0206f }) }));
        CHECK (r.e.shelf.get (0)->list[1]->audio.getReadPointer (0) == ramp->audio.getReadPointer (0));
        const auto one = [&] (int take) { r.e.reset(); r.e.tap (0, 1, take); return r.play (30000, {}); };
        const auto plain = one (0), part = one (1), high = one (2), quiet = one (3); const float scale = plain.getSample (0, 12000) / 0.25f;
        NEAR (part.getSample (0, 4800) / scale, 0.6, 0.002); CHECK (peak (part, 12100, 30000) < 1.0e-4f); NEAR (high.getSample (0, 6000) / scale, 0.25, 0.002); NEAR (quiet.getSample (0, 12000) / scale, 0.125, 0.002);
        r.s.arm[0].start = 0.5f; const auto both = one (1); NEAR (both.getSample (0, 2400) / scale, 0.675, 0.002); CHECK (peak (both, 6100, 30000) < 1.0e-4f);       // the arm's start is within it
        const Trim silly = Trim { std::nanf (""), -3, 900, -900 }.sane(); CHECK (silly.start == 0 && silly.end > 0 && silly.pitch == Trim::kPitch && silly.level == -Trim::kLevel);
    }
    // choosing one from the window
    Rig r; r.e.shelf.put (0, four); r.e.tap (0, 1, 2); r.play (64, {}); NEAR (r.e.seen[0].take.load(), 2, 0);
}
static void dynamics()
{
    Rig r; r.e.shelf.put (0, takes ({ flat (0.5f) })); r.s.arm[0].velocity = 1; auto l = levels (r, 0, 3, [] (int i) { return i == 0 ? 0.2f : i == 1 ? 0.6f : 1.0f; }); CHECK (l[0] < l[1] && l[1] < l[2]); CHECK (l[2] > 4 * l[0]);
    r.s.arm[0].velocity = 0; l = levels (r, 0, 2, [] (int i) { return i == 0 ? 0.1f : 1.0f; }); NEAR (l[0], l[1], 1.0e-4);
    NEAR (r.e.seen[0].velocity.load(), 1, 0.01);
    r.s.arm[0].level = 0.5f; r.s.arm[0].pan = -1; r.e.reset(); const auto b = r.play (4000, { { 0, 36, 1 } }); CHECK (peak (b, 1000, 3000, 0) > 0.1f); CHECK (peak (b, 1000, 3000, 1) < 0.001f);
}
// Loud and quiet recordings of the same thing come out alike, only when asked, and never clipped.
static void matching()
{
    const auto tone = [] (float v, double hz, double rate = 48000, int channels = 1) { auto s = sound ([=] (int i) { return v * (float) std::sin (6.283185 * hz * i / rate); }, (int) (rate / 4), rate, channels); s->listen(); return s; };
    const auto loudest = [] (Rig& r, int arm, int take) { r.e.reset(); r.e.tap (arm, 1, take); return peak (r.play (9600, {}), 0, 9600); };
    Rig r; r.e.shelf.put (1, takes ({ tone (0.5f, 1000), tone (0.05f, 1000), tone (0.5f, 1000)->with ({ 0, 1, 0, -6.0206f }) }));
    const float a = loudest (r, 1, 0), b = loudest (r, 1, 1); NEAR (a / b, 10, 0.05);
    r.s.master.match = true; const float c = loudest (r, 1, 0), d = loudest (r, 1, 1); NEAR (c / d, 1, 0.02); CHECK (c <= 1.001f); NEAR (loudest (r, 1, 2) / c, 0.5, 0.01);     // its own level still counts
    // layers keep their distance
    r.s.arm[1].pick = Pick::byVelocity; NEAR (loudest (r, 1, 0) / loudest (r, 1, 1), 10, 0.05); r.s.arm[1].pick = Pick::inTurn;
    // the hat's usual is quieter than the kick's; the sample rate and a second channel make no difference
    r.e.shelf.put (0, takes ({ tone (0.1f, 1000) })); r.e.shelf.put (2, takes ({ tone (0.1f, 1000) })); CHECK (loudest (r, 0, 0) > 2 * loudest (r, 2, 0));
    NEAR (10 * std::log10 (tone (0.3f, 1000, 96000)->loud / tone (0.3f, 1000)->loud), 0, 0.1); NEAR (tone (0.3f, 1000, 48000, 2)->loud, tone (0.3f, 1000)->loud, 1.0e-4); NEAR (10 * std::log10 (tone (1, 997)->loud), -3.01 + 0.69, 0.1);       // as BS.1770 has it
    // a click with a lot of silence round it isn't pushed over the top, silence stays silent, and only the part that plays counts
    auto click = sound ([] (int i) { return i < 20 ? 0.9f : 0.0f; }, 9600); click->listen(); r.e.shelf.put (0, takes ({ click, flat (0) })); CHECK (loudest (r, 0, 0) <= 1.001f); CHECK (loudest (r, 0, 1) == 0);
    auto two = sound ([] (int i) { return (i < 24000 ? 0.9f : 0.03f) * (float) std::sin (0.13 * i); }, 48000); two->listen(); const auto tail = two->with ({ 0.5f, 1, 0, 0 }); CHECK (tail->loud < two->loud * 0.01f); CHECK (tail->peak < 0.04f); NEAR (tail->with ({})->loud, two->loud, 1.0e-6);
}
static void choking()
{
    Rig r; r.e.shelf.put (2, takes ({ flat (0.1f, 100) })); r.e.shelf.put (3, takes ({ flat (0.5f, 48000) }));
    r.s.arm[2].choke = r.s.arm[3].choke = 1;
    auto b = r.play (9600, { { 0, 46, 1 }, { 4800, 42, 1 } }); CHECK (peak (b, 4000, 4700) > 0.3f); CHECK (peak (b, 5400, 9600) < 1.0e-4f);
    r.e.reset(); r.s.arm[2].choke = 2; b = r.play (9600, { { 0, 46, 1 }, { 4800, 42, 1 } }); CHECK (peak (b, 5400, 9600) > 0.3f);
    // no click: the open hat goes over a few milliseconds, never in one step
    r.e.reset(); r.s.arm[2].choke = 1; r.s.arm[2].silent = true; b = r.play (9600, { { 0, 46, 1 }, { 4800, 42, 1 } }); float jump = 0; for (int i = 4700; i < 5400; ++i) jump = juce::jmax (jump, std::abs (b.getSample (0, i) - b.getSample (0, i - 1))); CHECK (jump < 0.05f);
}
static void overlap()
{
    Rig r; r.e.shelf.put (0, takes ({ flat (0.1f, 48000) }));
    for (int most : { 1, 2, 4, 8 }) { r.e.reset(); r.s.arm[0].overlap = most; std::vector<Rig::Note> n; for (int i = 0; i < 12; ++i) n.push_back ({ i * 1000, 36, 1 }); r.play (14000, n); NEAR (r.e.voicesSounding(), most, 0); }
    // far more than there are voices for
    r.e.reset(); for (int i = 0; i < kDrums; ++i) { r.e.shelf.put (i, takes ({ flat (0.05f, 480000) })); r.s.arm[(size_t) i].overlap = 8; }
    std::vector<Rig::Note> n; for (int i = 0; i < 2000; ++i) n.push_back ({ i * 24, arms()[(size_t) (i % kDrums)].note, 1 }); const auto b = r.play (48000, n); CHECK (r.e.voicesSounding() <= Engine::kVoices); CHECK (std::isfinite (peak (b, 0, 48000)));
}
static void shaping()
{
    const auto ramp = [] { return takes ({ sound ([] (int i) { return (float) i / 48000; }, 48000) }); };
    Rig r; r.e.shelf.put (0, ramp());
    const auto base = r.play (24000, { { 0, 36, 1 } }); const float scale = base.getSample (0, 12000) / 0.25f;       // whatever the centre of the pan law is
    r.e.reset(); r.s.arm[0].start = 0.5f; auto b = r.play (30000, { { 0, 36, 1 } }); NEAR (b.getSample (0, 4800) / scale, 0.6, 0.002); CHECK (peak (b, 24100, 30000) < 1.0e-4f);
    r.e.reset(); r.s.arm[0].end = 0.75f; b = r.play (24000, { { 0, 36, 1 } }); CHECK (peak (b, 12100, 24000) < 1.0e-4f);
    r.e.reset(); r.s.arm[0].reverse = true; b = r.play (24000, { { 0, 36, 1 } }); NEAR (b.getSample (0, 2400) / scale, 0.70, 0.002); NEAR (b.getSample (0, 9600) / scale, 0.55, 0.002);
    r.e.reset(); r.s.arm[0] = {}; r.s.arm[0].velocity = 0; r.s.arm[0].pitch = 12; b = r.play (30000, { { 0, 36, 1 } }); NEAR (b.getSample (0, 12000) / scale, 0.5, 0.002); CHECK (peak (b, 24100, 30000) < 1.0e-4f);
    r.s.arm[0].pitch = 0; r.e.shelf.put (0, takes ({ flat (0.5f, 96000) })); r.s.arm[0].decay = 0.1f; r.e.reset(); b = r.play (48000, { { 0, 36, 1 } }); CHECK (peak (b, 0, 200) > 0.4f * scale); CHECK (peak (b, 4800, 48000) < 0.002f);
    r.s.arm[0].decay = kWholeSample; r.s.arm[0].attack = 0.1f; r.e.reset(); b = r.play (9600, { { 0, 36, 1 } }); NEAR (b.getSample (0, 2400) / scale, 0.25, 0.01);
    r.s.arm[0].attack = 0; r.e.reset(); r.s.master.snip = 1; b = r.play (48000, { { 0, 36, 1 } }); CHECK (peak (b, 9600, 48000) < 0.002f);
}
static void rates()
{
    // A 1 kHz tone stays 1 kHz whatever the sample and the session run at.
    for (double file : { 22050.0, 44100.0, 96000.0 }) for (double session : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Rig r (session); r.e.shelf.put (0, takes ({ sound ([file] (int i) { return 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000 * i / file); }, (int) file, file) }));
        const int n = (int) (session * 0.5); const auto b = r.play (n, { { 0, 36, 1 } }); int up = 0; for (int i = 1; i < n; ++i) up += b.getSample (0, i - 1) < 0 && b.getSample (0, i) >= 0;
        NEAR (up, 500, 2);
    }
}
static void holding()
{
    Rig r; r.e.shelf.put (0, takes ({ flat (0.5f, 9600) })); r.s.arm[0].play = Play::whileHeld;
    auto b = r.play (9600, { { 0, 36, 1 }, { 2400, 36, 0 } }); CHECK (peak (b, 1000, 2400) > 0.3f); CHECK (peak (b, 2700, 9600) < 1.0e-4f);
    r.e.reset(); r.s.arm[0].play = Play::oneShot; b = r.play (9600, { { 0, 36, 1 }, { 100, 36, 0 } }); CHECK (peak (b, 5000, 9000) > 0.3f);
    r.e.reset(); r.s.arm[0].play = Play::loop; b = r.play (96000, { { 0, 36, 1 }, { 72000, 36, 0 } }); CHECK (peak (b, 60000, 71000) > 0.3f); CHECK (peak (b, 73000, 96000) < 1.0e-4f);
    r.e.reset(); r.e.tap (0, 1); r.play (48000, {}); NEAR (r.e.voicesSounding(), 0, 0);        // a click has no key to let go of
}
static void routing()
{
    Rig r; for (int i = 0; i < kDrums; ++i) r.e.shelf.put (i, takes ({ flat (0.2f) }));
    std::array<bool, kDrums> own {}; own[1] = true; r.s.arm[1].ownOut = true;
    auto b = r.play (512, { { 0, 38, 1 } }, 128, own); CHECK (peak (b, 0, 512, 0) < 1.0e-5f); CHECK (peak (b, 0, 512, 4) > 0.05f);
    r.e.reset(); b = r.play (512, { { 0, 38, 1 } }); CHECK (peak (b, 0, 512, 0) > 0.05f);      // the host hasn't switched that output on: don't lose the sound
    r.e.reset(); r.s.arm[1].silent = true; const auto hits = r.e.seen[1].hits.load(); b = r.play (512, { { 0, 38, 1 } }); CHECK (peak (b, 0, 512, 0) < 1.0e-5f); NEAR (r.e.seen[1].hits.load(), hits + 1, 0);
}
static void knobs()
{
    Rig r; r.play (64, {}); for (auto& c : r.e.cc) CHECK (c.load() < 0);
    juce::MidiBuffer m; for (int k = 0; k < kMacros; ++k) m.addEvent (juce::MidiMessage::controllerEvent (1, kFirstCc + k, 127), 0);
    float l[64] {}, q[64] {}; r.e.process (m, l, q, {}, 64, r.s); for (auto& c : r.e.cc) NEAR (c.load(), 1, 0.001);
}
// The mixer: sends, the shared effects, and an output stage for each arm.
static void mixing()
{
    const auto click = [] { return takes ({ sound ([] (int i) { return i < 48 ? 0.5f : 0.0f; }, 96) }); };
    const auto differ = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int ch = 0) { float w = 0; for (int i = 0; i < a.getNumSamples(); ++i) w = juce::jmax (w, std::abs (a.getSample (ch, i) - b.getSample (ch, i))); return w; };
    std::array<bool, kDrums> own; own.fill (true);
    {   // nobody sending: the effects might as well not be there
        Rig a, b; for (auto* r : { &a, &b }) r->e.shelf.put (0, click()); b.s.master.echoRepeats = 1; b.s.master.caveSize = 1; b.s.master.smashGrit = 1; b.s.master.echoLevel = 4;
        NEAR (differ (a.play (24000, { { 0, 36, 1 } }), b.play (24000, { { 0, 36, 1 } })), 0, 0);
    }
    {   // the echo comes back on time, and quieter every time
        Rig r; r.e.shelf.put (0, click()); r.s.arm[0].echo = 1; r.s.master.echoSecs = 0.25f; r.s.master.echoRepeats = 0.5f;
        const auto b = r.play (48000, { { 0, 36, 1 } }); const float one = peak (b, 11990, 12200), two = peak (b, 23990, 24300), three = peak (b, 35990, 36400);
        CHECK (peak (b, 200, 11990) < 1.0e-4f); NEAR (one, 0.5, 0.02); CHECK (two < one * 0.6f && two > 0.05f); CHECK (three < two * 0.7f && three > 0.01f);
    }
    {   // sends come after the fader and the mute, and go to the main mix even from an arm with its own output
        const auto wet = [&] (std::function<void (ArmSettings&)> f) { Rig r; r.e.shelf.put (0, click()); r.s.master.echoSecs = 0.25f; r.s.arm[0].echo = 1; f (r.s.arm[0]); return peak (r.play (14000, { { 0, 36, 1 } }, 256, own), 11000, 14000); };
        const float full = wet ([] (auto&) {}); NEAR (wet ([] (auto& a) { a.level = 0.5f; }), full * 0.5f, 0.01); NEAR (wet ([] (auto& a) { a.silent = true; }), 0, 1.0e-6); NEAR (wet ([] (auto& a) { a.ownOut = true; }), full, 1.0e-4); NEAR (wet ([] (auto& a) { a.echo = 0.25f; }), full * 0.25f, 0.01);
    }
    {   // the cave rings on after the sound, bigger for longer, and does stop
        const auto tail = [&] (float size, int from) { Rig r; r.e.shelf.put (0, click()); r.s.arm[0].cave = 1; r.s.master.caveSize = size; return peak (r.play (48000 * 12, { { 0, 36, 1 } }), from, 48000 * 12); };
        CHECK (tail (0.6f, 12000) > 1.0e-4f); CHECK (tail (1, 72000) > 2 * tail (0, 72000)); CHECK (tail (0.3f, 48000 * 11) < 1.0e-4f);
    }
    {   // smash brings soft hits up towards loud ones
        const auto ratio = [&] (float send) { Rig r; r.e.shelf.put (0, takes ({ sound ([] (int i) { return 0.5f * std::sin ((float) i * 0.05f); }, 9600) })); r.s.arm[0].velocity = 1; r.s.arm[0].smash = send; const auto b = r.play (48000, { { 0, 36, 1 }, { 24000, 36, 0.3f } }); return peak (b, 24000, 48000) / peak (b, 0, 24000); };
        CHECK (ratio (1) > 1.5f * ratio (0));
    }
    // an arm's own output stage changes that arm and nobody else, and doesn't go on hissing
    for (int mode = 1; mode < loopsab::kNumOutputStages; ++mode)
    {
        Rig a, b; for (auto* r : { &a, &b }) for (int i : { 0, 1 }) { r->e.shelf.put (i, takes ({ sound ([] (int k) { return 0.5f * std::sin ((float) k * 0.09f); }, 24000) })); r->s.arm[(size_t) i].ownOut = true; }
        b.s.arm[0].through = mode; const auto x = a.play (96000, { { 0, 36, 1 }, { 0, 38, 1 } }, 256, own), y = b.play (96000, { { 0, 36, 1 }, { 0, 38, 1 } }, 256, own);
        CHECK (differ (x, y, 2) > 0.01f); NEAR (differ (x, y, 4), 0, 0); CHECK (peak (y, 60000, 96000, 2) < 1.0e-6f);
    }
    {   // the master's, by amount
        const auto with = [&] (int mode, float amount) { Rig r; r.e.shelf.put (0, takes ({ sound ([] (int k) { return 0.5f * std::sin ((float) k * 0.09f); }, 24000) })); r.s.master.through = mode; r.s.master.amount = amount; return r.play (24000, { { 0, 36, 1 } }); };
        const auto dry = with (0, 1); NEAR (differ (dry, with (loopsab::kOutPhone, 0)), 0, 1.0e-6); CHECK (differ (dry, with (loopsab::kOutPhone, 1)) > 1.5f * differ (dry, with (loopsab::kOutPhone, 0.4f)));
    }
}
static void punishment()
{
    // Everything turned to anything, by somebody who doesn't care.
    juce::Random d (81); Rig r (44100); const double rates_[] { 44100, 96000, 48000 };
    float worst = 0; bool sane = true;
    for (int go = 0; go < 260; ++go)
    {
        if (go % 87 == 86) { r.e.prepare (rates_[go / 87]); }
        for (auto& a : r.s.arm)
        {
            a.pitch = d.nextFloat() * 48 - 24; a.start = d.nextFloat(); a.end = d.nextFloat(); a.attack = d.nextBool() ? 0 : d.nextFloat() * 0.5f; a.decay = 0.008f + d.nextFloat() * 10; a.tone = d.nextFloat() * 2 - 1; a.peak = d.nextFloat(); a.drive = d.nextFloat(); a.crush = d.nextFloat();
            a.wander = d.nextFloat() * 12; a.stumble = d.nextFloat(); a.choke = d.nextInt (5); a.overlap = 1 << d.nextInt (4); a.play = (Play) d.nextInt (3); a.pick = (Pick) d.nextInt (3); a.reverse = d.nextBool(); a.pan = d.nextFloat() * 2 - 1;
            a.echo = d.nextFloat(); a.cave = d.nextFloat(); a.smash = d.nextFloat(); a.through = d.nextInt (loopsab::kNumOutputStages); a.level = d.nextFloat() * 4;
        }
        { auto& m = r.s.master; m.amount = d.nextFloat(); m.echoSecs = d.nextFloat() * 4; m.echoRepeats = d.nextFloat(); m.echoLevel = d.nextFloat() * 4; m.caveSize = d.nextFloat(); m.caveTone = d.nextFloat(); m.caveLevel = d.nextFloat() * 4; m.smashPump = d.nextFloat(); m.smashGrit = d.nextFloat(); m.smashLevel = d.nextFloat() * 4; }
        auto& m = r.s.master; m.punch = d.nextFloat(); m.squeeze = d.nextFloat(); m.ink = d.nextFloat(); m.dive = d.nextFloat(); m.pitch = d.nextFloat() * 48 - 24; m.snip = d.nextFloat(); m.slop = d.nextFloat(); m.limit = true; m.through = d.nextInt (loopsab::kNumOutputStages);
        if (go % 3 == 0) { const int n = d.nextInt (4) == 0 ? d.nextInt (20) : 1 + d.nextInt (20000); r.e.shelf.put (d.nextInt (kDrums), d.nextInt (6) == 0 ? Takes::Ptr() : takes ({ sound ([&] (int) { return d.nextFloat() * 2 - 1; }, n, 8000 + d.nextInt (90000), 1 + d.nextInt (2)), sound ([] (int) { return 1.0f; }, 300) })); }
        std::vector<Rig::Note> n; for (int i = 0; i < 12; ++i) n.push_back ({ d.nextInt (3000), 34 + d.nextInt (20), d.nextInt (3) == 0 ? 0 : d.nextFloat() });
        const auto b = r.play (3000, n, 1 + d.nextInt (700)); for (int c = 0; c < 2; ++c) for (int i = 0; i < 3000; ++i) { const float x = b.getSample (c, i); if (! std::isfinite (x)) sane = false; worst = juce::jmax (worst, std::abs (x)); }
        r.e.shelf.tidy();
    }
    CHECK (sane); CHECK (worst <= 1.5f); CHECK (worst > 0.1f); std::cout << "        loudest " << worst << "\n";
}
static void manners()
{
   #if JUCE_MAC
    audioThread = pthread_self(); malloc_logger = counted;
    watching = true; { std::vector<int>* volatile v = new std::vector<int> (100); delete v; } watching = false; CHECK (allocations.load() > 0); allocations = 0;      // it does notice
   #endif
    // Sounds changing hands while it plays: nothing allocated or freed here, and nothing kept for ever either.
    Rig r; r.s.master.dive = 0.4f; r.s.master.squeeze = 0.5f; r.s.master.ink = 0.3f; r.s.master.through = 1; for (auto& a : r.s.arm) { a.echo = a.cave = a.smash = 0.4f; a.through = 1 + (int) (&a - r.s.arm.data()); } std::atomic<bool> stop { false };
    std::thread window ([&] { juce::Random d (4); while (! stop) { r.e.shelf.put (d.nextInt (kDrums), takes ({ flat (0.2f, 2000 + d.nextInt (9000)) })); r.e.shelf.tidy(); r.e.tap (d.nextInt (kDrums), 0.7f); std::this_thread::sleep_for (std::chrono::microseconds (300)); } });
    int bad = 0;
    juce::MidiBuffer m; m.ensureSize (4096); std::vector<float> l (256), q (256);
    for (int i = 0; i < 6000; ++i) { m.clear(); if (i % 4 == 0) m.addEvent (juce::MidiMessage::noteOn (1, arms()[(size_t) (i / 4 % kDrums)].note, 0.8f), 5); watching = true; r.e.process (m, l.data(), q.data(), {}, 256, r.s); watching = false; bad += ! std::isfinite (l[100]); if (i % 16 == 0) std::this_thread::sleep_for (std::chrono::microseconds (100)); }
    stop = true; window.join();
   #if JUCE_MAC
    malloc_logger = nullptr;
   #endif
    NEAR (allocations.load(), 0, 0); NEAR (bad, 0, 0);
    r.e.reset(); r.play (256, {}); r.e.shelf.tidy(); CHECK (r.e.shelf.waiting() <= kDrums);      // only what is in use now
}
static void speed()
{
    Rig r; for (int i = 0; i < kDrums; ++i) { r.e.shelf.put (i, takes ({ sound ([] (int k) { return std::sin ((float) k * 0.1f); }, 48000, 44100, 2) })); auto& a = r.s.arm[(size_t) i]; a.overlap = 8; a.drive = a.crush = 0.5f; a.tone = -0.5f; a.echo = a.cave = a.smash = 0.3f; a.through = 1 + i; }
    r.s.master = { 0.5f, 0.5f, 0.5f, 0.5f, 0, 0, 0.3f, 1, 1, 0, true };
    std::vector<Rig::Note> n; for (int i = 0; i < 160; ++i) for (int k = 0; k < 2; ++k) n.push_back ({ i * 3000, arms()[(size_t) ((i + k * 3) % kDrums)].note, 0.9f });
    const auto t = std::chrono::steady_clock::now(); r.play (480000, n, 128); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count();
    std::cout << "        10 s of 32nd-note pairs with everything on takes " << s * 1000 << " ms: " << s * 10 << "% of one core\n"; CHECK (s < 5);
}
int main (int argc, char** argv)
{
    runAll ({ { "timing", timing }, { "notes", notes }, { "variations", variations }, { "dynamics", dynamics }, { "matching", matching }, { "choking", choking }, { "overlap", overlap }, { "shaping", shaping }, { "rates", rates }, { "holding", holding }, { "routing", routing },
              { "knobs", knobs }, { "mixing", mixing }, { "punishment", punishment }, { "manners", manners }, { "speed", speed } }, argc > 1 ? argv[1] : "");
    return failures != 0;
}
