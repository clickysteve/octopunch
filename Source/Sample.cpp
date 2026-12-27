#include "Sample.h"

namespace octo
{
static juce::AudioFormatManager& formats()
{
    static juce::AudioFormatManager m;
    static const bool once = [] { m.registerBasicFormats(); return true; }();
    juce::ignoreUnused (once);
    return m;
}

juce::String Sample::wildcard() { return formats().getWildcardForAllFormats(); }
bool Sample::looksReadable (const juce::File& f) { return formats().findFormatForFileExtension (f.getFileExtension()) != nullptr; }

double Sample::secondsOf (const juce::File& f) { const std::unique_ptr<juce::AudioFormatReader> r (formats().createReaderFor (f)); return r != nullptr && r->sampleRate > 0 ? (double) r->lengthInSamples / r->sampleRate : 0; }

juce::String Sample::extension() const
{
    const auto* d = static_cast<const char*> (file().getData());
    const auto is = [&] (const char* word, size_t at) { return file().getSize() >= at + 4 && std::memcmp (d + at, word, 4) == 0; };
    if (is ("RIFF", 0)) return "wav";
    if (is ("FORM", 0)) return "aif";
    if (is ("fLaC", 0)) return "flac";
    if (is ("OggS", 0)) return "ogg";
    if (is ("ftyp", 4)) return "m4a";
    const auto e = name.fromLastOccurrenceOf (".", false, false).toLowerCase();
    return e.isNotEmpty() && e.length() <= 4 && e.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789") ? e : juce::String ("wav");
}

Sample::Ptr Sample::fromFile (const juce::File& f, juce::String& why)
{
    if (! f.existsAsFile())           { why = f.getFileName() + " isn't there any more."; return nullptr; }
    if (f.getSize() > kMostBytes)     { why = f.getFileName() + " is too big for a drum (64 MB at most)."; return nullptr; }
    juce::MemoryBlock b;
    if (! f.loadFileAsData (b))       { why = "Couldn't read " + f.getFileName() + "."; return nullptr; }
    return fromBytes (std::move (b), f.getFileName(), f.getFullPathName(), why);
}

Sample::Ptr Sample::fromBytes (juce::MemoryBlock&& b, const juce::String& name, const juce::String& path, juce::String& why)
{
    std::unique_ptr<juce::AudioFormatReader> r (formats().createReaderFor (std::make_unique<juce::MemoryInputStream> (b, false)));
    if (r == nullptr || r->numChannels == 0 || r->sampleRate < 1000 || r->lengthInSamples < 1) { why = name + " isn't a sound I can read."; return nullptr; }
    if ((double) r->lengthInSamples / r->sampleRate > kMostSeconds) { why = name + " is too long for a drum (10 minutes at most)."; return nullptr; }

    Ptr s = new Sample;
    s->name = name; s->path = path; s->rate = r->sampleRate;
    s->audio.setSize ((int) juce::jmin (2u, r->numChannels), (int) r->lengthInSamples);
    if (! r->read (&s->audio, 0, s->length(), 0, true, true)) { why = "Couldn't read " + name + "."; return nullptr; }
    r.reset();
    for (int c = 0; c < s->audio.getNumChannels(); ++c)       // a damaged float file can hold anything
    {
        auto* d = s->audio.getWritePointer (c);
        for (int i = 0; i < s->length(); ++i) if (! std::isfinite (d[i])) d[i] = 0;
    }
    s->sha = juce::SHA256 (b.getData(), b.getSize()).toHexString();
    s->bytes = std::move (b);

    constexpr int columns = 600;
    s->shape.reserve (columns);
    for (int i = 0; i < columns; ++i)
    {
        const int a = (int) ((juce::int64) s->length() * i / columns), z = juce::jmax (a + 1, (int) ((juce::int64) s->length() * (i + 1) / columns));
        auto m = s->audio.findMinMax (0, a, juce::jmin (z, s->length()) - a);
        if (s->audio.getNumChannels() > 1) m = m.getUnionWith (s->audio.findMinMax (1, a, juce::jmin (z, s->length()) - a));
        s->shape.push_back (m);
    }
    s->listen();
    return s;
}

Trim Trim::sane() const
{
    const auto fix = [] (float x, float lo, float hi, float otherwise) { return std::isfinite (x) ? juce::jlimit (lo, hi, x) : otherwise; };
    Trim t { fix (start, 0, 1 - kLeast, 0), fix (end, kLeast, 1, 1), fix (pitch, -kPitch, kPitch, 0), fix (level, -kLevel, kLevel, 0) };
    t.end = juce::jmax (t.end, t.start + kLeast);
    return t;
}

Sample::Ptr Sample::with (const Trim& t)
{
    Ptr s = new Sample;
    s->name = name; s->path = path; s->sha = sha; s->rate = rate; s->shape = shape; s->heard = heard; s->trim = t.sane();
    s->whole = whole != nullptr ? whole : Ptr (this);
    if (length() > 0) s->audio.setDataToReferTo (const_cast<float* const*> (audio.getArrayOfReadPointers()), audio.getNumChannels(), length());      // nobody ever writes to it
    s->measure();
    return s;
}

Sample::Ptr Sample::cut (int from, int to, const juce::String& called) const
{
    from = juce::jlimit (0, juce::jmax (0, length() - 1), from); to = juce::jlimit (from, length(), to); const int n = to - from, channels = audio.getNumChannels(); if (n < 1) return nullptr;
    juce::AudioBuffer<float> b (channels, n); for (int c = 0; c < channels; ++c) b.copyFrom (c, 0, audio, c, from, n);
    // Too short to hear, and long enough not to click.
    if (from > 0) b.applyGainRamp (0, juce::jmin (n, (int) (rate * 0.0004)), 0, 1);
    if (to < length()) { const int out = juce::jmin (n, (int) (rate * 0.002)); b.applyGainRamp (n - out, out, 1, 0); }
    juce::MemoryBlock file_;
    {
        std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::MemoryOutputStream> (file_, false); const bool over = b.getMagnitude (0, n) > 1;      // a float file may go past full scale
        const auto w = juce::WavAudioFormat().createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (rate).withNumChannels (channels).withBitsPerSample (over ? 32 : 24));
        if (w == nullptr || ! w->writeFromAudioSampleBuffer (b, 0, n)) return nullptr;
    }
    juce::String why; return fromBytes (std::move (file_), called, path, why);
}

// The two filters of ITU-R BS.1770, which stand in for an ear: a lift at the top, and less of the very bottom.
void Sample::listen()
{
    if (length() == 0) return;
    struct Biquad { double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0; double operator() (double x) { const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
    const double pi = juce::MathConstants<double>::pi, k1 = std::tan (pi * juce::jmin (0.45, 1681.97 / rate)), vh = std::pow (10.0, 3.99984 / 20), vb = std::pow (vh, 0.49967), n1 = 1 + k1 / 0.70718 + k1 * k1;
    const double k2 = std::tan (pi * 38.1355 / rate), n2 = 1 + k2 / 0.50033 + k2 * k2;
    const Biquad shelf { (vh + vb * k1 / 0.70718 + k1 * k1) / n1, 2 * (k1 * k1 - vh) / n1, (vh - vb * k1 / 0.70718 + k1 * k1) / n1, 2 * (k1 * k1 - 1) / n1, (1 - k1 / 0.70718 + k1 * k1) / n1 };
    const Biquad rumble { 1, -2, 1, 2 * (k2 * k2 - 1) / n2, (1 - k2 / 0.50033 + k2 * k2) / n2 };

    auto h = std::make_shared<Heard>(); h->block = juce::jmax (1, juce::roundToInt (rate * 0.005));
    const size_t blocks = (size_t) ((length() + h->block - 1) / h->block); h->power.assign (blocks, 0.0f); h->peak.assign (blocks, 0.0f);
    for (int c = 0; c < audio.getNumChannels(); ++c)
    {
        auto one = shelf, two = rumble; const auto* d = audio.getReadPointer (c);
        for (size_t b = 0; b < blocks; ++b)
        {
            const int from = (int) b * h->block, to = juce::jmin (length(), from + h->block); double sum = 0;
            for (int i = from; i < to; ++i) { const double y = two (one (d[i])); sum += y * y; h->peak[b] = juce::jmax (h->peak[b], std::abs (d[i])); }
            h->power[b] += (float) (sum / h->block / audio.getNumChannels());
        }
    }
    heard = h; measure();
}

// The loudest 60 ms of what is played. A sound shorter than that is as quiet as its silence makes it, as it is to an ear.
void Sample::measure()
{
    loud = peak = 0;
    if (heard == nullptr || heard->power.empty()) return;
    constexpr int window = 12; const int n = (int) heard->power.size();
    const int from = juce::jlimit (0, n - 1, (int) (trim.start * (float) length()) / heard->block), to = juce::jlimit (from + 1, n, (int) std::ceil (trim.end * (float) length() / (float) heard->block));
    double sum = 0;
    for (int i = from; i < to; ++i)
    {
        sum += heard->power[(size_t) i]; if (i - window >= from) sum -= heard->power[(size_t) (i - window)];
        loud = juce::jmax (loud, (float) (sum / window)); peak = juce::jmax (peak, heard->peak[(size_t) i]);
    }
}

void Shelf::put (int arm, Takes::Ptr t)
{
    { const juce::ScopedLock sl (keeping); if (t != nullptr) kept.addIfNotAlreadyThere (t); }
    Takes::Ptr old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        old = now[(size_t) arm];
        now[(size_t) arm] = t;
        changed = true;
    }
    tidy();
}
Takes::Ptr Shelf::get (int arm) const { const juce::SpinLock::ScopedLockType sl (lock); return now[(size_t) arm]; }

void Shelf::tidy()
{
    // One reference is this list's own. Nobody can pick it up again from here: only what is in `now` is handed out.
    const juce::ScopedLock sl (keeping);
    for (int i = kept.size(); --i >= 0;)
        if (kept.getObjectPointerUnchecked (i)->getReferenceCount() == 1) kept.remove (i);
}

bool Shelf::collect (std::array<Takes::Ptr, kDrums>& mine) noexcept
{
    if (! changed.load (std::memory_order_acquire)) return false;
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked()) return false;      // next block will do
    mine = now;                             // counts only: `kept` holds one of each, so nothing is deleted here
    changed = false;
    return true;
}

void Audition::play (Sample::Ptr s)
{
    tidy();
    if (s != nullptr) { if (s->missing()) return; kept.addIfNotAlreadyThere (s); }
    const juce::SpinLock::ScopedLockType sl (lock);
    std::swap (next, s); changed = true;        // what was waiting is let go of here, and not by the audio thread
}
void Audition::tidy() { for (int i = kept.size(); --i >= 0;) if (kept.getObjectPointerUnchecked (i)->getReferenceCount() == 1) kept.remove (i); }

void Audition::render (float* left, float* right, int n, double rate) noexcept
{
    if (changed.load (std::memory_order_acquire))
        if (const juce::SpinLock::ScopedTryLockType sl (lock); sl.isLocked()) { after = next; next = nullptr; changed = false; if (now == nullptr) { now = after; after = nullptr; pos = first(); fade = 1; } else fade = juce::jmin (fade, 0.999f); }
    const float down = (float) (1.0 / (0.004 * rate));
    for (int i = 0; i < n && now != nullptr; ++i)
    {
        const auto& s = *now; const int at = (int) pos, last = juce::jmin (s.length() - 1, (int) std::ceil (s.trim.end * (float) s.length()));
        if (fade < 1) fade -= down;                 // on its way out, because something else was picked
        if (at >= last || fade <= 0) { now = after; after = nullptr; pos = first(); fade = 1; if (now == nullptr) break; --i; continue; }
        const float f = (float) (pos - at), g = 0.8f * fade * juce::jmin (1.0f, (float) (last - at) / (0.002f * (float) s.rate));       // no click where a trimmed one ends
        const auto read = [&] (int c) { const auto* d = s.audio.getReadPointer (c); return d[at] + f * (d[at + 1] - d[at]); };
        left[i] += g * read (0); right[i] += g * read (s.audio.getNumChannels() - 1);
        pos += s.rate / rate;
    }
    if (now != nullptr) this->at.store (pos / now->length(), std::memory_order_relaxed);
    on.store (now != nullptr, std::memory_order_relaxed);
}
} // namespace octo
