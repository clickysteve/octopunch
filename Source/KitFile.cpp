#include "KitFile.h"
#include <set>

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

String KitFile::roleName (const String& role)
{
    static const std::map<String, const char*> names { { "snare-ghost", "GHOST SNARE" }, { "tom-high", "HIGH TOM" }, { "tom-mid", "MID TOM" }, { "tom-low", "LOW TOM" },
        { "hat-closed", "CLOSED HAT" }, { "hat-pedal", "PEDAL HAT" }, { "hat-open", "OPEN HAT" }, { "perc", "PERCUSSION" } };
    if (const auto it = names.find (role); it != names.end()) return it->second;
    return role.fromLastOccurrenceOf (":", false, false).replaceCharacters ("-_.", "   ").toUpperCase();
}
String Spare::name() const { const auto l = clean (instrument["label"], 40); return l.isNotEmpty() ? l : KitFile::roleName (clean (instrument["role"], 64)); }

static juce::DynamicObject& in (const var& v) { return *v.getDynamicObject(); }
static var copyOf (const var& v) { return v.isObject() ? v.clone() : object ({}); }
static var refIn (const var& instrument, const String& sha)
{
    if (const auto* l = instrument["samples"].getArray()) for (const auto& r : *l) if (r["sample"].toString() == sha) return r;
    return {};
}
static int pickFor (const String& how) { return how == "velocity" ? 2 : how == "random" || how == "weighted" || how == "auto" || how.isEmpty() ? 1 : 0; }
// Ours to say, so it is taken out of anything that came from a file before it is put back.
static var withoutOurs (const var& v)
{
    auto o = copyOf (v);
    if (o["ext"].isObject()) { in (o["ext"]).removeProperty (kApp); if (in (o["ext"]).getProperties().isEmpty()) in (o).removeProperty ("ext"); }
    return o;
}
static void addOurs (const var& to, const var& ours) { if (! to["ext"].isObject()) in (to).setProperty ("ext", object ({})); in (to["ext"]).setProperty (kApp, ours); }

bool KitFile::write (const Kit& kit, bool forProject, juce::MemoryBlock& out, String& why)
{
    juce::Array<var> instruments, list;
    juce::ZipFile::Builder zip;
    std::vector<std::pair<String, Sample::Ptr>> files;
    std::set<String> seen; juce::int64 total = 0;

    // One sample of one instrument. `was` is what the file it came from said about it.
    const auto reference = [&] (const Sample::Ptr& s, const var& was, const String& role)
    {
        auto ref = withoutOurs (was);
        in (ref).setProperty ("sample", s->sha); in (ref).setProperty ("name", s->name);
        const bool fits = total + (juce::int64) s->file().getSize() <= kMostInProject;
        // Where it was on this disk is nobody else's business: only a project says.
        auto ours = object ({}); if (forProject && s->path.isNotEmpty()) in (ours).setProperty ("path", s->path);
        if (const auto& t = s->trim; t != Trim()) in (ours).setProperty ("trim", object ({ { "start", t.start }, { "end", t.end }, { "pitch", t.pitch }, { "level", t.level } }));
        if (! in (ours).getProperties().isEmpty()) addOurs (ref, ours);
        if (seen.count (s->sha) > 0 || s->missing() || (forProject && ! fits)) return ref;
        seen.insert (s->sha); total += (juce::int64) s->file().getSize();
        const auto ext = s->extension();
        const auto file = "samples/" + String ((int) seen.size()).paddedLeft ('0', 2) + "-" + tidyName (role).replaceCharacter (' ', '-') + "." + ext;
        files.emplace_back (file, s);
        list.add (object ({ { "id", s->sha }, { "file", file }, { "name", s->name }, { "type", "audio/" + (ext == "aif" ? String ("aiff") : ext) }, { "size", (juce::int64) s->file().getSize() },
                            { "format", ext }, { "duration", s->seconds() }, { "sampleRate", s->rate }, { "channels", s->audio.getNumChannels() } }));
        return ref;
    };

    for (int i = 0; i < kDrums; ++i)
    {
        const auto& slot = kit.slots[(size_t) i]; const auto& arm = arms()[(size_t) i];
        juce::Array<var> samples;
        const int count = slot.takes != nullptr ? slot.takes->list.size() : 0;
        const int pick = slot.values.count ("pick") ? (int) slot.values.at ("pick") : 0, choke = slot.values.count ("choke") ? (int) slot.values.at ("choke") : 0;
        // The arm is still playing what the file gave it while it has any of those sounds. After that it is only a kick, or whatever the arm is.
        var from; if (kit.baggage != nullptr) for (int t = 0; t < count && ! from.isObject(); ++t) if (const auto& f = kit.baggage->from[(size_t) i]; refIn (f, slot.takes->list[t]->sha).isObject()) from = f;
        const auto role = from.isObject() && from["role"].toString().isNotEmpty() ? from["role"].toString() : String (arm.role);
        for (int t = 0; t < count; ++t)
        {
            const Sample::Ptr s = slot.takes->list[t];
            if (s->missing() && ! forProject) { why = s->name + " is missing, so this kit can't be saved whole."; return false; }
            auto ref = reference (s, refIn (from, s->sha), role);
            if (pick == 2) in (ref).setProperty ("velocity", juce::Array<var> { (int) std::ceil (127.0 * t / count), t + 1 == count ? 127 : (int) std::ceil (127.0 * (t + 1) / count) - 1 });
            samples.add (ref);
        }
        auto ins = withoutOurs (from); auto& o = in (ins);
        o.setProperty ("role", role); if (from["label"].toString().isEmpty()) o.setProperty ("label", arm.name);
        o.setProperty ("samples", samples);
        // Others have more ways of choosing than an arm does: leave theirs, unless it was changed here.
        const auto how = from["selection"].toString();
        if (! from.isObject() || pickFor (how) != pick || (how == "fixed" && count > 1)) o.setProperty ("selection", count < 2 ? "fixed" : pick == 1 ? "random" : pick == 2 ? "velocity" : "roundrobin");
        addOurs (ins, object ({ { "arm", i }, { "values", toVar (slot.values) } }));
        if (choke > 0) { auto c = copyOf (from["choke"]); in (c).setProperty ("group", String (choke)); o.setProperty ("choke", c); } else o.removeProperty ("choke");
        instruments.add (ins);
    }
    if (kit.baggage != nullptr)
        for (const auto& spare : kit.baggage->spares)
        {
            if (spare.takes == nullptr || spare.takes->list.isEmpty()) continue;
            auto ins = withoutOurs (spare.instrument); auto role = ins["role"].toString(); if (role.isEmpty()) in (ins).setProperty ("role", role = "unassigned");
            juce::Array<var> samples; for (const Sample::Ptr s : spare.takes->list) if (! s->missing()) samples.add (reference (s, refIn (spare.instrument, s->sha), role));
            if (samples.isEmpty()) continue;
            in (ins).setProperty ("samples", samples); addOurs (ins, object ({ { "spare", true } }));
            instruments.add (ins);
        }

    auto mine = object ({ { "version", 2 }, { "values", toVar (kit.values) } });
    if (forProject) in (mine).setProperty ("project", kit.project);
    const auto name = tidyName (kit.name);
    auto body = object ({ { "name", name.isEmpty() ? String ("Untitled") : name } });
    if (kit.baggage != nullptr) { if (kit.baggage->description.isNotEmpty()) in (body).setProperty ("description", kit.baggage->description); if (kit.baggage->ext.isObject()) in (body).setProperty ("ext", kit.baggage->ext.clone()); }
    in (body).setProperty ("instruments", instruments); addOurs (body, mine);
    const auto manifest = object ({ { "format", "slopfactory-kit" }, { "version", 1 }, { "generator", object ({ { "app", kApp } }) }, { "kit", body }, { "samples", list } });
    const juce::Time when (2026, 0, 1, 0, 0);       // always the same, so the same kit is always the same bytes
    const auto json = juce::JSON::toString (manifest, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::singleLine).withMaxDecimalPlaces (9));
    zip.addEntry (new juce::MemoryInputStream (json.toRawUTF8(), json.getNumBytesAsUTF8(), true), 0, "manifest.json", when);
    for (const auto& [file, s] : files) zip.addEntry (new juce::MemoryInputStream (s->file(), false), 0, file, when);
    out.reset();
    juce::MemoryOutputStream stream (out, false);
    if (! zip.writeToStream (stream, nullptr)) { why = "Couldn't write the kit."; return false; }
    stream.flush();
    return true;
}

// The Breakery's first release had a format of its own. This is the same kit, said the way everybody says it now (as its own legacyKit() does).
static var fromBreakery (const var& bundle, const var& doc)
{
    static const std::map<String, const char*> roles { { "kick", "kick" }, { "snare", "snare" }, { "ghost", "snare-ghost" }, { "clap", "clap" }, { "htom", "tom-high" }, { "mtom", "tom-mid" }, { "ltom", "tom-low" },
        { "hat", "hat-closed" }, { "open", "hat-open" }, { "ride", "ride" }, { "crash", "crash" }, { "perc", "perc" }, { "fx", "fx" }, { "unsorted", "unassigned" } };
    const auto* items = doc["items"].getArray();
    if (doc["format"].toString() != "breakery-kit" || (int) doc["version"] != 1 || items == nullptr || items->size() > 2000) return {};
    juce::StringArray order; std::map<String, juce::Array<var>> by;
    for (const auto& item : *items)
    {
        const auto cat = item["cat"].toString(); if (roles.count (cat) == 0) return {};
        const auto s = doc["settings"][juce::Identifier (cat)]; const auto id = item["id"].toString();
        auto ref = object ({ { "sample", item["audio"] }, { "name", item["name"] } });
        if (s["mode"].toString() == "fixed" && s["fixed"].toString() == id) in (ref).setProperty ("primary", true);
        if (const auto* w = s["weights"].getDynamicObject()) for (const auto& p : w->getProperties()) if (p.name.toString() == id) in (ref).setProperty ("weight", p.value);
        if (id != item["audio"].toString()) in (ref).setProperty ("ext", object ({ { "the-breakery", object ({ { "item", id } }) } }));
        order.addIfNotAlreadyThere (cat); by[cat].add (ref);
    }
    juce::Array<var> instruments;
    for (const auto& cat : order)
    {
        auto ins = object ({ { "role", roles.at (cat) }, { "samples", by[cat] } });
        if (const auto mode = doc["settings"][juce::Identifier (cat)]["mode"].toString(); mode.isNotEmpty() && mode != "auto") in (ins).setProperty ("selection", mode);
        instruments.add (ins);
    }
    return object ({ { "format", "slopfactory-kit" }, { "version", 1 }, { "kit", object ({ { "name", doc["name"] }, { "instruments", instruments } }) }, { "samples", bundle["samples"] } });
}

// slopfactory-core's mapKit(): same role first, then the next best thing. Nobody plays two instruments.
static void whoPlaysWhat (const juce::Array<var>& instruments, std::array<int, kDrums>& out, std::vector<bool>& used)
{
    const auto usable = [&] (int j) { const auto* s = instruments[j]["samples"].getArray(); return ! used[(size_t) j] && s != nullptr && ! s->isEmpty(); };
    const auto give = [&] (size_t arm, const String& role) { for (int j = 0; j < instruments.size() && out[arm] < 0; ++j) if (usable (j) && instruments[j]["role"].toString() == role) { out[arm] = j; used[(size_t) j] = true; } };
    for (size_t i = 0; i < kDrums; ++i) give (i, arms()[i].role);
    for (size_t i = 0; i < kDrums; ++i) for (const auto& role : juce::StringArray::fromTokens (arms()[i].accepts, " ", "")) give (i, role);
    // Anything left over goes to whoever is still sitting idle: better the wrong drum than no drum.
    // But not a cymbal: a tom would then turn up wherever the ride was.
    for (size_t i = 0; i < kArms; ++i) for (int j = 0; j < instruments.size() && out[i] < 0; ++j) if (usable (j)) { out[i] = j; used[(size_t) j] = true; }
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
    var manifest = juce::JSON::parse (text.toString());
    if (manifest["format"].toString() == "slopfactory-bundle" && manifest["app"].toString() == "the-breakery-kit")
    {
        juce::MemoryBlock doc; if (unpack (manifest["project"].toString(), 4 << 20, doc)) manifest = fromBreakery (manifest, juce::JSON::parse (doc.toString()));
        if (! manifest.isObject()) { why = "That kit is damaged."; return nullptr; }
    }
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

    auto bags = std::make_shared<Baggage>();
    bags->description = clean (body["description"], 2000);
    if (const auto e = withoutOurs (body)["ext"]; e.isObject()) bags->ext = e;

    std::array<int, kDrums> plays; plays.fill (-1);
    std::vector<bool> used ((size_t) instruments->size(), false);
    const auto filled = [&] (int j) { const auto* l = (*instruments)[j]["samples"].getArray(); return l != nullptr && ! l->isEmpty(); };
    const bool older = (int) mine["version"] < 2;       // from when there were eight drums
    if (kit->ours)
        for (int j = 0; j < instruments->size(); ++j)
        {
            const var note = (*instruments)[j]["ext"][kApp], a = note["arm"];
            if ((a.isInt() || a.isInt64() || a.isDouble()) && juce::isPositiveAndBelow ((int) a, kDrums) && plays[(size_t) (int) a] < 0) { plays[(size_t) (int) a] = j; used[(size_t) j] = true; }
            else if (const auto role = (*instruments)[j]["role"].toString(); older && ! forProject && (role == "ride" || role == "crash")) continue;        // there was nobody to play it then
            else if ((bool) note["spare"]) used[(size_t) j] = true;      // put to one side on purpose
        }
    // Everything, if it's somebody else's kit; if it's ours, only what somebody has added to it since.
    auto idle = plays; for (auto& p : idle) if (p >= 0 && ! filled (p)) p = -1;
    whoPlaysWhat (*instruments, idle, used);
    for (size_t i = 0; i < kDrums; ++i) if (idle[i] >= 0) plays[i] = idle[i];

    // Other people's choke groups can be called anything. Here there are four.
    juce::StringArray groups; for (const auto& ins : *instruments) if (const auto g = ins["choke"]["group"].toString(); g.isNotEmpty()) groups.addIfNotAlreadyThere (g);

    const auto find = [&] (const var& ref, String& trouble) -> Sample::Ptr
    {
        const auto id = ref["sample"].toString(); auto& s = loaded[id];
        if (s != nullptr) return s;
        const auto name = clean (ref["name"], 255);
        const auto path = forProject ? ref["ext"][kApp]["path"].toString() : String();
        String ignored;
        if (const auto w = where.find (id); w != where.end())
        {
            juce::MemoryBlock b;
            if (unpack (w->second.first, Sample::kMostBytes, b) && juce::SHA256 (b.getData(), b.getSize()).toHexString() == id)
                s = Sample::fromBytes (std::move (b), name.isNotEmpty() ? name : w->second.second, path, ignored);
        }
        if (s == nullptr && forProject && juce::File::isAbsolutePath (path))
            if (const auto there = Sample::fromFile (juce::File (path), ignored); there != nullptr && there->sha == id) s = there;
        if (s == nullptr)
        {
            if (! forProject) { trouble = "Part of that kit is missing or damaged: " + (name.isNotEmpty() ? name : String ("a sound")) + "."; return nullptr; }
            s = new Sample; s->name = name; s->sha = id; s->path = path;       // remembered, in case it comes back
        }
        return s;
    };
    const auto fetch = [&] (const var& ref, String& trouble) -> Sample::Ptr
    {
        const auto s = find (ref, trouble); const var t = ref["ext"][kApp]["trim"];
        if (s == nullptr || ! t.isObject()) return s;
        const auto number = [&t] (const char* id, float otherwise) { const var v = t[id]; return v.isDouble() || v.isInt() || v.isInt64() ? (float) (double) v : otherwise; };
        const auto own = Trim { number ("start", 0), number ("end", 1), number ("pitch", 0), number ("level", 0) }.sane();
        return own == Trim() ? s : s->with (own);
    };
    const auto spare = [&] (const var& ins, const juce::Array<var>& refs)
    {
        Spare x; x.instrument = withoutOurs (ins); x.takes = new Takes;
        for (const auto& ref : refs) { String trouble; const auto s = fetch (ref, trouble); if (s == nullptr) { why = trouble; return false; } if (! s->missing()) x.takes->list.add (s); }
        if (! x.takes->list.isEmpty()) bags->spares.push_back (std::move (x));
        return true;
    };

    for (size_t i = 0; i < kDrums; ++i)
    {
        if (plays[i] < 0) continue;
        const var ins = (*instruments)[plays[i]]; const var note = ins["ext"][kApp];
        auto& slot = kit->slots[i];
        const auto how = ins["selection"].toString();
        if (kit->ours && note["values"].isObject()) slot.values = toValues (note["values"]);
        else { slot.values["pick"] = pickFor (how); if (const int g = groups.indexOf (ins["choke"]["group"].toString()); g >= 0 && g < 4) slot.values["choke"] = g + 1; else if (! groups.isEmpty()) slot.values["choke"] = 0; }
        if (! filled (plays[i])) continue;
        bags->from[i] = withoutOurs (ins);
        juce::Array<var> refs = *ins["samples"].getArray(), over;
        if (! note.isObject())
        {
            // Softest first, if they are layers; and the main one first in any case.
            if (how == "velocity" && std::all_of (refs.begin(), refs.end(), [] (const var& r) { return r["velocity"].isArray(); }))
                std::stable_sort (refs.begin(), refs.end(), [] (const var& a, const var& b) { return (int) a["velocity"][0] < (int) b["velocity"][0]; });
            else for (int k = 1; k < refs.size(); ++k) if ((bool) refs[k]["primary"]) { refs.move (k, 0); break; }
            if (how == "fixed") { over = refs; over.remove (0); refs.resize (1); }      // it only ever plays the one: the others are there to choose from
        }
        while (refs.size() > kMaxTakes) { over.insert (0, refs.getLast()); refs.removeLast(); }
        Takes::Ptr takes = new Takes;
        for (const auto& ref : refs) { String trouble; const auto s = fetch (ref, trouble); if (s == nullptr) { why = trouble; return nullptr; } takes->list.add (s); }
        slot.takes = takes;
        if (! over.isEmpty() && ! spare (ins, over)) return nullptr;
    }
    for (int j = 0; j < instruments->size(); ++j)
        if (std::find (plays.begin(), plays.end(), j) == plays.end() && filled (j) && ! spare ((*instruments)[j], *(*instruments)[j]["samples"].getArray())) return nullptr;
    kit->baggage = bags;
    return kit;
}
} // namespace octo
