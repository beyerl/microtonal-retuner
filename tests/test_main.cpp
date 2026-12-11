// Dependency-free unit tests for the tuning tables and the retuning engine.

#include "RetuneEngine.h"
#include "Tuning.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        ++checks;                                                                   \
        if (! (cond)) {                                                             \
            ++failures;                                                             \
            std::printf ("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
        }                                                                           \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                       \
    do {                                                                            \
        ++checks;                                                                   \
        const double va = (a), vb = (b);                                            \
        if (std::fabs (va - vb) > (tol)) {                                          \
            ++failures;                                                             \
            std::printf ("FAIL %s:%d: %s = %f, expected %f\n", __FILE__, __LINE__,  \
                         #a, va, vb);                                               \
        }                                                                           \
    } while (0)

struct Msg { int status, d1, d2; };

struct Recorder : mt::MidiSink
{
    std::vector<Msg> msgs;
    void send (uint8_t s, uint8_t a, uint8_t b) override { msgs.push_back ({ s, a, b }); }
    void clear() { msgs.clear(); }
    std::vector<Msg> ofType (int type) const
    {
        std::vector<Msg> r;
        for (const auto& m : msgs)
            if ((m.status & 0xF0) == type)
                r.push_back (m);
        return r;
    }
};

static const mt::Preset& preset (const std::string& name)
{
    for (const auto& p : mt::factoryPresets())
        if (p.name == name)
            return p;
    std::printf ("missing preset %s\n", name.c_str());
    std::abort();
}

static void on (mt::RetuneEngine& e, Recorder& r, int note, int vel = 100, int ch = 0)
{
    const uint8_t m[3] = { (uint8_t) (0x90 | ch), (uint8_t) note, (uint8_t) vel };
    e.process (m, 3, r);
}

static void off (mt::RetuneEngine& e, Recorder& r, int note, int ch = 0)
{
    const uint8_t m[3] = { (uint8_t) (0x80 | ch), (uint8_t) note, 0 };
    e.process (m, 3, r);
}

static int bendValue (const Msg& m) { return m.d1 | (m.d2 << 7); }

static void testPresets()
{
    const auto& all = mt::factoryPresets();
    CHECK (all.size() >= 30);
    CHECK (all.front().name == "12-TET (reset)");

    std::set<std::string> names;
    for (const auto& p : all)
    {
        CHECK (names.insert (p.name).second);
        CHECK (! p.info.empty());
        CHECK_NEAR (p.offsets[0], 0.0, 1e-9);   // root is never moved
        for (double o : p.offsets)
        {
            CHECK (o >= mt::kMinOffset && o <= mt::kMaxOffset);
            CHECK (std::isfinite (o));
        }
    }

    const auto groups = mt::presetGroups();
    CHECK (groups.size() == 5);
    for (const char* g : { "Makam / Maqam", "Historic tunings", "Gamelan", "World traditions" })
    {
        int count = 0;
        for (const auto& p : all)
            count += p.group == g ? 1 : 0;
        CHECK (count >= 5);
    }
}

static void testTuningValues()
{
    // Known reference values (cents deviation from 12-TET).
    const auto& pyth = preset ("Pythagorean (Eb-G#)").offsets;
    CHECK_NEAR (pyth[7], 1.955, 0.01);    // G
    CHECK_NEAR (pyth[4], 7.82, 0.01);     // E (ditone 81/64)
    CHECK_NEAR (pyth[3], -5.865, 0.01);   // Eb
    CHECK_NEAR (pyth[8], 15.64, 0.01);    // G#

    const auto& mean = preset ("1/4-comma meantone").offsets;
    CHECK_NEAR (mean[4], -13.686, 0.01);  // pure major third 5/4
    CHECK_NEAR (mean[7], -3.422, 0.01);

    const auto& w3 = preset ("Werckmeister III").offsets;
    const double w3Expected[12] = { 0, -9.775, -7.82, -5.865, -9.775, -1.955, -11.73, -3.91, -7.82, -11.73, -3.91, -7.82 };
    for (int i = 0; i < 12; ++i)
        CHECK_NEAR (w3[(size_t) i], w3Expected[i], 0.01);

    const auto& k3 = preset ("Kirnberger III").offsets;
    CHECK_NEAR (k3[4], -13.686, 0.01);    // C-E pure third
    CHECK_NEAR (k3[1], -9.775, 0.01);     // C# = 90.225

    const auto& val = preset ("Vallotti").offsets;
    CHECK_NEAR (val[10], 0.0, 0.01);      // Bb = 1000.0
    CHECK_NEAR (val[5], 1.955, 0.01);     // F = 501.955

    const auto& ji = preset ("Just intonation (5-limit)").offsets;
    CHECK_NEAR (ji[4], -13.686, 0.01);
    CHECK_NEAR (ji[7], 1.955, 0.01);

    const auto& rastA = preset ("Rast (Arabic)").offsets;
    CHECK_NEAR (rastA[4], -50.0, 1e-9);
    CHECK_NEAR (rastA[11], -50.0, 1e-9);
    CHECK_NEAR (rastA[1], 0.0, 1e-9);

    const auto& rastT = preset ("Rast (Turkish AEU)").offsets;
    CHECK_NEAR (rastT[2], 9 * 1200.0 / 53 - 200, 1e-9);   // 203.77
    CHECK_NEAR (rastT[4], 17 * 1200.0 / 53 - 400, 1e-9);  // 384.91

    const auto& slendro = preset ("Slendro (equal 5-tone)").offsets;
    CHECK_NEAR (slendro[2], 40.0, 1e-9);
    CHECK_NEAR (slendro[10], -40.0, 1e-9);
}

static void testRootRotation()
{
    mt::Offsets o {};
    o[1] = 25.0;   // "minor second above the root"
    CHECK_NEAR (mt::offsetForNote (o, 0, 61), 25.0, 1e-9);   // C# when root C
    CHECK_NEAR (mt::offsetForNote (o, 2, 63), 25.0, 1e-9);   // D# when root D
    CHECK_NEAR (mt::offsetForNote (o, 2, 61), 0.0, 1e-9);
    CHECK_NEAR (mt::offsetForNote (o, 11, 0), 25.0, 1e-9);   // wraps below
    CHECK (std::string (mt::pitchClassName (3)) == "Eb");
}

static void testBendMath()
{
    CHECK (mt::RetuneEngine::centsToBend (0, 48) == 8192);
    CHECK (mt::RetuneEngine::centsToBend (-50, 48) == 8107);   // 8192 - 85.33
    CHECK (mt::RetuneEngine::centsToBend (50, 2) == 10240);
    CHECK (mt::RetuneEngine::centsToBend (500, 2) == 16383);   // clamped
    CHECK (mt::RetuneEngine::centsToBend (-500, 2) == 0);
}

static void testMpeBasic()
{
    mt::RetuneEngine e;
    Recorder r;
    e.setBendRange (48);
    e.setTuning (preset ("Rast (Arabic)").offsets, 0);

    on (e, r, 64);   // E -> E half-flat
    auto bends = r.ofType (0xE0);
    auto ons = r.ofType (0x90);
    CHECK (bends.size() == 1);
    CHECK (ons.size() == 1);
    // bend must come before the note on, on the same member channel
    CHECK ((r.msgs[0].status & 0xF0) == 0xE0);
    CHECK ((ons[0].status & 0x0F) >= 1);
    CHECK ((ons[0].status & 0x0F) == (bends[0].status & 0x0F));
    // 6350 cents -> round(63.5) = 64, residual -50
    CHECK (ons[0].d1 == 64);
    CHECK (bendValue (bends[0]) == 8107);

    const int ch = ons[0].status & 0x0F;
    r.clear();
    off (e, r, 64);
    CHECK (r.msgs.size() == 1);
    CHECK (r.msgs[0].status == (0x80 | ch));
    CHECK (r.msgs[0].d1 == 64);
    CHECK (e.activeNoteCount() == 0);
}

static void testNearestNoteShift()
{
    mt::RetuneEngine e;
    Recorder r;
    e.setBendRange (2);
    mt::Offsets o {};
    o[0] = 0;
    o[2] = 80.0;    // D +80 -> D# -20
    o[4] = -70.0;   // E -70 -> Eb +30
    e.setTuning (o, 0);

    on (e, r, 62);
    auto ons = r.ofType (0x90);
    auto bends = r.ofType (0xE0);
    CHECK (ons.back().d1 == 63);
    CHECK (bendValue (bends.back()) == mt::RetuneEngine::centsToBend (-20, 2));

    on (e, r, 64);
    ons = r.ofType (0x90);
    bends = r.ofType (0xE0);
    CHECK (ons.back().d1 == 63);
    CHECK (bendValue (bends.back()) == mt::RetuneEngine::centsToBend (30, 2));

    // both notes use different channels although both play MIDI note 63
    CHECK ((ons[0].status & 0x0F) != (ons[1].status & 0x0F));

    r.clear();
    off (e, r, 62);
    off (e, r, 64);
    auto offs = r.ofType (0x80);
    CHECK (offs.size() == 2);
    CHECK (offs[0].d1 == 63 && offs[1].d1 == 63);
    CHECK (offs[0].status != offs[1].status);
}

static void testPolyphonyAndStealing()
{
    mt::RetuneEngine e;
    Recorder r;
    e.setMemberChannels (4);
    e.setTuning (preset ("Werckmeister III").offsets, 0);

    std::set<int> used;
    for (int n = 60; n < 64; ++n)
        on (e, r, n);
    for (const auto& m : r.ofType (0x90))
        used.insert (m.status & 0x0F);
    CHECK (used.size() == 4);
    CHECK (*used.begin() == 1 && *used.rbegin() == 4);
    CHECK (e.activeNoteCount() == 4);

    // fifth note steals the oldest (60)
    r.clear();
    on (e, r, 70);
    auto offs = r.ofType (0x80);
    CHECK (offs.size() == 1);
    CHECK (offs[0].d1 == 60);
    CHECK (e.activeNoteCount() == 4);

    // releasing the stolen key does nothing
    r.clear();
    off (e, r, 60);
    CHECK (r.msgs.empty());

    // all notes off via CC 123
    r.clear();
    const uint8_t cc[3] = { 0xB0, 123, 0 };
    e.process (cc, 3, r);
    CHECK (r.ofType (0x80).size() == 4);
    CHECK (e.activeNoteCount() == 0);
}

static void testChannelReusePrefersMatchingBend()
{
    mt::RetuneEngine e;
    Recorder r;
    mt::Offsets o {};
    o[4] = -50;
    e.setTuning (o, 0);

    on (e, r, 64);
    const int first = r.ofType (0x90)[0].status & 0x0F;
    off (e, r, 64);
    on (e, r, 60);   // bend 0 -> some other (fresh) channel
    off (e, r, 60);
    r.clear();
    on (e, r, 64);   // should reuse the channel already bent to -50 cents
    CHECK ((r.ofType (0x90)[0].status & 0x0F) == first);
    CHECK (r.ofType (0xE0).empty());
}

static void testRetuneWhileHeld()
{
    mt::RetuneEngine e;
    Recorder r;
    e.setTuning ({}, 0);
    on (e, r, 67);
    const int ch = r.ofType (0x90)[0].status & 0x0F;
    r.clear();

    mt::Offsets o {};
    o[7] = 30;
    e.setTuning (o, 0);
    e.retuneActive (r);
    auto bends = r.ofType (0xE0);
    CHECK (bends.size() == 1);
    CHECK ((bends[0].status & 0x0F) == ch);
    CHECK (bendValue (bends[0]) == mt::RetuneEngine::centsToBend (30, 48));

    // root change moves which key is detuned
    r.clear();
    e.setTuning (o, 5);   // slot 7 is now C (5+7=12)
    e.retuneActive (r);
    bends = r.ofType (0xE0);
    CHECK (bends.size() == 1);
    CHECK (bendValue (bends[0]) == 8192);
}

static void testSingleChannel()
{
    mt::RetuneEngine e;
    Recorder r;
    e.setMode (mt::RetuneEngine::Mode::singleChannel);
    e.setBendRange (2);
    mt::Offsets o {};
    o[4] = -14;
    e.setTuning (o, 0);

    on (e, r, 60, 100, 3);
    on (e, r, 64, 100, 3);
    for (const auto& m : r.msgs)
        CHECK ((m.status & 0x0F) == 0);
    auto bends = r.ofType (0xE0);
    CHECK (bendValue (bends.back()) == mt::RetuneEngine::centsToBend (-14, 2));

    r.clear();
    off (e, r, 64, 3);   // bend goes back to the still-held C
    bends = r.ofType (0xE0);
    CHECK (bends.size() == 1);
    CHECK (bendValue (bends[0]) == 8192);

    // incoming pitch bend is dropped in single mode
    r.clear();
    const uint8_t pb[3] = { 0xE0, 0, 100 };
    e.process (pb, 3, r);
    CHECK (r.msgs.empty());
}

static void testSetupMessages()
{
    mt::RetuneEngine e;
    Recorder r;
    e.setMemberChannels (15);
    e.setBendRange (48);
    e.sendSetup (r);
    // 16 RPN blocks of 6 CCs
    CHECK (r.msgs.size() == 16 * 6);
    CHECK (r.msgs[0].status == 0xB0 && r.msgs[0].d1 == 101 && r.msgs[0].d2 == 0);
    CHECK (r.msgs[1].d1 == 100 && r.msgs[1].d2 == 6);
    CHECK (r.msgs[2].d1 == 6 && r.msgs[2].d2 == 15);
    CHECK (r.msgs[6].status == 0xB1 && r.msgs[8].d2 == 48);
}

static void testForwarding()
{
    mt::RetuneEngine e;
    Recorder r;
    const uint8_t cc[3] = { 0xB5, 1, 64 };   // mod wheel on channel 6
    e.process (cc, 3, r);
    CHECK (r.msgs.size() == 1 && r.msgs[0].status == 0xB0 && r.msgs[0].d2 == 64);

    r.clear();
    const uint8_t vel0[3] = { 0x90, 60, 0 };   // note-on vel 0 for unknown note: ignored
    e.process (vel0, 3, r);
    CHECK (r.msgs.empty());

    on (e, r, 60);
    r.clear();
    e.process (vel0, 3, r);   // vel-0 note-on acts as note off
    CHECK (r.ofType (0x80).size() == 1);
}

int main()
{
    testPresets();
    testTuningValues();
    testRootRotation();
    testBendMath();
    testMpeBasic();
    testNearestNoteShift();
    testPolyphonyAndStealing();
    testChannelReusePrefersMatchingBend();
    testRetuneWhileHeld();
    testSingleChannel();
    testSetupMessages();
    testForwarding();

    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
