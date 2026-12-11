#pragma once

#include "Tuning.h"

#include <cstdint>
#include <vector>

namespace mt
{

/** Receives the short MIDI messages produced by the engine. */
struct MidiSink
{
    virtual ~MidiSink() = default;
    virtual void send (uint8_t status, uint8_t data1, uint8_t data2) = 0;
};

/**
    Turns plain 12-TET MIDI notes into microtonal notes.

    Each incoming note is shifted to the nearest MIDI note of its retuned pitch,
    and the remainder (at most +-50 cents) is sent as pitch bend.

    MPE mode: every sounding note gets its own member channel (2..1+N), so every note
    can carry its own pitch bend. Works with any MPE-capable synth (Surge XT, Vital,
    Serum 2, Pigments, Equator, ...) or a synth set up multi-timbrally.

    Single-channel mode: everything goes to channel 1; the bend follows the most recent
    note. Only correct for monophonic lines, but works with any synth.
*/
class RetuneEngine
{
public:
    enum class Mode { mpe, singleChannel };

    RetuneEngine();

    void setTuning (const Offsets& offsets, int rootPitchClass);
    void setMode (Mode m);
    void setBendRange (int semitones);       // 1..96, must match the synth
    void setMemberChannels (int count);      // 1..15 (MPE only)

    Mode getMode() const { return mode; }
    int getBendRange() const { return bendRange; }
    int getMemberChannels() const { return memberChannels; }

    /** Handles one short MIDI message (1-3 bytes). */
    void process (const uint8_t* data, int size, MidiSink& out);

    /** Re-sends pitch bend for held notes after the tuning changed. */
    void retuneActive (MidiSink& out);

    /** MPE Configuration Message + pitch-bend-range RPN on every used channel. */
    void sendSetup (MidiSink& out);

    /** Releases every sounding note. */
    void allNotesOff (MidiSink& out);

    void reset();

    int activeNoteCount() const;

    static int centsToBend (double cents, int bendRangeSemitones);

    /** Output note and residual bend (cents) for an input note under the current tuning. */
    void target (int note, int& outNote, double& cents) const;

private:
    struct Channel
    {
        int key = -1;          // input key (inChannel * 128 + note) or -1 if free
        int inNote = 0;
        int outNote = 0;
        int bend = -1;         // last bend sent, -1 = unknown
        uint64_t onAge = 0;
        uint64_t offAge = 0;
    };

    void noteOn (int inChannel, int note, int velocity, MidiSink& out);
    void noteOff (int inChannel, int note, int velocity, MidiSink& out);
    void sendBend (int channel, int bend, MidiSink& out);
    int pickChannel (int wantedBend, MidiSink& out);
    void forward (uint8_t statusNoChannel, int outChannel, const uint8_t* data, int size, MidiSink& out);

    Offsets offsets {};
    int root = 0;
    Mode mode = Mode::mpe;
    int bendRange = 48;
    int memberChannels = 15;

    Channel channels[16];
    int keyToChannel[16 * 128];   // MPE: key -> output channel; single: key -> out note
    uint64_t clock = 1;

    // single-channel mode: held keys in order of arrival
    std::vector<int> held;
};

} // namespace mt
