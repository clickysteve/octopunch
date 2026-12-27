#include "FactoryKits.h"
#include "OutputStage.h"

namespace octo
{
namespace
{
using Wave = std::vector<float>;
constexpr double kRate = 44100;
constexpr float kTau = 6.2831853f;

struct Hiss { juce::uint32 r; explicit Hiss (int seed) : r ((juce::uint32) seed * 2654435761u + 1) {} float operator()() { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (float) (r & 0xffffff) / 8388608.0f - 1; } };
struct Low { float y = 0; float operator() (float x, float hz) { y += (1 - std::exp (-kTau * hz / (float) kRate)) * (x - y); return y; } };

template <typename F> Wave make (float seconds, F&& f)
{
    Wave w ((size_t) (seconds * kRate));
    for (size_t i = 0; i < w.size(); ++i) w[i] = f ((float) (i / kRate));
    float most = 1e-6f; for (float x : w) most = juce::jmax (most, std::abs (x));
    const size_t tail = juce::jmin (w.size(), (size_t) 200);
    for (float& x : w) x *= 0.92f / most;
    for (size_t i = 0; i < tail; ++i) w[w.size() - 1 - i] *= (float) i / (float) tail;
    return w;
}
float fall (float t, float d) { return std::exp (-t / d); }

Wave kick (float from, float to, float sweep, float decay, float click, float drive)
{
    float ph = 0; Hiss h (3);
    return make (juce::jmin (2.2f, decay * 5), [=] (float t) mutable { ph += kTau * (to + (from - to) * fall (t, sweep)) / (float) kRate; return std::tanh (drive * (std::sin (ph) * fall (t, decay) + click * h() * fall (t, 0.0018f))); });
}
Wave snare (float tone, float toneDecay, float rattle, float body, float bright, float drive, int seed)
{
    float a = 0, b = 0; Hiss h (seed); Low lo, hi;
    return make (rattle * 6, [=] (float t) mutable
    {
        const float bend = 1 + 0.7f * fall (t, 0.008f);
        a += kTau * tone * bend / (float) kRate; b += kTau * tone * 1.83f * bend / (float) kRate;
        const float n = lo (h(), 11000), n2 = n - hi (n, bright);
        return std::tanh (drive * (body * (std::sin (a) + 0.5f * std::sin (b)) * fall (t, toneDecay) + n2 * (0.75f * fall (t, rattle) + 0.6f * fall (t, 0.006f))));
    });
}
Wave hat (float base, float decay, float air, int seed)
{
    std::array<float, 6> ph {}; Hiss h (seed); Low l1, l2; const float drift = 1 + 0.02f * h();
    return make (juce::jmin (2.0f, decay * 6), [=] (float t) mutable
    {
        static constexpr float ratio[] { 2, 3, 4.16f, 5.43f, 6.79f, 8.21f };
        float x = 0;
        for (size_t i = 0; i < 6; ++i) { ph[i] += base * ratio[i] * drift / (float) kRate; ph[i] -= std::floor (ph[i]); x += ph[i] < 0.5f ? 0.17f : -0.17f; }
        x += air * h(); x -= l1 (x, 6500); x -= l2 (x, 7500);
        return x * (0.8f * fall (t, decay) + 0.4f * fall (t, 0.004f)) * juce::jmin (1.0f, t * 4000);
    });
}
// A ride is mostly ping and a crash mostly wash.
Wave cymbal (float base, float decay, float wash, float ping, int seed)
{
    std::array<float, 8> ph {}; Hiss h (seed); Low l1, l2, l3; float bell = 0;
    return make (juce::jmin (3.0f, decay * 4), [=] (float t) mutable
    {
        static constexpr float ratio[] { 2, 2.73f, 3.41f, 4.16f, 5.43f, 6.27f, 7.63f, 9.11f };
        float x = 0; for (size_t i = 0; i < 8; ++i) { ph[i] += base * ratio[i] / (float) kRate; ph[i] -= std::floor (ph[i]); x += ph[i] < 0.5f ? 0.12f : -0.12f; }
        const float n = l3 (h(), 5000 + 9000 * fall (t, decay * 0.5f)); x = x * (0.35f + ping * 0.4f) + n * wash; x -= l1 (x, 2600); x -= l2 (x, 3400);
        bell += kTau * base * 7.1f / (float) kRate;
        return (x * (fall (t, decay) + 0.7f * fall (t, 0.02f)) + ping * 0.22f * (std::sin (bell) + 0.6f * std::sin (bell * 1.507f)) * fall (t, decay * 0.45f)) * juce::jmin (1.0f, t * 2500);
    });
}
Wave tom (float to, float bend, float decay, float skin)
{
    float ph = 0; Hiss h (11); Low l;
    return make (decay * 5, [=] (float t) mutable { ph += kTau * to * (1 + bend * fall (t, 0.045f)) / (float) kRate; return std::tanh (1.3f * (std::sin (ph) * fall (t, decay) + 0.18f * std::sin (ph * 1.59f) * fall (t, decay * 0.4f) + skin * l (h(), 2500) * fall (t, 0.02f))); });
}
Wave clap (float decay, float bright, int seed)
{
    Hiss h (seed); Low l, m;
    return make (decay * 6, [=] (float t) mutable
    {
        float e = 0; for (float at : { 0.0f, 0.011f, 0.021f }) if (t >= at) e = fall (t - at, 0.0045f);
        if (t >= 0.031f) e = juce::jmax (e * 0.5f, fall (t - 0.031f, decay));
        const float n = l (h(), bright * 2.4f); return e * (n - m (n, bright * 0.6f));
    });
}
Wave zap (float from, float to, float sweep, float decay, float fm, float ratio)
{
    float a = 0, b = 0;
    return make (decay * 5, [=] (float t) mutable { const float f = to + (from - to) * fall (t, sweep); b += kTau * f * ratio / (float) kRate; a += kTau * f / (float) kRate; return std::sin (a + fm * std::sin (b) * fall (t, decay * 0.7f)) * fall (t, decay); });
}
Wave bubbles (int count, float lowest, float decay, int seed)
{
    Hiss h (seed); struct B { float at, hz, ph; }; std::vector<B> list;
    for (int i = 0; i < count; ++i) list.push_back ({ (float) i * 0.045f * (1 + 0.6f * h()), lowest * std::pow (2.0f, 0.8f + 0.8f * h()), 0 });
    return make ((float) count * 0.06f + decay * 5, [=] (float t) mutable
    { float x = 0; for (auto& b : list) if (t >= b.at) { const float u = t - b.at; b.ph += kTau * b.hz * (1 + u * 9) / (float) kRate; x += std::sin (b.ph) * fall (u, decay) * juce::jmin (1.0f, u * 900); } return x; });
}

Sample::Ptr wrap (const juce::String& name, const Wave& w)
{
    juce::MemoryBlock bytes;
    {
        juce::AudioBuffer<float> b (1, (int) w.size()); b.copyFrom (0, 0, w.data(), (int) w.size());
        std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::MemoryOutputStream> (bytes, false);
        juce::WavAudioFormat wav;
        if (auto writer = wav.createWriterFor (out, juce::AudioFormatWriterOptions().withSampleRate (kRate).withNumChannels (1).withBitsPerSample (16))) writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    juce::String why; auto s = Sample::fromBytes (std::move (bytes), name + ".wav", {}, why); jassert (s != nullptr); return s;
}

using Sounds = std::array<std::vector<std::pair<const char*, Wave>>, kDrums>;
Sounds sounds (int kit)
{
    switch (kit)
    {
        case 1: return { { { { "Basement Kick", kick (260, 52, 0.022f, 0.17f, 0.5f, 2.6f) } },                                   // jungle: short, bright, pitched up, slightly broken
                           { { "Basement Snare A", snare (232, 0.055f, 0.085f, 0.75f, 1500, 2.2f, 5) }, { "Basement Snare B", snare (240, 0.045f, 0.075f, 0.65f, 1900, 2.2f, 17) }, { "Basement Ghost", snare (205, 0.03f, 0.04f, 0.5f, 2400, 1.2f, 29) } },
                           { { "Basement Hat A", hat (330, 0.028f, 0.5f, 7) }, { "Basement Hat B", hat (318, 0.022f, 0.6f, 8) } },
                           { { "Basement Open Hat", hat (322, 0.15f, 0.45f, 9) } },
                           { { "Basement Conga", tom (178, 0.35f, 0.12f, 0.6f) } }, { { "Basement Bongo", tom (322, 0.25f, 0.08f, 0.5f) } },
                           { { "Basement Siren", zap (1700, 480, 0.16f, 0.24f, 1.4f, 0.5f) } }, { { "Basement Clap", clap (0.055f, 1700, 21) } },
                           { { "Basement Ride", cymbal (270, 0.34f, 0.25f, 0.9f, 71) } }, { { "Basement Crash", cymbal (318, 0.50f, 1.3f, 0.1f, 72) } } } };
        case 2: return { { { { "Coral Heart", kick (120, 47, 0.05f, 0.30f, 0.08f, 1.2f) } },                                     // psychedelic percussion
                           { { "Coral Slap A", tom (268, 1.3f, 0.075f, 1.2f) }, { "Coral Slap B", tom (301, 1.1f, 0.06f, 1.4f) } },
                           { { "Coral Seed A", hat (470, 0.014f, 1.2f, 31) }, { "Coral Seed B", hat (500, 0.02f, 1.4f, 32) }, { "Coral Seed C", hat (455, 0.011f, 1.0f, 33) } },
                           { { "Coral Gong", zap (612, 604, 1.0f, 0.5f, 2.4f, 1.414f) } },
                           { { "Coral Tabla Ge", tom (92, -0.35f, 0.30f, 0.25f) } }, { { "Coral Tabla Na", tom (386, 0.05f, 0.17f, 0.4f) } },
                           { { "Coral Bubbles A", bubbles (7, 380, 0.04f, 41) }, { "Coral Bubbles B", bubbles (5, 560, 0.035f, 43) }, { "Coral Bubbles C", bubbles (9, 300, 0.03f, 47) } },
                           { { "Coral Click", zap (2300, 1500, 0.01f, 0.03f, 1.1f, 2.7f) } },
                           { { "Coral Finger Cymbal", zap (1890, 1886, 1.0f, 0.42f, 0.7f, 2.756f) } }, { { "Coral Surf", cymbal (205, 0.75f, 1.6f, 0.0f, 74) } } } };
        case 3: return { { { { "Tin Bath", kick (190, 61, 0.018f, 0.21f, 0.9f, 1.8f) } },                                        // everything is a can
                           { { "Tin Tray A", zap (430, 405, 0.05f, 0.085f, 5.5f, 1.71f) }, { "Tin Tray B", zap (447, 418, 0.05f, 0.075f, 6.0f, 1.63f) } },
                           { { "Tin Lid A", hat (612, 0.02f, 0.1f, 51) }, { "Tin Lid B", hat (655, 0.024f, 0.1f, 52) } }, { { "Tin Lid Rolling", hat (540, 0.19f, 0.05f, 53) } },
                           { { "Tin Bucket", zap (152, 118, 0.05f, 0.21f, 1.9f, 2.41f) } }, { { "Tin Mug", zap (418, 366, 0.04f, 0.13f, 1.6f, 2.76f) } },
                           { { "Tin Saw", zap (260, 1150, 0.32f, 0.38f, 1.1f, 3.01f) } }, { { "Tin Spoons", clap (0.022f, 3600, 57) } },
                           { { "Tin Hubcap", cymbal (415, 0.28f, 0.1f, 1.4f, 75) } }, { { "Tin Dustbin Lid", cymbal (163, 0.42f, 0.8f, 0.5f, 76) } } } };
        case 4: return { { { { "Abyss Kick", kick (175, 43, 0.03f, 0.55f, 0.18f, 1.5f) } },                                      // long, deep and polite
                           { { "Abyss Snare", snare (182, 0.09f, 0.12f, 0.8f, 1100, 1.2f, 61) } }, { { "Abyss Hat", hat (263, 0.03f, 0.05f, 63) } }, { { "Abyss Open Hat", hat (263, 0.17f, 0.05f, 63) } },
                           { { "Abyss Tom Low", tom (76, 0.5f, 0.34f, 0.1f) } }, { { "Abyss Tom High", tom (128, 0.5f, 0.26f, 0.1f) } },
                           { { "Abyss Cowbell", zap (560, 545, 0.02f, 0.16f, 2.1f, 1.505f) } }, { { "Abyss Clap", clap (0.12f, 1100, 67) } },
                           { { "Abyss Ride", cymbal (232, 0.62f, 0.3f, 0.7f, 77) } }, { { "Abyss Crash", cymbal (226, 0.80f, 1.2f, 0.1f, 78) } } } };
        default: return { { { { "Rubber Kick", kick (230, 49, 0.026f, 0.24f, 0.35f, 1.7f) } },
                            { { "Rubber Snare A", snare (196, 0.075f, 0.10f, 0.8f, 1300, 1.7f, 1) }, { "Rubber Snare B", snare (199, 0.07f, 0.095f, 0.75f, 1450, 1.7f, 2) } },
                            { { "Rubber Hat A", hat (296, 0.032f, 0.35f, 1) }, { "Rubber Hat B", hat (290, 0.028f, 0.4f, 2) }, { "Rubber Hat C", hat (302, 0.036f, 0.3f, 4) } },
                            { { "Rubber Open Hat", hat (296, 0.16f, 0.3f, 1) } },
                            { { "Rubber Tom Low", tom (98, 0.7f, 0.19f, 0.35f) } }, { { "Rubber Tom High", tom (157, 0.7f, 0.15f, 0.35f) } },
                            { { "Rubber Duck", zap (980, 420, 0.05f, 0.11f, 1.9f, 1.0f) } }, { { "Rubber Gloves", clap (0.085f, 1300, 13) } },
                            { { "Rubber Ride", cymbal (252, 0.42f, 0.35f, 0.8f, 79) } }, { { "Rubber Crash", cymbal (281, 0.60f, 1.3f, 0.15f, 80) } } } };
    }
}
} // namespace

const juce::StringArray& factoryKitNames()
{
    static const juce::StringArray n { "Rubber Gloves", "Basement Reef", "Coral Hallucination", "Tin Can Alley", "Polite Abyss" };
    return n;
}

Kit factoryKit (int index)
{
    index = juce::jlimit (0, factoryKitNames().size() - 1, index);
    static juce::CriticalSection lock; static std::map<int, std::array<Takes::Ptr, kDrums>> made;      // shared by every instance
    Kit k; k.name = factoryKitNames()[index]; k.ours = true;
    {
        const juce::ScopedLock sl (lock);
        if (made.count (index) == 0)
        {
            const auto all = sounds (index);
            for (size_t i = 0; i < kDrums; ++i) { made[index][i] = new Takes; for (const auto& [name, w] : all[i]) made[index][i]->list.add (wrap (name, w)); }
        }
        for (size_t i = 0; i < kDrums; ++i) k.slots[i].takes = made[index][i];
    }
    const auto set = [&k] (int arm, const char* id, double v) { k.slots[(size_t) arm].values[id] = v; };
    set (2, "choke", 1); set (3, "choke", 1); set (2, "level", -6); set (3, "level", -8); set (1, "level", -2); set (6, "level", -7); set (7, "level", -5);
    set (8, "level", -9); set (9, "level", -7); set (8, "pan", 28); set (9, "pan", -24);
    set (4, "pan", -30); set (5, "pan", 30); set (2, "pan", -12); set (3, "pan", 15); set (4, "level", -4); set (5, "level", -4);
    switch (index)
    {
        case 1: set (0, "drive", 18); set (1, "drive", 22); set (1, "crush", 24); set (2, "crush", 18); set (0, "crush", 14); set (1, "wander", 0.4); set (2, "wander", 0.5); set (6, "echo", 50); set (1, "smash", 35); k.values["echoRepeats"] = 55; k.values["squeeze"] = 30; k.values["punch"] = 25; break;
        case 2: for (int i : { 1, 4, 5, 6, 7 }) set (i, "wander", 1.5); set (2, "pick", 1); set (6, "pick", 1); set (6, "pan", 40); set (7, "pan", -45); set (6, "echo", 45); set (3, "cave", 40); set (7, "cave", 30); k.values["dive"] = 14; break;
        case 3: for (int i : { 1, 2, 7 }) set (i, "wander", 0.8); set (1, "level", -5); set (3, "level", -10); set (6, "through", loopsab::kOutPhone); k.values["ink"] = 16; break;
        case 4: set (2, "level", -9); set (3, "level", -11); set (1, "cave", 45); set (7, "cave", 55); set (6, "cave", 40); k.values["caveSize"] = 85; break;
        default: k.values["punch"] = 15; k.values["squeeze"] = 12; break;
    }
    return k;
}
} // namespace octo
