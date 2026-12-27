// Kits, in slopfactory-core's portable format (docs/KITS.md there): a zip with the sounds in it and a manifest.
// The Breakery and DOWNBEAT read what this writes, and the other way round. What only Octo Punch understands is kept
// under "octo-punch" in each instrument, where the others leave it alone. A DAW project holds the same thing.
//
// The format's one rule for everybody: whatever a kit holds that you can't play, you keep, and write back. Instruments
// with no arm here become spares, and what other applications noted down about a kit, an instrument or a sample stays put.
#pragma once
#include "Sample.h"

namespace octo
{
using Values = std::map<juce::String, double>;      // parameter, without the arm's prefix, and its plain value

// Part of a kit that no arm is playing: an instrument from somebody else, or sounds put to one side in the builder.
struct Spare { juce::var instrument; Takes::Ptr takes; juce::String name() const; };

// What came with a kit besides its sounds and settings. Never changed once made; a new one takes its place.
struct Baggage
{
    juce::String description;
    juce::var ext;                              // the kit's own, from other applications
    std::array<juce::var, kDrums> from;          // the instrument in the file that each arm was given
    std::vector<Spare> spares;
};

struct Kit
{
    struct Slot { Takes::Ptr takes; Values values; };
    juce::String name;
    std::array<Slot, kDrums> slots;
    Values values;                  // the macros
    std::shared_ptr<const Baggage> baggage;     // may be null
    juce::var project;              // only in a DAW project: notes, outputs and so on
    bool ours = false;              // written by Octo Punch, so the values mean something
};

struct KitFile
{
    static constexpr const char* kEnding = ".kit.zip";
    static constexpr const char* kOpens = "*.zip;*.breakery-kit";      // the second is what The Breakery's first release wrote
    static bool looksLikeOne (const juce::File& f) { return f.hasFileExtension ("zip;breakery-kit"); }
    static constexpr juce::int64 kMostInProject = 128 << 20;    // past this, a project points at the files instead of holding them

    static bool write (const Kit&, bool forProject, juce::MemoryBlock& out, juce::String& why);
    static std::unique_ptr<Kit> read (const void* data, size_t size, bool forProject, juce::String& why);
    static juce::String roleName (const juce::String& role);   // slopfactory-core's label for it: "GHOST SNARE"
    static juce::String tidyName (const juce::String&);        // 1 to 64 characters, safe in a file name; may come back empty
};
} // namespace octo
