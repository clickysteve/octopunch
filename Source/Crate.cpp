#include "Crate.h"
#include "Sample.h"

namespace octo
{
static Kind read (const juce::String& text)
{
    // "OpenHat_12-dry" is "open hat dry"
    juce::String s; juce::juce_wchar before = 0;
    for (auto c : text)
    {
        if (juce::CharacterFunctions::isUpperCase (c) && juce::CharacterFunctions::isLowerCase (before)) s += ' ';
        s += juce::CharacterFunctions::isLetter (c) ? juce::String::charToString (c).toLowerCase() : juce::String (" ");
        before = c;
    }
    const auto words = juce::StringArray::fromTokens (s, " ", "");
    const auto any = [&] (std::initializer_list<const char*> list) { for (auto* w : list) if (words.contains (w)) return true; return false; };
    const auto has = [&] (std::initializer_list<const char*> list) { for (auto* w : list) if (s.contains (w)) return true; return false; };

    if (any ({ "loop", "loops", "bar", "bars", "break", "breaks", "breakbeat", "groove", "song" }) || has ({ "drumloop" })) return kLoop;
    const bool hat = any ({ "hh", "hat", "hats", "hihat", "hihats" }) || has ({ "hihat" });
    if (any ({ "oh", "ohh", "hho" }) || (hat && any ({ "open", "op" })) || has ({ "openhat", "openhh", "hatopen", "openhihat" })) return kOpen;
    if (any ({ "ride", "rides", "rd" })) return kRide;
    if (any ({ "crash", "crashes", "cy", "cym", "cymbal", "cymbals", "splash", "china" })) return kCrash;
    if (hat || any ({ "ch", "chh", "hhc", "closed", "shaker", "shakers", "shk" }) || has ({ "closedhat", "closedhh" })) return kHat;
    if (any ({ "bd", "kik", "kck", "kd" }) || has ({ "kick", "bassdrum", "bass drum" })) return kKick;
    if (any ({ "clap", "claps", "cp", "clp", "snap", "snaps", "rim", "rims", "rimshot", "rs", "clave", "claves", "clav" }) || has ({ "handclap" })) return kClap;
    if (any ({ "sn", "sd", "snr" }) || has ({ "snare" })) return kSnare;
    if (any ({ "tom", "toms", "lt", "mt", "ht", "conga", "congas", "bongo", "bongos", "tabla", "tablas", "timbale", "djembe", "udu" }) || has ({ "floortom" })) return kTom;
    if (any ({ "fx", "sfx", "cowbell", "cb", "perc", "percs", "percussion", "zap", "laser", "noise", "noises", "glitch", "vox", "vocal", "stab", "impact",
               "effect", "effects", "bell", "bells", "scratch", "foley", "misc" })) return kFx;
    return kOther;
}

const char* kindName (Kind k) { static constexpr const char* n[] { "Kick", "Snare", "Hat", "Open hat", "Tom", "FX", "Clap", "Ride", "Crash", "Loop", "" }; return n[(size_t) juce::jlimit (0, (int) kOther, (int) k)]; }
Kind kindNamed (const juce::String& s) { return read (s.contains (".") ? s.upToLastOccurrenceOf (".", false, false) : s); }

Kind kindOf (const juce::File& f, const juce::File& root)
{
    auto k = read (f.getFileNameWithoutExtension());
    auto dir = f.getParentDirectory();
    for (int up = 0; up < 3 && k == kOther && (root == juce::File() || dir.isAChildOf (root) || dir == root); ++up, dir = dir.getParentDirectory()) k = read (dir.getFileName());
    return k;
}

Kind kindFor (int drum)
{
    static constexpr std::array<Kind, kDrums> wants { kKick, kSnare, kHat, kOpen, kTom, kTom, kFx, kClap, kRide, kCrash };
    return wants[(size_t) drum];
}
bool suits (Kind k, int arm) { return kindFor (arm) == k; }

std::array<juce::Array<juce::File>, kDrums> dealOut (const juce::Array<juce::File>& files)
{
    std::array<juce::Array<juce::File>, kDrums> out; juce::Array<juce::File> left, still;
    const auto root = files.isEmpty() ? juce::File() : files[0].getParentDirectory();
    for (const auto& f : files)
    {
        const auto k = kindOf (f, root); bool done = false;
        for (int i = 0; i < kDrums && ! done; ++i) if (out[(size_t) i].isEmpty() && suits (k, i)) { out[(size_t) i].add (f); done = true; }
        if (! done) left.add (f);
    }
    for (const auto& f : left)
    {
        bool done = false;
        for (auto& o : out) if (o.isEmpty()) { o.add (f); done = true; break; }
        if (! done) still.add (f);
    }
    for (const auto& f : still)
    {
        const auto k = kindOf (f, root);
        for (int i = 0; i < kDrums; ++i) if (suits (k, i) && out[(size_t) i].size() < kMaxTakes) { out[(size_t) i].add (f); break; }
    }
    return out;
}

void Crate::open (const juce::File& f)
{
    stopThread (4000);
    { const juce::ScopedLock sl (lock); root = f; for (auto& p : piles) p.clear(); }
    busy = f.isDirectory();
    if (busy) startThread (juce::Thread::Priority::low);
    else triggerAsyncUpdate();
}

void Crate::run()
{
    std::array<juce::Array<juce::File>, kKinds> found; int count = 0;
    for (const auto& e : juce::RangedDirectoryIterator (root, true, "*", juce::File::findFiles | juce::File::ignoreHiddenFiles, juce::File::FollowSymlinks::noCycles))
    {
        if (threadShouldExit() || count >= 50000) break;
        const auto f = e.getFile();
        if (! Sample::looksReadable (f) || e.getFileSize() > (12 << 20) || e.getFileSize() < 64) continue;       // nothing the size of a song
        found[(size_t) kindOf (f, root)].add (f); ++count;
    }
    if (threadShouldExit()) return;
    { const juce::ScopedLock sl (lock); piles = std::move (found); }
    busy = false;
    triggerAsyncUpdate();
}

juce::Array<std::pair<juce::File, Kind>> Crate::everything() const
{
    juce::Array<std::pair<juce::File, Kind>> out;
    { const juce::ScopedLock sl (lock); for (int k = 0; k < kKinds; ++k) for (const auto& f : piles[(size_t) k]) out.add ({ f, (Kind) k }); }
    std::sort (out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.first.getFileName().compareNatural (b.first.getFileName()) < 0; });
    return out;
}

juce::File Crate::pick (int arm, juce::Random& r) const
{
    const juce::ScopedLock sl (lock);
    for (int k = 0; k < kKinds; ++k) if (suits ((Kind) k, arm) && ! piles[(size_t) k].isEmpty()) return piles[(size_t) k][r.nextInt (piles[(size_t) k].size())];
    if (arm == kRideDrum || arm == kCrashDrum) for (auto k : { kCrash, kRide, kOpen }) if (! piles[(size_t) k].isEmpty()) return piles[(size_t) k][r.nextInt (piles[(size_t) k].size())];       // some sort of cymbal
    // Nothing by that name. Unlabelled sounds next, then anything short, then loops: a slice of a break is still a drum.
    if (! piles[kOther].isEmpty()) return piles[kOther][r.nextInt (piles[kOther].size())];
    int n = 0; for (int k = 0; k < kLoop; ++k) n += piles[(size_t) k].size();
    if (n > 0) { int i = r.nextInt (n); for (int k = 0; k < kLoop; ++k) { if (i < piles[(size_t) k].size()) return piles[(size_t) k][i]; i -= piles[(size_t) k].size(); } }
    return piles[kLoop].isEmpty() ? juce::File() : piles[kLoop][r.nextInt (piles[kLoop].size())];
}
} // namespace octo
