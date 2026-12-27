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

juce::String Sample::extension() const
{
    const auto* d = static_cast<const char*> (bytes.getData());
    const auto is = [&] (const char* word, size_t at) { return bytes.getSize() >= at + 4 && std::memcmp (d + at, word, 4) == 0; };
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
    return s;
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

bool Shelf::collect (std::array<Takes::Ptr, kArms>& mine) noexcept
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
        if (const juce::SpinLock::ScopedTryLockType sl (lock); sl.isLocked()) { after = next; next = nullptr; changed = false; if (now == nullptr) { now = after; after = nullptr; pos = 0; fade = 1; } else fade = juce::jmin (fade, 0.999f); }
    const float down = (float) (1.0 / (0.004 * rate));
    for (int i = 0; i < n && now != nullptr; ++i)
    {
        const auto& s = *now; const int at = (int) pos, last = s.length() - 1;
        if (fade < 1) fade -= down;                 // on its way out, because something else was picked
        if (at >= last || fade <= 0) { now = after; after = nullptr; pos = 0; fade = 1; if (now == nullptr) break; --i; continue; }
        const float f = (float) (pos - at), g = 0.8f * fade;
        const auto read = [&] (int c) { const auto* d = s.audio.getReadPointer (c); return d[at] + f * (d[at + 1] - d[at]); };
        left[i] += g * read (0); right[i] += g * read (s.audio.getNumChannels() - 1);
        pos += s.rate / rate;
    }
    on.store (now != nullptr, std::memory_order_relaxed);
}
} // namespace octo
