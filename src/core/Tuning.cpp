#include "Tuning.h"

#include <cmath>

namespace mt
{

namespace build
{
const double pureFifth = 1200.0 * std::log2 (1.5);
const double pythagoreanComma = 12.0 * pureFifth - 8400.0;            // ~23.46 cents
const double syntonicComma = 1200.0 * std::log2 (81.0 / 80.0);         // ~21.51 cents

static double wrapOctave (double cents)
{
    double c = std::fmod (cents, 1200.0);
    if (c < 0.0)
        c += 1200.0;
    return c;
}

double ratioToCents (double ratio) { return 1200.0 * std::log2 (ratio); }

Offsets fromAbsolute (const std::array<double, 12>& centsAboveRoot)
{
    Offsets o {};
    for (int i = 0; i < 12; ++i)
        o[(size_t) i] = centsAboveRoot[(size_t) i] - 100.0 * i;
    return o;
}

Offsets fromSparse (const std::vector<std::pair<int, double>>& slotCents)
{
    Offsets o {};
    for (const auto& [slot, cents] : slotCents)
        o[(size_t) slot] = cents - 100.0 * slot;
    return o;
}

Offsets fromCommas53 (const std::vector<std::pair<int, int>>& slotCommas)
{
    std::vector<std::pair<int, double>> s;
    for (const auto& [slot, commas] : slotCommas)
        s.emplace_back (slot, commas * 1200.0 / 53.0);
    return fromSparse (s);
}

Offsets fromRatios (const std::array<double, 12>& ratios)
{
    std::array<double, 12> c {};
    for (size_t i = 0; i < 12; ++i)
        c[i] = ratioToCents (ratios[i]);
    return fromAbsolute (c);
}

Offsets fromSparseRatios (const std::vector<std::pair<int, double>>& slotRatios)
{
    std::vector<std::pair<int, double>> s;
    for (const auto& [slot, ratio] : slotRatios)
        s.emplace_back (slot, ratioToCents (ratio));
    return fromSparse (s);
}

Offsets fromFifthChain (double fifthCents, int lowest)
{
    std::array<double, 12> c {};
    for (int k = lowest; k < lowest + 12; ++k)
    {
        const int pc = ((7 * k) % 12 + 12) % 12;
        c[(size_t) pc] = wrapOctave (k * fifthCents);
    }
    return fromAbsolute (c);
}

Offsets fromCircle (const std::array<double, 12>& narrowing)
{
    std::array<double, 12> c {};
    double pos = 0.0;
    int pc = 0;
    for (size_t i = 0; i < 11; ++i)
    {
        pos += pureFifth - narrowing[i];
        pc = (pc + 7) % 12;
        c[(size_t) pc] = wrapOctave (pos);
    }
    return fromAbsolute (c);
}
} // namespace build

static std::vector<Preset> makePresets()
{
    using namespace build;

    const std::string basic = "Basic";
    const std::string makam = "Makam / Maqam";
    const std::string historic = "Historic tunings";
    const std::string gamelan = "Gamelan";
    const std::string world = "World traditions";

    const double q = pythagoreanComma / 4.0;   // Werckmeister
    const double s6 = pythagoreanComma / 6.0;  // Vallotti / Young
    const double k4 = syntonicComma / 4.0;     // Kirnberger III
    const double schisma = pythagoreanComma - syntonicComma;

    std::vector<Preset> p;

    p.push_back ({ basic, "12-TET (reset)", "Standard equal temperament: every slider at 0 cents.", {} });

    // ---- Arabic maqamat, 24-tone equal temperament (quarter tones = 50 cents) ----
    // Half-flat notes sit on the slot of the natural note they flatten (E half-flat -> the E key).
    p.push_back ({ makam, "Rast (Arabic)",
                   "C D Eh F G A Bh C, 24-TET quarter tones (h = half-flat). Traditional root: C. Bb slot = descending form.",
                   fromSparse ({ { 0, 0 }, { 2, 200 }, { 4, 350 }, { 5, 500 }, { 7, 700 }, { 9, 900 }, { 10, 1000 }, { 11, 1050 } }) });
    p.push_back ({ makam, "Bayati (Arabic)",
                   "D Eh F G A Bb C D, 24-TET (h = half-flat). Traditional root: D.",
                   fromSparse ({ { 0, 0 }, { 2, 150 }, { 3, 300 }, { 5, 500 }, { 7, 700 }, { 8, 800 }, { 10, 1000 } }) });
    p.push_back ({ makam, "Saba (Arabic)",
                   "D Eh F Gb A Bb C, 24-TET. Traditional root: D.",
                   fromSparse ({ { 0, 0 }, { 2, 150 }, { 3, 300 }, { 4, 400 }, { 7, 700 }, { 8, 800 }, { 10, 1000 } }) });
    p.push_back ({ makam, "Sikah (Arabic)",
                   "Eh F G A Bh C D, 24-TET, intervals from the half-flat root. Traditional root: E half-flat.",
                   fromSparse ({ { 0, 0 }, { 1, 150 }, { 3, 350 }, { 5, 550 }, { 7, 700 }, { 8, 850 }, { 10, 1050 } }) });
    p.push_back ({ makam, "Huzam (Arabic)",
                   "Eh F G Ab B C D, 24-TET, intervals from the half-flat root. Traditional root: E half-flat.",
                   fromSparse ({ { 0, 0 }, { 1, 150 }, { 3, 350 }, { 4, 450 }, { 7, 750 }, { 8, 850 }, { 10, 1050 } }) });
    p.push_back ({ makam, "Suznak (Arabic)",
                   "C D Eh F G Ab B C (Rast + Hijaz on G), 24-TET. Traditional root: C.",
                   fromSparse ({ { 0, 0 }, { 2, 200 }, { 4, 350 }, { 5, 500 }, { 7, 700 }, { 8, 800 }, { 11, 1100 } }) });

    // ---- Turkish makamlar, Arel-Ezgi-Uzdilek theory, 53 Holdrian commas per octave ----
    p.push_back ({ makam, "Rast (Turkish AEU)",
                   "Rast tetrachord + Rast pentachord, 53-comma values (9-8-5-9-9-8-5). Traditional root: Rast (written G). Bb slot = Acem (descending).",
                   fromCommas53 ({ { 0, 0 }, { 2, 9 }, { 4, 17 }, { 5, 22 }, { 7, 31 }, { 9, 40 }, { 10, 44 }, { 11, 48 } }) });
    p.push_back ({ makam, "U\xc5\x9f\xc5\x9f" "ak (Turkish AEU)",
                   "U\xc5\x9f\xc5\x9f" "ak tetrachord + Buselik pentachord, 53-comma values (8-5-9-9-4-9-9). Traditional root: D\xc3\xbcgah (written A).",
                   fromCommas53 ({ { 0, 0 }, { 2, 8 }, { 3, 13 }, { 5, 22 }, { 7, 31 }, { 8, 35 }, { 10, 44 } }) });
    p.push_back ({ makam, "H\xc3\xbcseyni (Turkish AEU)",
                   "U\xc5\x9f\xc5\x9f" "ak tetrachord + H\xc3\xbcseyni pentachord, 53-comma values (8-5-9-9-8-5-9). Traditional root: D\xc3\xbcgah (written A).",
                   fromCommas53 ({ { 0, 0 }, { 2, 8 }, { 3, 13 }, { 5, 22 }, { 7, 31 }, { 9, 39 }, { 10, 44 } }) });
    p.push_back ({ makam, "Hicaz / Hijaz (Turkish AEU)",
                   "Hicaz tetrachord + Rast pentachord, 53-comma values (5-12-5-9-8-5-9). Traditional root: D\xc3\xbcgah (written A); Arabic Hijaz is usually played on D.",
                   fromCommas53 ({ { 0, 0 }, { 1, 5 }, { 4, 17 }, { 5, 22 }, { 7, 31 }, { 9, 39 }, { 10, 44 } }) });
    p.push_back ({ makam, "Karc\xc4\xb1\xc4\x9f" "ar (Turkish AEU)",
                   "U\xc5\x9f\xc5\x9f" "ak tetrachord + Hicaz pentachord, 53-comma values (8-5-9-5-12-5-9). Traditional root: D\xc3\xbcgah (written A).",
                   fromCommas53 ({ { 0, 0 }, { 2, 8 }, { 3, 13 }, { 5, 22 }, { 6, 27 }, { 9, 39 }, { 10, 44 } }) });
    p.push_back ({ makam, "K\xc3\xbcrdi (Turkish AEU)",
                   "K\xc3\xbcrdi tetrachord + Buselik pentachord, 53-comma values (4-9-9-9-4-9-9). Traditional root: D\xc3\xbcgah (written A).",
                   fromCommas53 ({ { 0, 0 }, { 1, 4 }, { 3, 13 }, { 5, 22 }, { 7, 31 }, { 8, 35 }, { 10, 44 } }) });
    p.push_back ({ makam, "Nihavend (Turkish AEU)",
                   "Buselik pentachord + Hicaz tetrachord, 53-comma values (9-4-9-9-4-13-5). Traditional root: Rast (written G).",
                   fromCommas53 ({ { 0, 0 }, { 2, 9 }, { 3, 13 }, { 5, 22 }, { 7, 31 }, { 8, 35 }, { 11, 48 } }) });

    // ---- Historic European temperaments (computed from their fifths) ----
    p.push_back ({ historic, "Pythagorean (Eb-G#)",
                   "Eleven pure 3:2 fifths from Eb to G#; the wolf fifth falls between G# and Eb.",
                   fromFifthChain (pureFifth, -3) });
    p.push_back ({ historic, "1/4-comma meantone",
                   "Fifths narrowed by 1/4 syntonic comma, pure major thirds. Chain Eb-G#. Renaissance / early Baroque.",
                   fromFifthChain (pureFifth - syntonicComma / 4.0, -3) });
    p.push_back ({ historic, "1/6-comma meantone",
                   "Fifths narrowed by 1/6 syntonic comma. Chain Eb-G#. Common in 18th-century organs.",
                   fromFifthChain (pureFifth - syntonicComma / 6.0, -3) });
    p.push_back ({ historic, "Werckmeister III",
                   "Andreas Werckmeister (1691): C-G-D-A and B-F# narrowed by 1/4 Pythagorean comma, other fifths pure.",
                   fromCircle ({ q, q, q, 0, 0, q, 0, 0, 0, 0, 0, 0 }) });
    p.push_back ({ historic, "Kirnberger III",
                   "Johann Philipp Kirnberger (1779): C-G-D-A-E narrowed by 1/4 syntonic comma, F#-C# by a schisma, others pure.",
                   fromCircle ({ k4, k4, k4, k4, 0, 0, schisma, 0, 0, 0, 0, 0 }) });
    p.push_back ({ historic, "Vallotti",
                   "Francesco Vallotti: F-C-G-D-A-E-B narrowed by 1/6 Pythagorean comma, other fifths pure.",
                   fromCircle ({ s6, s6, s6, s6, s6, 0, 0, 0, 0, 0, 0, s6 }) });
    p.push_back ({ historic, "Young II",
                   "Thomas Young (1800): C-G-D-A-E-B-F# narrowed by 1/6 Pythagorean comma, other fifths pure.",
                   fromCircle ({ s6, s6, s6, s6, s6, s6, 0, 0, 0, 0, 0, 0 }) });
    p.push_back ({ historic, "Just intonation (5-limit)",
                   "1/1 16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 9/5 15/8. Pure in the root key only.",
                   fromRatios ({ 1.0, 16.0 / 15, 9.0 / 8, 6.0 / 5, 5.0 / 4, 4.0 / 3, 45.0 / 32, 3.0 / 2, 8.0 / 5, 5.0 / 3, 9.0 / 5, 15.0 / 8 }) });

    // ---- Gamelan. Every gamelan is tuned individually; these are representative values. ----
    p.push_back ({ gamelan, "Slendro (equal 5-tone)",
                   "Idealised slendro: five equal steps of 240 cents. Uses the C D F G Bb keys.",
                   fromSparse ({ { 0, 0 }, { 2, 240 }, { 5, 480 }, { 7, 720 }, { 10, 960 } }) });
    p.push_back ({ gamelan, "Slendro (Javanese, approx.)",
                   "Uneven slendro steps of roughly 230-245 cents, typical of Javanese sets. Uses C D F G Bb. Approximate.",
                   fromSparse ({ { 0, 0 }, { 2, 231 }, { 5, 474 }, { 7, 717 }, { 10, 955 } }) });
    p.push_back ({ gamelan, "Pelog (Javanese, approx.)",
                   "Seven-tone pelog, approximate representative values. Keys C C# Eb F G Ab A = pelog 1-7.",
                   fromSparse ({ { 0, 0 }, { 1, 120 }, { 3, 270 }, { 5, 540 }, { 7, 670 }, { 8, 785 }, { 9, 950 } }) });
    p.push_back ({ gamelan, "Pelog (9-EDO model)",
                   "Pelog modelled as steps 0 1 2 4 5 6 7 of 9-tone equal temperament (133.3 cents). Keys C C# Eb F G Ab A.",
                   fromSparse ({ { 0, 0 }, { 1, 1200.0 / 9 }, { 3, 2400.0 / 9 }, { 5, 4800.0 / 9 }, { 7, 6000.0 / 9 }, { 8, 7200.0 / 9 }, { 9, 8400.0 / 9 } }) });
    p.push_back ({ gamelan, "Selisir (Balinese, approx.)",
                   "Five-tone pelog selisir as used in gong kebyar (pelog tones 1 2 3 5 6). Keys C C# Eb G Ab. Approximate.",
                   fromSparse ({ { 0, 0 }, { 1, 120 }, { 3, 270 }, { 7, 670 }, { 8, 785 } }) });

    // ---- Other traditions ----
    p.push_back ({ world, "Shur (Persian)",
                   "Dastgah Shur with Vaziri quarter tones (koron = -50 cents): G Ak Bb C D Eb F. Traditional root: G.",
                   fromSparse ({ { 0, 0 }, { 2, 150 }, { 3, 300 }, { 5, 500 }, { 7, 700 }, { 8, 800 }, { 10, 1000 } }) });
    p.push_back ({ world, "Homayun (Persian)",
                   "Dastgah Homayun, Vaziri quarter tones: G Ak B C D Eb F. Traditional root: G.",
                   fromSparse ({ { 0, 0 }, { 2, 150 }, { 4, 400 }, { 5, 500 }, { 7, 700 }, { 8, 800 }, { 10, 1000 } }) });
    p.push_back ({ world, "Chahargah (Persian)",
                   "Dastgah Chahargah, Vaziri quarter tones: C Dk E F G Ak B. Traditional root: C.",
                   fromSparse ({ { 0, 0 }, { 2, 150 }, { 4, 400 }, { 5, 500 }, { 7, 700 }, { 9, 850 }, { 11, 1100 } }) });
    p.push_back ({ world, "Thai (7-tone equal)",
                   "Classical Thai tuning modelled as 7 equal steps of 171.4 cents. Keys C D Eb F G A Bb.",
                   fromSparse ({ { 0, 0 }, { 2, 1200.0 / 7 }, { 3, 2400.0 / 7 }, { 5, 3600.0 / 7 }, { 7, 4800.0 / 7 }, { 9, 6000.0 / 7 }, { 10, 7200.0 / 7 } }) });
    p.push_back ({ world, "Chinese pentatonic (Pythagorean)",
                   "Gong mode generated from pure fifths (sanfen sunyi): 1/1 9/8 81/64 3/2 27/16. Keys C D E G A.",
                   fromSparseRatios ({ { 0, 1.0 }, { 2, 9.0 / 8 }, { 4, 81.0 / 64 }, { 7, 3.0 / 2 }, { 9, 27.0 / 16 } }) });
    p.push_back ({ world, "Raga Bhairav (just)",
                   "Hindustani Bhairav thaat in just intonation: S r G m P d N = 1/1 16/15 5/4 4/3 3/2 8/5 15/8.",
                   fromSparseRatios ({ { 0, 1.0 }, { 1, 16.0 / 15 }, { 4, 5.0 / 4 }, { 5, 4.0 / 3 }, { 7, 3.0 / 2 }, { 8, 8.0 / 5 }, { 11, 15.0 / 8 } }) });
    p.push_back ({ world, "Blues (7-limit just)",
                   "Blue notes from the harmonic series: minor third 7/6, harmonic seventh 7/4, plus 5/4 4/3 3/2 5/3.",
                   fromSparseRatios ({ { 0, 1.0 }, { 3, 7.0 / 6 }, { 4, 5.0 / 4 }, { 5, 4.0 / 3 }, { 7, 3.0 / 2 }, { 9, 5.0 / 3 }, { 10, 7.0 / 4 } }) });

    return p;
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets = makePresets();
    return presets;
}

std::vector<std::string> presetGroups()
{
    std::vector<std::string> groups;
    for (const auto& p : factoryPresets())
    {
        bool found = false;
        for (const auto& g : groups)
            found = found || g == p.group;
        if (! found)
            groups.push_back (p.group);
    }
    return groups;
}

double offsetForNote (const Offsets& offsets, int rootPitchClass, int midiNote)
{
    const int slot = ((midiNote - rootPitchClass) % 12 + 12) % 12;
    return offsets[(size_t) slot];
}

const char* pitchClassName (int pitchClass)
{
    static const char* names[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return names[((pitchClass % 12) + 12) % 12];
}

} // namespace mt
