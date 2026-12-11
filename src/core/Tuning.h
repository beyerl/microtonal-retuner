#pragma once

#include <array>
#include <string>
#include <vector>

namespace mt
{

/** Offsets in cents for the 12 scale slots, relative to 12-TET.
    Slot i means "i semitones above the root". */
using Offsets = std::array<double, 12>;

constexpr double kMinOffset = -100.0;
constexpr double kMaxOffset = 100.0;

struct Preset
{
    std::string group;  // e.g. "Makam / Maqam"
    std::string name;   // UTF-8
    std::string info;   // short description, traditional root, source of values
    Offsets offsets {};
};

/** All factory presets, ordered by group. Index 0 is always 12-TET (all zero). */
const std::vector<Preset>& factoryPresets();

/** Group names in display order. */
std::vector<std::string> presetGroups();

/** Offset (cents) that applies to a MIDI note, given slot offsets and a root pitch class (0 = C). */
double offsetForNote (const Offsets& offsets, int rootPitchClass, int midiNote);

/** Note name for a pitch class, e.g. 3 -> "Eb". */
const char* pitchClassName (int pitchClass);

/** Helpers used to build presets; exposed for tests. */
namespace build
{
    double ratioToCents (double ratio);
    Offsets fromAbsolute (const std::array<double, 12>& centsAboveRoot);
    Offsets fromSparse (const std::vector<std::pair<int, double>>& slotCents);
    Offsets fromCommas53 (const std::vector<std::pair<int, int>>& slotCommas);
    Offsets fromRatios (const std::array<double, 12>& ratios);
    Offsets fromSparseRatios (const std::vector<std::pair<int, double>>& slotRatios);
    /** Open chain of 12 equal fifths starting `lowest` fifths below the root (e.g. -3 = Eb..G#). */
    Offsets fromFifthChain (double fifthCents, int lowest);
    /** Closed circle of fifths C-G, G-D, ... F-C; narrowing[i] = cents by which fifth i is narrower than pure. */
    Offsets fromCircle (const std::array<double, 12>& narrowing);

    extern const double pureFifth;
    extern const double pythagoreanComma;
    extern const double syntonicComma;
}

} // namespace mt
