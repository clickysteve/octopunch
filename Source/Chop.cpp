#include "Chop.h"
#include <complex>

namespace octo::chop
{
using Bins = std::vector<std::complex<float>>;
static void fft (Bins& x)
{
    const size_t n = x.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (x[i], x[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const auto step = std::polar (1.0, -juce::MathConstants<double>::twoPi / (double) len); std::vector<std::complex<float>> turn (len / 2); std::complex<double> w = 1;
        for (auto& t : turn) { t = std::complex<float> (w); w *= step; }
        for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto a = x[i + k], b = x[i + k + len / 2] * turn[k]; x[i + k] = a + b; x[i + k + len / 2] = a - b; }
    }
}
// About 23 ms, whatever the sample rate.
static size_t windowFor (double rate) { size_t n = 256; while ((double) n < rate * 0.017) n <<= 1; return n; }

// How much there is in each bin around `middle`, both channels together.
static void look (const Sample& s, int middle, size_t size, Bins& x, std::vector<float>& power)
{
    power.assign (size / 2, 0.0f);
    for (int c = 0; c < s.audio.getNumChannels(); ++c)
    {
        const auto* d = s.audio.getReadPointer (c); x.assign (size, {});
        for (size_t i = 0; i < size; ++i) if (const int at = middle - (int) size / 2 + (int) i; at >= 0 && at < s.length()) x[i] = d[at] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size));
        fft (x); for (size_t i = 0; i < size / 2; ++i) power[i] += std::norm (x[i]) / (float) (size * size) * 16;
    }
}

std::vector<Hit> listen (const Sample& s)
{
    if (s.length() < 64) return {};
    // How much louder each part of the spectrum has just become, added up. Loud and quiet hits both show, because it's in proportion.
    const size_t size = windowFor (s.rate); const int hop = juce::jmax (1, juce::roundToInt (s.rate * 0.005)), frames = s.length() / hop + 1;
    constexpr size_t bands = 28; std::array<size_t, bands + 1> edge {}; const double top = juce::jmin (16000.0, s.rate * 0.48);
    for (size_t b = 0; b <= bands; ++b) edge[b] = juce::jlimit ((size_t) 1, size / 2, (size_t) std::lround (45 * std::pow (top / 45, (double) b / bands) * (double) size / s.rate));
    for (size_t b = 1; b <= bands; ++b) edge[b] = juce::jmin (size / 2, juce::jmax (edge[b], edge[b - 1] + 1));

    const float whole = juce::jmax (1.0e-9f, s.audio.getMagnitude (0, s.length())), quiet = whole * whole * 1.0e-5f;
    Bins x; std::vector<float> power, rise ((size_t) frames, 0.0f); std::array<std::array<float, bands>, 3> was; for (auto& w : was) w.fill (std::log (quiet));
    for (int f = 0; f < frames; ++f)
    {
        look (s, f * hop, size, x, power); std::array<float, bands> now;
        for (size_t b = 0; b < bands; ++b)
        {
            float e = quiet; for (size_t i = edge[b]; i < edge[b + 1]; ++i) e += power[i];
            now[b] = std::log (e); rise[(size_t) f] += juce::jmax (0.0f, now[b] - juce::jmax (was[1][b], was[2][b])) / bands;
        }
        was[2] = was[1]; was[1] = was[0]; was[0] = now;
    }
    const float most = juce::jmax (0.35f, *std::max_element (rise.begin(), rise.end()));       // something with no hits in it hasn't got a small one either

    std::vector<Hit> out; const int apart = 10;          // frames: 50 ms
    for (int f = 0; f < frames; ++f)
    {
        const float r = rise[(size_t) f]; if (r < most * 0.06f) continue;
        bool peak = true; for (int k = -6; k <= 6 && peak; ++k) if (f + k >= 0 && f + k < frames && k != 0) peak = k < 0 ? rise[(size_t) (f + k)] < r : rise[(size_t) (f + k)] <= r;
        if (! peak) continue;
        float around = 0; int n = 0; for (int k = -20; k <= 20; ++k) if (f + k >= 0 && f + k < frames) { around += rise[(size_t) (f + k)]; ++n; }
        const float above = (r - 1.2f * around / (float) n) / most; if (above <= 0.02f) continue;

        // Now to the exact spot: the last quiet millisecond before it gets loud.
        const int ms = juce::jmax (1, (int) (s.rate * 0.001)), from = juce::jmax (0, f * hop - 22 * ms), blocks = 40; std::array<float, 40> e {};
        for (int b = 0; b < blocks; ++b) for (int c = 0; c < s.audio.getNumChannels(); ++c)
        {
            const auto* d = s.audio.getReadPointer (c); float last = from + b * ms > 0 && from + b * ms - 1 < s.length() ? d[from + b * ms - 1] : 0;
            for (int i = from + b * ms; i < juce::jmin (s.length(), from + (b + 1) * ms); ++i) { const float q = d[i] - 0.9f * last; e[(size_t) b] += q * q; last = d[i]; }      // leaning to the top, where the start of a hit is
        }
        int best = 0; float jump = 0;
        for (int b = 0; b < blocks; ++b) { const float before = (b > 0 ? e[(size_t) b - 1] : 0) + (b > 1 ? e[(size_t) b - 2] : 0), j = e[(size_t) b] + (b + 1 < blocks ? e[(size_t) b + 1] : 0) - before; if (j > jump) { jump = j; best = b; } }
        const int at = juce::jmax (0, from + best * ms - ms);      // and where the sound simply stops isn't a hit
        const float strength = juce::jlimit (0.0f, 1.0f, above);
        if (! out.empty() && at - out.back().at < apart * hop) { if (strength > out.back().strength) out.back() = { at, strength }; }
        else if (at < s.length() - 30 * ms) out.push_back ({ at, strength });
    }
    // Loops are often trimmed so close that they start in the middle of a hit. Nothing that can be heard is left out.
    if (const int first = out.empty() ? s.length() : out.front().at; first > 0 && s.audio.getMagnitude (0, juce::jmin (first, (int) s.rate)) > whole * 0.02f)
    {
        if (! out.empty() && first < (int) (s.rate * 0.06)) out.front() = { 0, 1 }; else out.insert (out.begin(), { 0, 1 });
    }
    return out;
}

std::vector<int> pick (const std::vector<Hit>& hits, float eagerness)
{
    auto in = hits; const float least = 0.60f * std::pow (1 - juce::jlimit (0.0f, 1.0f, eagerness), 2.0f);
    in.erase (std::remove_if (in.begin(), in.end(), [least] (const Hit& h) { return h.strength < least; }), in.end());
    if ((int) in.size() > kMost) { std::stable_sort (in.begin(), in.end(), [] (const Hit& a, const Hit& b) { return a.strength > b.strength; }); in.resize ((size_t) kMost); }
    std::vector<int> out; for (const auto& h : in) out.push_back (h.at);
    std::sort (out.begin(), out.end()); return out;
}
std::vector<int> even (int length, int pieces)
{
    std::vector<int> out; pieces = juce::jlimit (1, kMost, pieces);
    for (int i = 0; i < pieces; ++i) if (const int at = (int) ((juce::int64) length * i / pieces); out.empty() || at > out.back()) out.push_back (at);
    return out;
}

static float loudest (const Sample& s, int from, int to)
{
    const int w = juce::jmax (1, (int) (s.rate * 0.01)); float most = 0;
    for (int a = from; a < to; a += w) { float e = 0; const int n = juce::jmin (w, to - a); for (int c = 0; c < s.audio.getNumChannels(); ++c) { const float r = s.audio.getRMSLevel (c, a, n); e += r * r * (float) n / (float) w; } most = juce::jmax (most, e / (float) s.audio.getNumChannels()); }
    return most;
}

// What a hit adds to whatever was still ringing, in dB, in six parts of the spectrum.
using Colours = std::array<float, 6>;
static Colours added (const Sample& s, int from, int to, Bins& x, std::vector<float>& power, bool& open)
{
    const size_t size = windowFor (s.rate); const int half = (int) size / 2; const double bin = s.rate / (double) size;
    const auto bands = [&] (int middle)
    {
        static constexpr double edges[] { 25, 120, 250, 700, 2500, 6000, 16000 }; Colours e; look (s, middle, size, x, power);
        for (size_t b = 0; b < e.size(); ++b) { e[b] = 1.0e-12f; for (size_t i = (size_t) std::ceil (edges[b] / bin); i < power.size() && (double) i * bin < edges[b + 1]; ++i) e[b] += power[i]; }
        return e;
    };
    Colours before = bands (from - half - half / 8), most {}; float top = 0;
    for (int k = 0; k < 3; ++k) { if (k > 0 && from + half * k >= to) break; const auto e = bands (from + half * (k + 1)); for (size_t b = 0; b < e.size(); ++b) most[b] = juce::jmax (most[b], e[b]); top = juce::jmax (top, e[5]); }
    const int later = from + (int) (0.14 * s.rate); open = later + half / 2 < to && bands (later)[5] > 0.12f * top;
    if (from <= half / 8) before.fill (0);
    for (size_t b = 0; b < most.size(); ++b) most[b] = 10 * std::log10 (juce::jmax (most[b] - before[b], most[b] * 0.003f));
    return most;
}

std::vector<Slice> slices (const Sample& s, const std::vector<int>& cuts)
{
    std::vector<Slice> out; std::vector<Colours> adds; std::vector<bool> opens; Bins x; std::vector<float> power; Colours top; top.fill (-200); float most = 0;
    for (size_t i = 0; i < cuts.size(); ++i)
    {
        const int a = juce::jlimit (0, s.length(), cuts[i]), b = i + 1 < cuts.size() ? juce::jlimit (a, s.length(), cuts[i + 1]) : s.length(); if (b <= a) continue;
        bool open = false; adds.push_back (added (s, a, b, x, power, open)); opens.push_back (open); for (size_t k = 0; k < top.size(); ++k) top[k] = juce::jmax (top[k], adds.back()[k]);
        out.push_back ({ a, b, kSpareSlice, loudest (s, a, b) }); most = juce::jmax (most, out.back().loud);
    }
    for (size_t i = 0; i < out.size(); ++i)
    {
        if (out[i].loud <= most * 1.0e-5f) { out[i].drum = kLeaveOut; continue; }        // nothing there: 50 dB down
        // Against the loudest of its kind in this very loop, because every record is a different shade of dull. What a loop
        // hasn't got at all shows in the plain numbers instead.
        const auto& a = adds[i]; const auto rel = [&] (size_t k) { return a[k] - top[k]; };
        const float low = juce::jmax (rel (0), rel (1)), crack = (rel (3) + rel (4)) / 2, air = rel (5), body = juce::jmax (a[0], a[1]);
        const int hat = opens[i] ? 3 : 2;
        if (a[5] - juce::jmax (a[2], a[3]) > 8 && a[5] > body) out[i].drum = hat;
        else if (body - juce::jmax (a[3], a[4]) > 12 && low > -20 && (low > crack + 3 || a[0] > a[1])) out[i].drum = 0;
        else if (crack > -9 && ! (low > -3 && crack < -6.5f)) out[i].drum = air - juce::jmax (low, crack) > 7 ? hat : 1;
        else if (low > -14 && low > crack + 3 && air - low < 8) out[i].drum = 0;
        else if (low > juce::jmax (crack, air) + 2) out[i].drum = 0;
        else out[i].drum = air > crack + 4 ? hat : 1;
    }
    return out;
}

int bars (const Sample& s)
{
    const double secs = s.seconds(); if (secs <= 0) return 1;
    // "110 bpm", "BPM 110" or "110bpm"
    auto words = juce::StringArray::fromTokens (s.name.toLowerCase().replaceCharacters ("_-()[].,", "        ").replace ("bpm", " bpm "), " ", ""); words.removeEmptyStrings(); double said = 0;
    for (int i = 0; i < words.size() && said == 0; ++i) if (words[i] == "bpm") for (int j : { i - 1, i + 1 }) if (j >= 0 && j < words.size() && words[j].containsOnly ("0123456789")) if (const int v = words[j].getIntValue(); v >= 40 && v <= 250 && said == 0) said = v;
    if (said > 0) return juce::jlimit (1, 64, juce::roundToInt (secs * said / 240));
    int best = 1; double miss = 1.0e9;
    for (int b : { 1, 2, 4, 8, 16, 32, 64 }) if (const double m = std::abs (std::log2 (bpm (s, b) / 110)); m < miss) { miss = m; best = b; }
    return best;
}

Deal deal (const std::vector<Slice>& in)
{
    Deal out; out.velocity.assign (in.size(), 0.0f);
    for (int i = 0; i < (int) in.size(); ++i) { const int d = in[(size_t) i].drum; if (d >= 0 && d < kDrums) out.drums[(size_t) d].push_back (i); else if (d == kSpareSlice) out.spare.push_back (i); }
    for (auto& d : out.drums)
    {
        std::stable_sort (d.begin(), d.end(), [&] (int a, int b) { return in[(size_t) a].loud < in[(size_t) b].loud; });
        const auto full = d;
        if ((int) d.size() > kMaxTakes)      // the softest, the hardest and a spread of those between
        {
            std::vector<int> keep; const size_t n = full.size();
            for (size_t k = 0; k < (size_t) kMaxTakes; ++k) keep.push_back (full[k * (n - 1) / (kMaxTakes - 1)]);
            for (int i : full) if (std::find (keep.begin(), keep.end(), i) == keep.end()) out.spare.push_back (i);
            d = keep;
        }
        // The middle of each one's share of the velocities. One that had to go is played by whichever is nearest.
        const auto share = [&] (size_t k) { return ((float) k + 0.5f) / (float) d.size(); };
        for (int i : full)
        {
            size_t best = 0; for (size_t k = 0; k < d.size(); ++k) { if (d[k] == i) { best = k; break; } if (std::abs (in[(size_t) d[k]].loud - in[(size_t) i].loud) < std::abs (in[(size_t) d[best]].loud - in[(size_t) i].loud)) best = k; }
            out.velocity[(size_t) i] = share (best);
        }
    }
    std::sort (out.spare.begin(), out.spare.end());
    return out;
}

juce::MidiFile rhythm (const Sample& s, const std::vector<Slice>& in, const Deal& d, int bars, const std::array<int, kDrums>& notes)
{
    constexpr int beat = 960; const double length = bars * 4.0 * beat, tick = length / juce::jmax (1, s.length());
    juce::MidiMessageSequence t; const double tempo = bpm (s, bars);
    t.addEvent (juce::MidiMessage::textMetaEvent (3, s.name.upToLastOccurrenceOf (".", false, false).substring (0, 60)), 0);
    t.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0); t.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / tempo)), 0);
    for (size_t i = 0; i < in.size() && i < d.velocity.size(); ++i)
    {
        const int drum = in[i].drum; if (d.velocity[i] <= 0 || ! juce::isPositiveAndBelow (drum, kDrums) || notes[(size_t) drum] < 0) continue;
        const double a = std::round (in[i].from * tick), b = juce::jmax (a + 1, juce::jmin (length, std::round (in[i].to * tick)) - 1); const auto v = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (d.velocity[i] * 127));
        t.addEvent (juce::MidiMessage::noteOn (10, notes[(size_t) drum], v), a); t.addEvent (juce::MidiMessage::noteOff (10, notes[(size_t) drum]), b);
    }
    t.addEvent (juce::MidiMessage::endOfTrack(), length); t.updateMatchedPairs();
    juce::MidiFile f; f.setTicksPerQuarterNote (beat); f.addTrack (t); return f;
}
} // namespace octo::chop
