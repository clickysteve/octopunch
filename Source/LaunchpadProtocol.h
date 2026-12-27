// Taken from Grid Theory (Source/Controllers/LaunchpadProtocol.h), where it has been used with a real Mini MK3. Fix a byte in both.
//
// Novation Launchpad wire protocol for every grid Launchpad, from the
// official programmer's reference manuals. Pure: bytes in, bytes out, no
// JUCE MIDI types, so it is unit tested with juce_core alone.
//
// Internally every control is addressed by the MK3 "programmer layout"
// number (grid 11..88 = row*10+col with row 1 at the bottom, right column
// 19..89, top row 91..98, logo 99, Pro extras 90 / 10..80 / 101..108 /
// 1..8). Each family translates that to and from its own wire numbers.
//
// MK3 family (Launchpad Pro [MK3], X, Mini [MK3]; 2019-2020 references):
//   - SysEx header F0 00 20 29 02 <product>, product 0E Pro MK3, 0C X, 0D Mini.
//   - Programmer / Live switch: header 0E <mode> F7, mode 1 programmer, 0 live.
//   - LEDs: header 03 then colour specs; type 3 = RGB, three bytes 0..127.
//     Pro takes up to 106 specs per message, X/Mini 81.
//   - Grid pads are notes 11..88, every button is a CC with its own number.
//   - Driven on the "MIDI" port (LPProMK3 MIDI, LPX MIDI, LPMiniMK3 MIDI),
//     NOT the "DAW" port a DAW's own script uses.
// Launchpad Pro, original 2015 model (Programmer's Reference Guide 1.01):
//   - Header F0 00 20 29 02 10. Select Programmer layout: 2C 03 (00 = Note).
//   - Programmer layout numbers match the MK3 Pro's, minus CC 90 and the
//     101..108 row (one bottom row, CC 1..8); side LED 99.
//   - RGB LEDs: 0B <LED> <R> <G> <B>, each 0..63, up to 78 groups/message.
//   - Three USB port pairs; the SECOND pair (shown by Live as "Launchpad
//     Pro (Standalone Port)") is the one the Programmer layout uses.
// Launchpad MK2 (Programmer's Reference Manual 1.03):
//   - Header F0 00 20 29 02 18. Session layout: 22 00. Clear all: 0E 00.
//   - Session layout: grid notes 11..88, right-column round buttons notes
//     19..89, top row CC 104..111 (left to right). Pads send velocity 127.
//   - RGB LEDs: 0B <LED> <R> <G> <B>, each 0..63, up to 80 groups/message;
//     LED index = Session layout numbers, top row 104..111.
// Launchpad / Launchpad S / Launchpad Mini MK1-MK2 (Launchpad and Launchpad
// S Programmer's Reference Manuals): no SysEx for LEDs.
//   - Reset B0 00 00, X-Y layout B0 00 01.
//   - X-Y layout: note = 16*row + col, row 0 at the TOP, col 8 = the round
//     right-hand button; top row CC 104..111. Pads send velocity 127 / 0.
//   - LED colour = note-on velocity (CC value for the top row):
//     16*green + red + 12, red and green 0..3 (bits 2-3 = "copy" flags).

#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
#include <JuceHeader.h>

namespace octo::launchpad
{

enum class Model { None, ProMk3, X, MiniMk3, ProMk1, Mk2, Legacy };

inline bool isMk3Family (Model m) { return m == Model::ProMk3 || m == Model::X || m == Model::MiniMk3; }

inline uint8_t productByte (Model m)
{
    switch (m)
    {
        case Model::ProMk3:  return 0x0E;
        case Model::X:       return 0x0C;
        case Model::MiniMk3: return 0x0D;
        case Model::ProMk1:  return 0x10;
        case Model::Mk2:     return 0x18;
        case Model::Legacy:
        case Model::None:    break;
    }
    return 0x00;
}

inline const char* modelName (Model m)
{
    switch (m)
    {
        case Model::ProMk3:  return "Launchpad Pro MK3";
        case Model::X:       return "Launchpad X";
        case Model::MiniMk3: return "Launchpad Mini MK3";
        case Model::ProMk1:  return "Launchpad Pro (2015)";
        case Model::Mk2:     return "Launchpad MK2";
        case Model::Legacy:  return "Launchpad / S / Mini";
        case Model::None:    break;
    }
    return "none";
}

inline int maxSpecsPerMessage (Model m)
{
    switch (m)
    {
        case Model::ProMk3:  return 106;
        case Model::X:
        case Model::MiniMk3: return 81;
        case Model::ProMk1:  return 78;
        case Model::Mk2:     return 80;
        case Model::Legacy:
        case Model::None:    break;
    }
    return 0;
}

// Pads without dynamics:
//   - MK2 and Launchpad / S / Mini: their manuals state the pads always send
//     velocity 127.
//   - Mini [MK3]: not velocity sensitive. Novation's Launchpad comparison
//     table (novationmusic.com/launchpad, "Expressive Grid Control") lists
//     the Mini as having none, against "Velocity & Pressure Sensitive" for
//     the X and Pro MK3; its programmer's reference has no velocity-curve or
//     aftertouch command (the X's has both), and its user guide documents
//     no Velocity or Aftertouch settings page (the X's does). None of these
//     says what velocity value a Mini press carries, so it is ignored.
// Everything else passes its velocity through.
inline bool padsSendVelocity (Model m)
{
    return m != Model::Mk2 && m != Model::Legacy && m != Model::MiniMk3;
}
// Port-name detection (case-insensitive substrings; Windows wraps names as
// "MIDIIN2 (LPProMK3 MIDI)", Linux prefixes the client name).
//   MK3: "LPProMK3 MIDI", "LPX MIDI", "LPMiniMK3 MIDI"; the DAW and DIN ports
//        are rejected (the DAW port belongs to the host's own script).
//   Pro (2015): any "Launchpad Pro" port; the hub then prefers the
//        Standalone one (see preferredPortIndex).
//   MK2: "Launchpad MK2" (Live's preferences show it under that name).
//   Anything else called "Launchpad" (Launchpad, Launchpad S, Launchpad
//   Mini MK1/MK2) speaks the original protocol, so they need no telling apart.
inline Model modelForPortName (const juce::String& name)
{
    const auto n = name.toLowerCase();
    const bool mk3 = n.contains ("lppromk3") || n.contains ("lpminimk3") || n.contains ("lpx")
                  || n.contains ("pro mk3") || n.contains ("mini mk3") || n.contains ("launchpad x");
    if (mk3)
    {
        if (n.contains ("daw") || n.contains ("din") || ! n.contains ("midi")) return Model::None;
        if (n.contains ("lppromk3") || n.contains ("pro mk3"))   return Model::ProMk3;
        if (n.contains ("lpminimk3") || n.contains ("mini mk3")) return Model::MiniMk3;
        return Model::X;
    }
    if (! n.contains ("launchpad")) return Model::None;
    if (n.contains ("launchpad pro") || n.contains ("launchpad_pro")) return Model::ProMk1;
    if (n.contains ("mk2") && ! n.contains ("mini"))                  return Model::Mk2;
    return Model::Legacy;
}

// Which of several ports with the same model to drive. The 2015 Pro exposes
// three pairs (Live, Standalone, MIDI jack) and its Programmer layout lives
// on the second: take the one named Standalone, else the second listed.
// Every other model: the first.
inline int preferredPortIndex (Model m, const juce::StringArray& namesOfThatModel)
{
    if (namesOfThatModel.isEmpty()) return -1;
    if (m != Model::ProMk1) return 0;
    for (int i = 0; i < namesOfThatModel.size(); ++i)
        if (namesOfThatModel[i].containsIgnoreCase ("standalone")) return i;
    return namesOfThatModel.size() >= 2 ? 1 : 0;
}

// ---- Surface geometry ------------------------------------------------------
// LED / control ids use the programmer-layout numbering throughout, because
// the device uses one number for a control whether it sends a note or a CC.

inline int padId (int row, int col)  { return (row + 1) * 10 + (col + 1); }   // row 0 = bottom
inline bool isGridPad (int id)       { const int r = id / 10, c = id % 10; return r >= 1 && r <= 8 && c >= 1 && c <= 8; }
inline int padRow (int id)           { return id / 10 - 1; }
inline int padCol (int id)           { return id % 10 - 1; }
inline int rightColumnId (int row)   { return (row + 1) * 10 + 9; }             // row 0 = bottom (CC 19)
inline int topRowId (int col)        { return 91 + col; }
constexpr int kLogoId = 99;
constexpr int kNumIds = 110;   // ids 0..109 cover every LED on every model

// ---- Messages --------------------------------------------------------------

inline std::vector<uint8_t> header (Model m)
{
    return { 0xF0, 0x00, 0x20, 0x29, 0x02, productByte (m) };
}

inline std::vector<uint8_t> programmerModeSysex (Model m, bool programmer)
{
    auto v = header (m);
    v.push_back (0x0E);
    v.push_back (programmer ? 0x01 : 0x00);
    v.push_back (0xF7);
    return v;
}

struct Rgb
{
    uint8_t r = 0, g = 0, b = 0;   // 0..127 each
    bool operator== (const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!= (const Rgb& o) const { return ! (*this == o); }
};

// 8-bit ARGB to the device's 7-bit channels, scaled by brightness 0..1.
inline Rgb rgbFromARGB (juce::uint32 argb, float brightness = 1.0f)
{
    const float k = juce::jlimit (0.0f, 1.0f, brightness) * (127.0f / 255.0f);
    auto ch = [k] (juce::uint32 v) { return (uint8_t) juce::jlimit (0, 127, (int) std::lround ((float) (v & 0xFF) * k)); };
    return { ch (argb >> 16), ch (argb >> 8), ch (argb) };
}

inline Rgb mix (Rgb a, Rgb b, float t)
{
    auto l = [t] (uint8_t x, uint8_t y) { return (uint8_t) juce::jlimit (0, 127, (int) std::lround (x + (y - x) * t)); };
    return { l (a.r, b.r), l (a.g, b.g), l (a.b, b.b) };
}

using Frame = std::array<Rgb, kNumIds>;

// One or more LED SysEx messages lighting every id whose colour differs
// between `previous` and `next` (all of them when `force`). Split to the
// model's per-message limit. Ids that do not exist on the device are skipped
// by the caller putting black there, which the diff then never sends.
inline std::vector<std::vector<uint8_t>> ledUpdateSysex (Model m, const Frame& previous,
                                                        const Frame& next, bool force)
{
    std::vector<std::vector<uint8_t>> out;
    std::vector<uint8_t> cur;
    int specs = 0;
    const int maxSpecs = maxSpecsPerMessage (m);
    auto flush = [&]
    {
        if (specs == 0) return;
        cur.push_back (0xF7);
        out.push_back (std::move (cur));
        cur.clear();
        specs = 0;
    };
    for (int id = 0; id < kNumIds; ++id)
    {
        if (! force && previous[(size_t) id] == next[(size_t) id]) continue;
        if (specs == 0) { cur = header (m); cur.push_back (0x03); }
        const auto& c = next[(size_t) id];
        cur.insert (cur.end(), { (uint8_t) 0x03, (uint8_t) id, (uint8_t) (c.r & 0x7F),
                                 (uint8_t) (c.g & 0x7F), (uint8_t) (c.b & 0x7F) });
        if (++specs == maxSpecs) flush();
    }
    flush();
    return out;
}

// Which ids physically exist on a model (so a full refresh does not address
// LEDs a smaller device lacks, and the renderer blacks out the rest).
inline bool idExists (Model m, int id)
{
    if (m == Model::None) return false;
    if (isGridPad (id)) return true;
    if (id % 10 == 9 && id / 10 >= 1 && id / 10 <= 8) return true;   // right column
    if (id >= 91 && id <= 98) return true;                            // top row
    const bool leftColumn = id % 10 == 0 && id / 10 >= 1 && id / 10 <= 8;
    switch (m)
    {
        case Model::X:
        case Model::MiniMk3: return id == 99;                                        // logo
        case Model::ProMk3:  return id == 99 || id == 90 || leftColumn
                                    || (id >= 101 && id <= 108) || (id >= 1 && id <= 8);
        case Model::ProMk1:  return id == 99 || leftColumn || (id >= 1 && id <= 8);  // 99 = side LED
        case Model::Mk2:
        case Model::Legacy:
        case Model::None:    break;
    }
    return false;
}

// ---- Wire numbering for the older families ---------------------------------

// Launchpad / S / Mini X-Y layout: row 0 at the TOP, column 8 = round button.
inline int legacyNoteForId (int id)
{
    const int row = id / 10 - 1, col = id % 10 - 1;   // row 0 = bottom here
    if (row < 0 || row > 7) return -1;
    if (col >= 0 && col <= 7) return (7 - row) * 16 + col;
    if (col == 8)             return (7 - row) * 16 + 8;
    return -1;
}

// Internal id for an incoming message, or -1 if it is not a surface control.
inline int idFromWire (Model m, bool isController, int number)
{
    if (number < 0 || number > 127) return -1;
    switch (m)
    {
        case Model::Mk2:
            if (isController) return (number >= 104 && number <= 111) ? 91 + (number - 104) : -1;
            return (number / 10 >= 1 && number / 10 <= 8 && number % 10 >= 1 && number % 10 <= 9) ? number : -1;
        case Model::Legacy:
        {
            if (isController) return (number >= 104 && number <= 111) ? 91 + (number - 104) : -1;
            const int row = number / 16, col = number % 16;   // row 0 = top
            if (row > 7 || col > 8) return -1;
            return (8 - row) * 10 + (col + 1);
        }
        case Model::ProMk3:
        case Model::X:
        case Model::MiniMk3:
        case Model::ProMk1:
            return number < kNumIds ? number : -1;
        case Model::None:
            break;
    }
    return -1;
}

// Launchpad / S colour byte: 16*green + red + 12 (copy flags set, so the
// write is shown at once in the default single-buffer mode). Blue has no
// LED, so it is folded half into each of red and green; the quantiser keeps
// dim tails visible at level 1 while near-black backgrounds stay dark.
inline uint8_t legacyColourByte (Rgb c)
{
    auto level = [] (int v)
    {
        if (v < 12) return 0;
        if (v < 50) return 1;
        if (v < 95) return 2;
        return 3;
    };
    const int r = level (juce::jmin (127, c.r + c.b / 2));
    const int g = level (juce::jmin (127, c.g + c.b / 2));
    return (uint8_t) (16 * g + r + 12);
}

// Messages that take the device over (and give it back). Each entry is one
// raw MIDI message: SysEx including F0 .. F7, or a 3-byte short message.
using RawMessages = std::vector<std::vector<uint8_t>>;

inline RawMessages openMessages (Model m)
{
    switch (m)
    {
        case Model::ProMk3:
        case Model::X:
        case Model::MiniMk3: return { programmerModeSysex (m, true) };
        case Model::ProMk1:  { auto v = header (m); v.insert (v.end(), { 0x2C, 0x03, 0xF7 }); return { v }; }   // Programmer layout
        case Model::Mk2:     { auto v = header (m); v.insert (v.end(), { 0x22, 0x00, 0xF7 }); return { v }; }   // Session layout
        case Model::Legacy:  return { { 0xB0, 0x00, 0x00 }, { 0xB0, 0x00, 0x01 } };                            // reset, X-Y layout
        case Model::None:    break;
    }
    return {};
}

inline RawMessages closeMessages (Model m)
{
    switch (m)
    {
        case Model::ProMk3:
        case Model::X:
        case Model::MiniMk3: return { programmerModeSysex (m, false) };   // Live mode redraws its own LEDs
        case Model::ProMk1:
        {
            auto clear = header (m);  clear.insert (clear.end(), { 0x0E, 0x00, 0xF7 });   // all LEDs off
            auto note  = header (m);  note.insert (note.end(),   { 0x2C, 0x00, 0xF7 });   // Note layout
            return { clear, note };
        }
        case Model::Mk2:     { auto v = header (m); v.insert (v.end(), { 0x0E, 0x00, 0xF7 }); return { v }; }   // all LEDs off
        case Model::Legacy:  return { { 0xB0, 0x00, 0x00 } };                                                  // reset
        case Model::None:    break;
    }
    return {};
}

// Pro (2015) and MK2 RGB SysEx: 0B then <LED> <R> <G> <B> groups, 0..63.
inline RawMessages ledUpdateRgb63 (Model m, const Frame& previous, const Frame& next, bool force)
{
    RawMessages out;
    std::vector<uint8_t> cur;
    int groups = 0;
    const int maxGroups = maxSpecsPerMessage (m);
    auto flush = [&]
    {
        if (groups == 0) return;
        cur.push_back (0xF7);
        out.push_back (std::move (cur));
        cur.clear();
        groups = 0;
    };
    auto to63 = [] (uint8_t v) { return (uint8_t) juce::jlimit (0, 63, ((int) (v & 0x7F) * 63 + 63) / 127); };
    for (int id = 0; id < kNumIds; ++id)
    {
        if (! idExists (m, id)) continue;
        if (! force && previous[(size_t) id] == next[(size_t) id]) continue;
        const int led = (m == Model::Mk2 && id >= 91 && id <= 98) ? 104 + (id - 91) : id;
        if (groups == 0) { cur = header (m); cur.push_back (0x0B); }
        const auto& c = next[(size_t) id];
        cur.insert (cur.end(), { (uint8_t) led, to63 (c.r), to63 (c.g), to63 (c.b) });
        if (++groups == maxGroups) flush();
    }
    flush();
    return out;
}

// Launchpad / S / Mini: one note-on (grid, right column) or CC (top row)
// per changed LED, on channel 1.
inline RawMessages ledUpdateLegacy (const Frame& previous, const Frame& next, bool force)
{
    RawMessages out;
    for (int id = 0; id < kNumIds; ++id)
    {
        if (! idExists (Model::Legacy, id)) continue;
        const auto byte = legacyColourByte (next[(size_t) id]);
        if (! force && legacyColourByte (previous[(size_t) id]) == byte) continue;
        if (id >= 91 && id <= 98) out.push_back ({ 0xB0, (uint8_t) (104 + (id - 91)), byte });
        else if (const int note = legacyNoteForId (id); note >= 0) out.push_back ({ 0x90, (uint8_t) note, byte });
    }
    return out;
}

// Everything needed to turn `previous` into `next` on the device.
inline RawMessages ledUpdateMessages (Model m, const Frame& previous, const Frame& next, bool force)
{
    switch (m)
    {
        case Model::ProMk3:
        case Model::X:
        case Model::MiniMk3: return ledUpdateSysex (m, previous, next, force);
        case Model::ProMk1:
        case Model::Mk2:     return ledUpdateRgb63 (m, previous, next, force);
        case Model::Legacy:  return ledUpdateLegacy (previous, next, force);
        case Model::None:    break;
    }
    return {};
}

} // namespace octo::launchpad
