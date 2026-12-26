#include "KitFile.h"

namespace octo
{
static constexpr const char* kApp = "octo-punch";
using juce::var; using juce::String;

static var object (std::initializer_list<std::pair<const char*, var>> items)
{
    auto* o = new juce::DynamicObject; var v (o);
    for (const auto& [k, x] : items) o->setProperty (k, x);
    return v;
}
static var toVar (const Values& values)
{
    auto* o = new juce::DynamicObject; var v (o);
    for (const auto& [k, x] : values) o->setProperty (k, x);
    return v;
}
static Values toValues (const var& v)
{
    Values out;
    if (const auto* o = v.getDynamicObject())
        for (const auto& p : o->getProperties())
            if (p.value.isDouble() || p.value.isInt() || p.value.isInt64() || p.value.isBool())
                if (const double d = p.value; std::isfinite (d)) out[p.name.toString()] = d;
    return out;
}
static String clean (const var& v, int most) { return v.toString().retainCharacters (v.toString().removeCharacters ("\r\n\t")).substring (0, most).trim(); }

String KitFile::tidyName (const String& s)
{
    String out;
    for (auto c : s) out += (c < 32 || c == 127 || String ("/\\:*?\"<>|").containsChar (c)) ? String (" ") : String::charToString (c);
    while (out.contains ("  ")) out = out.replace ("  ", " ");
    return out.trim().trimCharactersAtStart (".").substring (0, 64).trim();
}

bool KitFile::write (const Kit& kit, bool forProject, juce::MemoryBlock& out, String& why)
{
    juce::Array<var> instruments, list;
    juce::ZipFile::Builder zip;
    std::vector<std::pair<String, Sample::Ptr>> files;
    juce::StringArray seen; juce::int64 total = 0;

    for (int i = 0; i < kArms; ++i)
    {
        const auto& slot = kit.slots[(size_t) i]; const auto& arm = arms()[(size_t) i];
        juce::Array<var> samples;
        const int count = slot.takes != nullptr ? slot.takes->list.size() : 0;
        const int pick = slot.values.count ("pick") ? (int) slot.values.at ("pick") : 0, choke = slot.values.count ("choke") ? (int) slot.values.at ("choke") : 0;
        for (int t = 0; t < count; ++t)
        {
            const Sample::Ptr s = slot.takes->list[t];
            if (s->missing() && ! forProject) { why = s->name + " is missing, so this kit can't be saved whole."; return false; }
            var ref = object ({ { "sample", s->sha }, { "name", s->name } });
            if (pick == 2) ref.getDynamicObject()->setProperty ("velocity", juce::Array<var> { (int) std::ceil (127.0 * t / count), t + 1 == count ? 127 : (int) std::ceil (127.0 * (t + 1) / count) - 1 });
            const bool fits = total + (juce::int64) s->bytes.getSize() <= kMostInProject;
            // Where it was on this disk is nobody else's business: only a project says.
            if (forProject && s->path.isNotEmpty()) ref.getDynamicObject()->setProperty ("ext", object ({ { kApp, object ({ { "path", s->path } }) } }));
            samples.add (ref);
            if (seen.contains (s->sha) || s->missing() || (forProject && ! fits)) continue;
            seen.add (s->sha); total += (juce::int64) s->bytes.getSize();
            const auto ext = s->extension();
            const auto file = "samples/" + String (seen.size()).paddedLeft ('0', 2) + "-" + arm.role + "." + ext;
            files.emplace_back (file, s);
            list.add (object ({ { "id", s->sha }, { "file", file }, { "name", s->name }, { "type", "audio/" + (ext == "aif" ? String ("aiff") : ext) }, { "size", (juce::int64) s->bytes.getSize() },
                                { "format", ext }, { "duration", s->seconds() }, { "sampleRate", s->rate }, { "channels", s->audio.getNumChannels() } }));
        }
        auto ins = object ({ { "role", arm.role }, { "label", arm.name }, { "samples", samples },
                             { "selection", count < 2 ? "fixed" : pick == 1 ? "random" : pick == 2 ? "velocity" : "roundrobin" },
                             { "ext", object ({ { kApp, object ({ { "arm", i }, { "values", toVar (slot.values) } }) } }) } });
        if (choke > 0) ins.getDynamicObject()->setProperty ("choke", object ({ { "group", String (choke) } }));
        instruments.add (ins);
    }

    auto mine = object ({ { "version", 1 }, { "values", toVar (kit.values) } });
    if (forProject) mine.getDynamicObject()->setProperty ("project", kit.project);
    const auto name = tidyName (kit.name);
    const auto manifest = object ({ { "format", "slopfactory-kit" }, { "version", 1 }, { "generator", object ({ { "app", kApp } }) },
                                    { "kit", object ({ { "name", name.isEmpty() ? String ("Untitled") : name }, { "instruments", instruments }, { "ext", object ({ { kApp, mine } }) } }) },
                                    { "samples", list } });
    const juce::Time when (2026, 0, 1, 0, 0);       // always the same, so the same kit is always the same bytes
    const auto json = juce::JSON::toString (manifest, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::singleLine).withMaxDecimalPlaces (9));
    zip.addEntry (new juce::MemoryInputStream (json.toRawUTF8(), json.getNumBytesAsUTF8(), true), 0, "manifest.json", when);
    for (const auto& [file, s] : files) zip.addEntry (new juce::MemoryInputStream (s->bytes, false), 0, file, when);
    out.reset();
    juce::MemoryOutputStream stream (out, false);
    if (! zip.writeToStream (stream, nullptr)) { why = "Couldn't write the kit."; return false; }
    stream.flush();
    return true;
}

// slopfactory-core's mapKit(): same role first, then the next best thing. Nobody plays two instruments.
static std::array<int, kArms> whoPlaysWhat (const juce::Array<var>& instruments)
{
    std::array<int, kArms> out; out.fill (-1);
    std::vector<bool> used ((size_t) instruments.size(), false);
    const auto usable = [&] (int j) { const auto* s = instruments[j]["samples"].getArray(); return ! used[(size_t) j] && s != nullptr && ! s->isEmpty(); };
    const auto give = [&] (size_t arm, const String& role) { for (int j = 0; j < instruments.size() && out[arm] < 0; ++j) if (usable (j) && instruments[j]["role"].toString() == role) { out[arm] = j; used[(size_t) j] = true; } };
    for (size_t i = 0; i < kArms; ++i) give (i, arms()[i].role);
    for (size_t i = 0; i < kArms; ++i) for (const auto& role : juce::StringArray::fromTokens (arms()[i].accepts, " ", "")) give (i, role);
    // Anything left over goes to whoever is still sitting idle: better the wrong drum than no drum.
    for (size_t i = 0; i < kArms; ++i) for (int j = 0; j < instruments.size() && out[i] < 0; ++j) if (usable (j)) { out[i] = j; used[(size_t) j] = true; }
    return out;
}

std::unique_ptr<Kit> KitFile::read (const void* data, size_t size, bool forProject, String& why)
{
    constexpr juce::int64 mostTotal = (juce::int64) 768 << 20;
    if (size < 22 || std::memcmp (data, "PK", 2) != 0) { why = "That isn't a kit."; return nullptr; }
    juce::MemoryInputStream stream (data, size, false);
    juce::ZipFile zip (stream);
    if (zip.getNumEntries() == 0 || zip.getNumEntries() > 2048) { why = "That isn't a kit."; return nullptr; }

    juce::int64 total = 0;
    const auto unpack = [&] (const String& file, juce::int64 most, juce::MemoryBlock& into)
    {
        const int i = zip.getIndexOfFileName (file);
        if (i < 0) return false;
        const auto says = zip.getEntry (i)->uncompressedSize;
        if (says < 0 || says > most || total + says > mostTotal) return false;
        const std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
        if (in == nullptr) return false;
        in->readIntoMemoryBlock (into, (ssize_t) most + 1);      // it may be lying about its size
        total += (juce::int64) into.getSize();
        return (juce::int64) into.getSize() == says;
    };

    juce::MemoryBlock text;
    if (! unpack ("manifest.json", 4 << 20, text)) { why = "That zip isn't a kit."; return nullptr; }
    const var manifest = juce::JSON::parse (text.toString());
    if (manifest["format"].toString() != "slopfactory-kit") { why = "That zip isn't a kit."; return nullptr; }
    if ((int) manifest["version"] > 1) { why = "That kit was made by a newer version. Update Octo Punch to open it."; return nullptr; }
    const var body = manifest["kit"];
    const auto* instruments = body["instruments"].getArray();
    if (instruments == nullptr || instruments->size() > 512) { why = "That kit is damaged."; return nullptr; }

    std::map<String, std::pair<String, String>> where;      // fingerprint: file in the zip, name
    if (const auto* l = manifest["samples"].getArray())
        for (const auto& m : *l) where[m["id"].toString()] = { m["file"].toString(), clean (m["name"], 255) };
    std::map<String, Sample::Ptr> loaded;

    auto kit = std::make_unique<Kit>();
    kit->name = tidyName (body["name"].toString());
    const var mine = body["ext"][kApp];
    kit->ours = mine.isObject();
    kit->values = toValues (mine["values"]);
    if (forProject) kit->project = mine["project"];

    std::array<int, kArms> plays; plays.fill (-1);
    if (kit->ours)
        for (int j = 0; j < instruments->size(); ++j)
        { if (const var a = (*instruments)[j]["ext"][kApp]["arm"]; a.isInt() || a.isInt64() || a.isDouble()) if (juce::isPositiveAndBelow ((int) a, kArms)) plays[(size_t) (int) a] = j; }
    else plays = whoPlaysWhat (*instruments);

    for (size_t i = 0; i < kArms; ++i)
    {
        if (plays[i] < 0) continue;
        const var ins = (*instruments)[plays[i]];
        auto& slot = kit->slots[i];
        if (kit->ours) slot.values = toValues (ins["ext"][kApp]["values"]);
        else
        {
            const auto how = ins["selection"].toString();
            slot.values["pick"] = how == "velocity" ? 2 : how == "random" || how == "weighted" || how == "auto" ? 1 : 0;
        }
        const auto* refs = ins["samples"].getArray();
        if (refs == nullptr || refs->isEmpty()) continue;
        Takes::Ptr takes = new Takes;
        for (const auto& ref : *refs)
        {
            if (takes->list.size() >= kMaxTakes) break;
            const auto id = ref["sample"].toString(); auto& s = loaded[id];
            const auto name = clean (ref["name"], 255);
            if (s == nullptr)
            {
                const auto path = forProject ? ref["ext"][kApp]["path"].toString() : String();
                String trouble;
                if (const auto w = where.find (id); w != where.end())
                {
                    juce::MemoryBlock b;
                    if (unpack (w->second.first, Sample::kMostBytes, b) && juce::SHA256 (b.getData(), b.getSize()).toHexString() == id)
                        s = Sample::fromBytes (std::move (b), name.isNotEmpty() ? name : w->second.second, path, trouble);
                }
                if (s == nullptr && forProject && juce::File::isAbsolutePath (path))
                    if (const auto there = Sample::fromFile (juce::File (path), trouble); there != nullptr && there->sha == id) s = there;
                if (s == nullptr)
                {
                    if (! forProject) { why = "Part of that kit is missing or damaged: " + (name.isNotEmpty() ? name : String ("a sound")) + "."; return nullptr; }
                    s = new Sample; s->name = name; s->sha = id; s->path = path;       // remembered, in case it comes back
                }
            }
            takes->list.add (s);
        }
        slot.takes = takes;
    }
    return kit;
}
} // namespace octo
