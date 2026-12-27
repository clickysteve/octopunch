#include "Launchpad.h"
#include "PluginProcessor.h"
using namespace octo; using namespace octo::launchpad;
using juce::String;

// ---------- what the pads mean ----------
constexpr std::array<float, 8> PadSurface::kSteps;
const char* PadSurface::viewName (View v) { static constexpr const char* n[] { "PADS", "TAKES", "LEVEL", "MIX" }; return n[(size_t) v]; }

// The right column is the same everywhere. The top row and the Pros' own buttons are as printed on each one; the numbers come from
// Grid Theory's table, which was checked against each model's manual.
PadSurface::Button PadSurface::buttonAt (Model m, int id)
{
    if (id % 10 == 9 && id >= 19 && id <= 89)
    {
        static constexpr Button column[] { doStop, holdSnip, holdSqueeze, holdDive, holdInk, doUndo, doAnother, doShuffle };      // from the bottom
        return column[id / 10 - 1];
    }
    if (m == Model::ProMk3) switch (id)
    {
        case 80: return up; case 70: return down; case 91: return left; case 92: return right;
        case 93: return toMix; case 94: return toPads; case 96: return toLevels; case 97: return toTakes;       // Session, Note, Custom, Sequencer
        default: return nothing;
    }
    switch (id)      // the Mini [MK3] prints Session, Drums, Keys, User over the last four
    {
        case 91: return up; case 92: return down; case 93: return left; case 94: return right;
        case 95: return toMix; case 96: return toPads; case 97: return toTakes; case 98: return toLevels;
        default: return nothing;
    }
}

// PADS: each drum has a block four wide and two high, KICK and SNARE nearest you, but the top four share theirs: FX and CLAP with the
// ride and the crash above them. On pads that can't feel how hard they are hit,
// the further right in the block, the harder.
int PadSurface::onPads (int row, int col) { return row == 7 ? kRideDrum + col / 4 : (row / 2) * 2 + col / 4; }
PadSurface::Strike PadSurface::strike (View v, int id, bool hasVelocity, float velocity, int first)
{
    if (! isGridPad (id)) return {};
    const int row = padRow (id), col = padCol (id);
    static constexpr float hard[] { 0.35f, 0.58f, 0.80f, 1.0f };
    if (v == viewPads) return { onPads (row, col), hasVelocity ? velocity : hard[col % 4], -1 };
    if (v == viewTakes) return { 7 - row + first, hasVelocity ? velocity : 0.85f, col };
    return {};
}

static constexpr const char* kMixRows[] { "mute", "solo", "lock", "reverse", "echo", "cave", "smash" };      // from the top; the last row hits the drum

PadCommand PadSurface::handle (int id, bool on, const PadState& s)
{
    using C = PadCommand;
    if (isGridPad (id))
    {
        const int row = padRow (id), col = padCol (id) + first;
        if (auto& p = pushed[(size_t) id]; ! on) { auto c = p; p = {}; if (c.what == C::hold) { c.what = C::letGo; return c; } return {}; }
        if (view == viewLevels) return on ? C { C::level, col, "level", kSteps[(size_t) row] } : C {};
        if (view == viewMix)
        {
            const int r = 7 - row; if (r == 7) return on ? C { C::choose, col } : C {};
            if (r < 4) return on ? C { C::toggle, col, kMixRows[r] } : C {};
            return pushed[(size_t) id] = { C::hold, col, kMixRows[r], 100 };
        }
        const auto h = strike (view, id, false, 1, first); return on ? C { C::choose, h.arm } : C {};
    }
    const auto b = buttonAt (model, id);
    const auto push = [on] (const char* what, float to) { return C { on ? C::hold : C::letGo, -1, what, to }; };
    switch (b) { case holdInk: return push ("ink", 80); case holdDive: return push ("dive", 85); case holdSqueeze: return push ("squeeze", 85); case holdSnip: return push ("snip", 75); default: break; }
    if (! on) return {};
    const auto go = [this] (View v) { if (view == v && v != viewPads) first = first == 0 ? kTurn : 0; view = v; };
    const auto pick = [this] (int i) { if (i < first) first = 0; else if (i >= first + 8) first = kTurn; return C { C::choose, i }; };       // and turn to it
    switch (b)
    {
        case toPads: go (viewPads); break; case toTakes: go (viewTakes); break; case toLevels: go (viewLevels); break; case toMix: go (viewMix); break;
        case left: return pick ((s.chosen + kDrums - 1) % kDrums); case right: return pick ((s.chosen + 1) % kDrums);
        case up: return { C::kit, -1, nullptr, -1 }; case down: return { C::kit, -1, nullptr, 1 };
        case doShuffle: return { C::shuffle }; case doAnother: return { C::another, s.chosen }; case doUndo: return { C::undo }; case doStop: return { C::stop };
        default: break;
    }
    return {};
}

Frame PadSurface::render (const PadState& s) const
{
    Frame f {}; const Rgb white { 127, 127, 127 };
    const auto of = [] (int arm, float bright) { return rgbFromARGB (arms()[(size_t) arm].colour, bright); };
    const auto lively = [] (float loud) { return juce::jlimit (0.0f, 1.0f, loud * 1.6f); };
    for (int row = 0; row < 8; ++row) for (int col = 0; col < 8; ++col)
    {
        Rgb c {};
        if (view == viewPads)
        {
            const int i = onPads (row, col); const auto& a = s.arm[(size_t) i]; static constexpr float shade[] { 0.16f, 0.30f, 0.52f, 0.85f };
            if (a.takes == 0) c = { 3, 3, 3 };
            else c = mix (of (i, a.mute ? 0.07f : shade[col % 4]), white, a.mute ? 0.0f : 0.75f * lively (a.loud));
        }
        else if (view == viewTakes)
        {
            const int i = 7 - row + first; const auto& a = s.arm[(size_t) i];
            if (col < a.takes) c = mix (of (i, a.mute ? 0.07f : 0.45f), white, col == a.last ? 0.9f * lively (a.loud) : 0.0f);
        }
        else if (view == viewLevels)
        {
            const int who = col + first; const auto& a = s.arm[(size_t) who]; const float at = kSteps[(size_t) row]; int top = 0; for (int k = 0; k < 8; ++k) if (a.level >= kSteps[(size_t) k] - 0.4f) top = k;
            const float db = juce::Decibels::gainToDecibels (a.loud, -60.0f);
            if (row == top) c = a.mute ? of (who, 0.25f) : mix (of (who, 1), white, 0.25f); else if (row < top) c = of (who, a.mute ? 0.05f : db > at ? 0.8f : 0.2f);
        }
        else
        {
            const int who = col + first; const auto& a = s.arm[(size_t) who]; const int r = 7 - row;
            const bool lit[] { a.mute, a.solo, a.lock, a.reverse }; static constexpr Rgb on[] { { 127, 0, 0 }, { 127, 95, 0 }, { 110, 60, 0 }, { 0, 60, 127 }, { 0, 90, 110 }, { 50, 20, 120 }, { 120, 30, 0 } };
            if (r == 7) c = mix (of (who, a.takes > 0 ? 0.5f : 0.05f), white, lively (a.loud));
            else if (r < 4) c = lit[r] ? on[r] : mix ({}, on[r], 0.09f);
            else c = mix ({}, on[r], 0.22f);
        }
        f[(size_t) padId (row, col)] = c;
    }
    for (int id = 0; id < kNumIds; ++id)
    {
        if (isGridPad (id) || ! idExists (model, id)) continue;
        auto& c = f[(size_t) id];
        const auto tab = [&] (View v) { c = view != v ? Rgb { 14, 14, 20 } : first > 0 && v != viewPads ? Rgb { 0, 90, 110 } : white; };
        switch (buttonAt (model, id))
        {
            case up: case down: case left: case right: c = { 30, 30, 34 }; break;
            case toPads: tab (viewPads); break; case toTakes: tab (viewTakes); break; case toLevels: tab (viewLevels); break; case toMix: tab (viewMix); break;
            case doShuffle: c = { 0, 100, 30 }; break; case doAnother: c = mix ({}, of (s.chosen, 1), 0.7f); break;
            case doUndo: c = s.canGoBack ? Rgb { 110, 70, 0 } : Rgb { 6, 4, 0 }; break;
            case holdInk: c = { 60, 0, 70 }; break; case holdDive: c = { 0, 30, 100 }; break; case holdSqueeze: c = { 90, 30, 0 }; break; case holdSnip: c = { 0, 70, 60 }; break;
            case doStop: c = { 100, 0, 0 }; break; case nothing: break;
        }
    }
    if (idExists (model, kLogoId)) f[(size_t) kLogoId] = rgbFromARGB (0xfff2603f);       // coral
    return f;
}

// ---------- the device ----------
namespace
{
struct Everyone
{
    juce::Array<LaunchpadHub*> hubs; LaunchpadHub* owner = nullptr;
    bool on = Places::launchpad().loadFileAsString().trim() == "on";
};
Everyone& everyone() { static Everyone e; return e; }        // message thread only
}

bool LaunchpadHub::isOn() { return everyone().on; }
void LaunchpadHub::setOn (bool yes)
{
    auto& e = everyone(); e.on = yes;
    Places::launchpad().getParentDirectory().createDirectory(); Places::launchpad().replaceWithText (yes ? "on" : "off");
    if (e.owner != nullptr) { e.owner->look(); if (yes && e.owner->connected().isEmpty()) e.owner->proc.say ("No Launchpad yet. Plug one in and it will wake up."); }
}
LaunchpadHub::LaunchpadHub (OctoPunchProcessor& p) : proc (p)
{
    for (auto& c : counts) c = 0;
    auto& e = everyone(); e.hubs.add (this); if (e.owner == nullptr) e.owner = this;
    startTimerHz (30);
}
LaunchpadHub::~LaunchpadHub()
{
    stopTimer(); close();
    auto& e = everyone(); e.hubs.removeAllInstancesOf (this);
    if (e.owner == this) e.owner = e.hubs.isEmpty() ? nullptr : e.hubs.getLast();
}
void LaunchpadHub::claim() { auto& e = everyone(); if (e.owner == this) return; if (e.owner != nullptr) e.owner->close(); e.owner = this; tick = 0; }

// Is it there, and should it be? Plugged in, unplugged, switched on, switched off.
void LaunchpadHub::look()
{
    if (send) return;       // pretending
    if (! isOn()) { close(); return; }
    juce::Array<juce::MidiDeviceInfo> found;
    for (const auto& d : juce::MidiOutput::getAvailableDevices()) if (modelForPortName (d.name) != Model::None) found.add (d);
    if (out != nullptr && std::none_of (found.begin(), found.end(), [this] (auto& d) { return d.identifier == port; })) { close(); proc.say ("The Launchpad has gone."); }
    if (out != nullptr || found.isEmpty()) return;
    const auto m = modelForPortName (found[0].name); juce::Array<juce::MidiDeviceInfo> same; juce::StringArray names;
    for (const auto& d : found) if (modelForPortName (d.name) == m) { same.add (d); names.add (d.name); }
    if (const int i = preferredPortIndex (m, names); i >= 0) open (same[i], m);
}
void LaunchpadHub::open (const juce::MidiDeviceInfo& d, Model m)
{
    out = juce::MidiOutput::openDevice (d.identifier); if (out == nullptr) return;
    port = d.identifier;
    // On a Mac both directions have the same name. Elsewhere, the same model's best port.
    juce::MidiDeviceInfo from; juce::Array<juce::MidiDeviceInfo> same; juce::StringArray names;
    for (const auto& x : juce::MidiInput::getAvailableDevices()) { if (x.name == d.name && from.identifier.isEmpty()) from = x; if (modelForPortName (x.name) == m) { same.add (x); names.add (x.name); } }
    if (from.identifier.isEmpty()) if (const int i = preferredPortIndex (m, names); i >= 0) from = same[i];
    begin (m);
    if (from.identifier.isNotEmpty()) if (in = juce::MidiInput::openDevice (from.identifier, this); in != nullptr) in->start();
    proc.say (in != nullptr ? String (modelName (m)) + ", ready to be hit." : String (modelName (m)) + " lights up, but something else has hold of its pads.");
}
void LaunchpadHub::pretend (Model m, Send s) { close(); send = std::move (s); if (send) begin (m); }
void LaunchpadHub::begin (Model m)
{
    model = m; surface.setModel (m); queue.reset(); everything = true; sent = {};
    for (const auto& b : openMessages (m)) raw (b);
    word = PadSurface::viewName (surface.getView()); wordAt = juce::Time::getMillisecondCounterHiRes();
    heard = m;
}
void LaunchpadHub::close()
{
    if (in != nullptr) { in->stop(); in.reset(); }
    heard = Model::None;
    if (model != Model::None) for (int id = 0; id < kNumIds; ++id) if (isGridPad (id)) proc.engine.release (Engine::kPadKey + id);
    for (const auto& [id, was] : held) proc.setInPassing (id, was); held.clear();
    if (model != Model::None) for (const auto& b : closeMessages (model)) raw (b);       // it gets its own lights and buttons back
    out.reset(); send = nullptr; model = Model::None; port.clear(); word.clear();
}
void LaunchpadHub::raw (const std::vector<uint8_t>& b)
{
    if (send) { send (b); return; }
    if (out == nullptr || b.size() < 3) return;
    if (b.front() == 0xF0) out->sendMessageNow (juce::MidiMessage::createSysExMessage (b.data() + 1, (int) b.size() - 2));      // JUCE puts F0 and F7 back
    else out->sendMessageNow (juce::MidiMessage (b[0], b[1], b[2]));
}

// On the MIDI thread. The drum is hit from here, and everything else waits for the next frame.
void LaunchpadHub::receive (const juce::MidiMessage& m)
{
    const auto from = heard.load(); const bool note = m.isNoteOnOrOff();
    if (from == Model::None || ! (note || m.isController())) return;
    const int id = idFromWire (from, ! note, note ? m.getNoteNumber() : m.getControllerNumber()); if (id < 0 || id >= kNumIds) return;
    const bool on = note ? m.isNoteOn() : m.getControllerValue() > 0;
    if (note && isGridPad (id))
    {
        auto h = PadSurface::strike ((PadSurface::View) view.load(), id, padsSendVelocity (from), m.getFloatVelocity(), first.load());
        if (view.load() == PadSurface::viewMix && padRow (id) == 0) h = { padCol (id) + first.load(), padsSendVelocity (from) ? m.getFloatVelocity() : 0.85f, -1 };
        if (! on) proc.engine.release (Engine::kPadKey + id);
        else if (h.arm >= 0 && h.take < counts[(size_t) h.arm].load()) proc.engine.tap (h.arm, h.velocity, h.take, Engine::kPadKey + id);
    }
    const auto w = queue.write (1); if (w.blockSize1 + w.blockSize2 > 0) events[(size_t) (w.blockSize1 > 0 ? w.startIndex1 : w.startIndex2)] = { id, on };
}

PadState LaunchpadHub::gather() const
{
    PadState s; s.chosen = proc.chosen; s.canGoBack = proc.canGoBack();
    for (int i = 0; i < kDrums; ++i)
    {
        auto& a = s.arm[(size_t) i]; const auto& e = proc.engine.seen[(size_t) i]; const auto t = proc.takes (i); const auto on = [&] (const char* id) { return proc.value (i, id) > 0.5f; };
        a = { t == nullptr ? 0 : t->list.size(), e.take.load(), e.loud.load(), proc.value (i, "level"), on ("mute"), on ("solo"), on ("lock"), on ("reverse") };
    }
    return s;
}
String LaunchpadHub::idOf (const PadCommand& c) const { return c.arm >= 0 ? OctoPunchProcessor::armId (c.arm, c.id) : String (c.id); }
void LaunchpadHub::carryOut (const PadCommand& c)
{
    using C = PadCommand;
    if (c.arm >= 0 && c.what != C::letGo) proc.chosen = c.arm;
    switch (c.what)
    {
        case C::toggle: proc.set (idOf (c), proc.value (idOf (c)) > 0.5f ? 0.0f : 1.0f); break;
        case C::level:  proc.set (idOf (c), c.value); break;
        case C::hold:   if (const auto id = idOf (c); held.count (id) == 0) { held[id] = proc.value (id); proc.setInPassing (id, juce::jmax (held[id], c.value)); } break;
        case C::letGo:  if (const auto it = held.find (idOf (c)); it != held.end()) { proc.setInPassing (it->first, it->second); held.erase (it); } break;
        case C::shuffle: proc.shuffle(); break;
        case C::another: proc.shuffle (c.arm); break;
        case C::undo:   proc.goBack(); break;
        case C::kit:    proc.turnKit ((int) c.value); break;
        case C::stop:   proc.engine.hush(); break;
        case C::choose: case C::none: break;
    }
}
void LaunchpadHub::timerCallback()
{
    if (everyone().owner != this && ! send) return;
    if (tick++ % 45 == 0) look();
    if (model != Model::None) refresh();
}
void LaunchpadHub::refresh()
{
    const double now = juce::Time::getMillisecondCounterHiRes(); auto s = gather(); const auto was = surface.getView();
    std::array<Event, 256> got; int n = 0;
    { const auto r = queue.read (queue.getNumReady()); r.forEach ([&] (int i) { got[(size_t) n++] = events[(size_t) i]; }); }
    for (int i = 0; i < n; ++i)
    {
        if (got[(size_t) i].down) word.clear();         // any press ends it, so it is never in the way
        carryOut (surface.handle (got[(size_t) i].id, got[(size_t) i].down, s));
    }
    if (surface.getView() != was) { word = PadSurface::viewName (surface.getView()); wordAt = now; }
    if (n > 0) s = gather();
    for (size_t i = 0; i < kDrums; ++i) counts[i] = s.arm[i].takes;
    view = surface.getView(); first = surface.getFirst();
    auto f = surface.render (s);
    if (! drawText (f, word, now - wordAt, { 127, 127, 127 })) word.clear();
    for (const auto& b : ledUpdateMessages (model, sent, f, everything)) raw (b);
    sent = f; everything = false;
}
