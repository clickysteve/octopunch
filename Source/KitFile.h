// Kits, in slopfactory-core's portable format (docs/KITS.md there): a zip with the sounds in it and a manifest.
// The Breakery and DOWNBEAT read what this writes, and the other way round. What only Octo Punch understands is kept
// under "octo-punch" in each instrument, where the others leave it alone. A DAW project holds the same thing.
#pragma once
#include "Sample.h"

namespace octo
{
using Values = std::map<juce::String, double>;      // parameter, without the arm's prefix, and its plain value

struct Kit
{
    struct Slot { Takes::Ptr takes; Values values; };
    juce::String name;
    std::array<Slot, kArms> slots;
    Values values;                  // the macros
    juce::var project;              // only in a DAW project: notes, outputs and so on
    bool ours = false;              // written by Octo Punch, so the values mean something
};

struct KitFile
{
    static constexpr const char* kEnding = ".kit.zip";
    static constexpr juce::int64 kMostInProject = 128 << 20;    // past this, a project points at the files instead of holding them

    static bool write (const Kit&, bool forProject, juce::MemoryBlock& out, juce::String& why);
    static std::unique_ptr<Kit> read (const void* data, size_t size, bool forProject, juce::String& why);
    static juce::String tidyName (const juce::String&);        // 1 to 64 characters, safe in a file name; may come back empty
};
} // namespace octo
