// Everything that happens on the audio thread. Nothing in here allocates, locks or waits.
#pragma once
#include "Sample.h"
#include "OutputStage.h"

namespace octo
{
enum class Play { oneShot, whileHeld, loop };
enum class Pick { inTurn, random, byVelocity };
constexpr float kWholeSample = 10.0f;      // a decay this long means: don't

struct ArmSettings
{
    float level = 1, pan = 0, pitch = 0, start = 0, end = 1;      // gain, -1..1, semitones, 0..1, 0..1
    float attack = 0, decay = kWholeSample;                       // seconds
    float tone = 0, peak = 0, drive = 0, crush = 0;               // tone: -1 low pass .. 1 high pass
    float velocity = 0.8f, wander = 0, stumble = 0;               // how much velocity matters; random semitones; random start, 0..1
    float echo = 0, cave = 0, smash = 0;                          // how much goes to each of the shared effects, after the fader
    int through = 0;                                              // its own OutputStage mode
    int note = 36, also = kNoNote, choke = 0, overlap = 4;        // choke 0 = none; overlap = how many of its own hits can ring at once
    Play play = Play::oneShot; Pick pick = Pick::inTurn;
    bool reverse = false, silent = false, ownOut = false;         // silent: muted, or somebody else is soloed
};

// The eight macros, 0..1 except where noted.
struct MasterSettings
{
    float punch = 0, squeeze = 0, ink = 0, dive = 0, pitch = 0 /*semitones*/, snip = 0, slop = 0, level = 1 /*gain*/;
    int through = 0, channel = 0;       // OutputStage mode; MIDI channel, 0 = any
    bool limit = true, match = false;   // match: bring every sound to its arm's usual loudness
    float amount = 0.8f;                // how much of the output stage
    float echoSecs = 0.375f, echoRepeats = 0.4f, echoLevel = 1, caveSize = 0.6f, caveTone = 0.5f, caveLevel = 1, smashPump = 0.4f, smashGrit = 0.3f, smashLevel = 1;     // levels are gains
};
enum Effect { kEcho, kCave, kSmash, kEffects };
constexpr int kMacros = 8, kFirstCc = 20;

struct Settings { std::array<ArmSettings, kDrums> arm; MasterSettings master; };

class Engine
{
public:
    static constexpr int kVoices = 88, kChunk = 64;

    Engine();
    void prepare (double sampleRate);
    void reset();
    // Adds nothing to what is there already: writes the main pair, and each pair in `own` that isn't null.
    void process (const juce::MidiBuffer&, float* left, float* right, const std::array<std::array<float*, 2>, kDrums>& own, int n, const Settings&);

    void tap (int arm, float velocity, int take = -1, int key = kNoNote);     // from the window or a pad: hit this one now. With a key, it is held until release
    void release (int key);
    static constexpr int kPadKey = 1000;        // keys above the MIDI notes, so a pad and a note never let go of each other
    void hush() { quietPlease = true; audition.play (nullptr); }         // everybody stop
    Shelf shelf; Audition audition;

    // For the window to look at.
    struct Seen
    {
        std::atomic<juce::uint32> hits { 0 };
        std::atomic<float> velocity { 0 }, loud { 0 }, head { -1 };    // head: where in the sample it is, 0..1, or -1
        std::atomic<int> take { 0 };
    };
    std::array<Seen, kDrums> seen;
    std::atomic<float> loudL { 0 }, loudR { 0 }, squeezedDb { 0 };
    std::array<std::atomic<float>, kEffects> effectLoud;               // what each effect is giving back
    std::atomic<int> lastNote { kNoNote }, strayNote { kNoNote };      // the last note at all, and the last one no drum wanted
    std::array<std::atomic<float>, kMacros> cc;                        // the last value from MIDI, 0..1, or -1

    int voicesSounding() const { int c = 0; for (auto& v : voices) c += v.on; return c; }

private:
    struct Voice
    {
        bool on = false, dying = false, reverse = false, held = false;
        int arm = 0, take = 0, note = 0;
        Takes::Ptr hold; const Sample* sample = nullptr;
        double pos = 0, first = 0, len = 0;     // pos runs 0..len whichever way it is playing
        float gain = 1, semis = 0, env = 1, punch = 1, fade = 1;
        juce::int64 age = 0; juce::uint32 order = 0;
    };
    struct Svf
    {
        float a = 0, b = 0;
        void reset() { a = b = 0; }
        // g and k are worked out once a chunk
        void step (float x, float g, float k, float& low, float& high)
        {
            const float h = (x - (g + k) * a - b) / (1 + g * (g + k)), v = g * h, band = v + a;
            a = band + v;
            const float w = g * band; low = w + b; b = low + w; high = h;
        }
    };
    struct Bus
    {
        std::array<std::array<float, kChunk>, 2> x {};
        std::array<Svf, 2> filter; std::array<float, 2> held {}; float holdCount = 0;
        float gl = 0, gr = 0; bool busy = false, was = false;
        std::array<float, kEffects> send {}; loopsab::CrossfadingOutputStage through; float gate = 0;
    };
    struct Tap { int arm; float velocity; int take, key; };       // arm -1: let go of the key

    float matched (int arm, const Sample&) const;
    void hit (int arm, float velocity, int note, int take = -1);
    bool has (int drum) const { const auto& t = takes[(size_t) drum]; return t != nullptr && ! t->list.isEmpty(); }
    void noteOn (int note, float velocity); void noteOff (int note);
    void render (int from, int to);
    void renderVoice (Voice&, int from, int to);
    void dirty (Bus&, const ArmSettings&, int n);
    void colour (Bus&, int mode, int n);
    void effects (float* l, float* r, int n);
    void master (float* l, float* r, int n);
    void kill (Voice& v) { v.dying = true; }
    void stop (Voice& v) { v.on = false; v.hold = nullptr; v.sample = nullptr; }
    float random() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (rng & 0xffffff) / (float) 0x1000000; }
    float either() { return random() * 2 - 1; }

    double sr = 44100;
    Settings s;
    std::array<Voice, kVoices> voices;
    std::array<Bus, kDrums> buses;
    std::array<Takes::Ptr, kDrums> takes;
    std::array<int, kDrums> turn {};
    juce::uint32 rng = 0x0c70b055, order = 0;

    std::array<Tap, 64> taps; juce::AbstractFifo tapQueue { 64 }; juce::SpinLock tapping;     // the window and a Launchpad's own thread both tap
    void queue (const Tap&); std::atomic<bool> quietPlease { false };

    // the shared effects
    using Pair = std::array<std::array<float, kChunk>, 2>;
    std::array<Pair, kEffects> sent {}; std::array<int, kEffects> quiet {}; std::array<float, kEffects> giveBack {};
    std::vector<float> tape; int tapeAt = 0; double tapeBack = 0; std::array<float, 2> tapeTop {}, tapeRumble {};
    juce::Reverb hall; float smashEnv = 0;

    // master
    std::array<Svf, 2> deep, deeper; std::array<float, 2> inkLow {}, inkHeld {}; float inkCount = 0;
    std::vector<float> water; int waterAt = 0; double swell = 0;
    float diveNow = 0, inkNow = 0, squeezeNow = 0, env = 0, outGain = 1;
    juce::Reverb cave; bool caveWet = false;
    loopsab::CrossfadingOutputStage through;
};
} // namespace octo
