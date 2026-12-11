#include "RetuneEngine.h"

#include <algorithm>
#include <cmath>

namespace mt
{

RetuneEngine::RetuneEngine() { reset(); }

void RetuneEngine::reset()
{
    for (auto& c : channels)
        c = Channel {};
    std::fill (std::begin (keyToChannel), std::end (keyToChannel), -1);
    held.clear();
    clock = 1;
}

void RetuneEngine::setTuning (const Offsets& o, int rootPitchClass)
{
    offsets = o;
    root = ((rootPitchClass % 12) + 12) % 12;
}

void RetuneEngine::setMode (Mode m)
{
    if (m != mode)
    {
        mode = m;
        reset();
    }
}

void RetuneEngine::setBendRange (int semitones)
{
    semitones = std::clamp (semitones, 1, 96);
    if (semitones != bendRange)
    {
        bendRange = semitones;
        for (auto& c : channels)
            c.bend = -1;
    }
}

void RetuneEngine::setMemberChannels (int count) { memberChannels = std::clamp (count, 1, 15); }

int RetuneEngine::centsToBend (double cents, int bendRangeSemitones)
{
    const double v = 8192.0 + cents / (bendRangeSemitones * 100.0) * 8192.0;
    return (int) std::clamp (std::lround (v), 0L, 16383L);
}

void RetuneEngine::target (int note, int& outNote, double& cents) const
{
    const double total = note * 100.0 + offsetForNote (offsets, root, note);
    outNote = std::clamp ((int) std::lround (total / 100.0), 0, 127);
    cents = total - outNote * 100.0;
}

int RetuneEngine::activeNoteCount() const
{
    if (mode == Mode::singleChannel)
        return (int) held.size();
    int n = 0;
    for (const auto& c : channels)
        n += c.key >= 0 ? 1 : 0;
    return n;
}

void RetuneEngine::sendBend (int channel, int bend, MidiSink& out)
{
    auto& c = channels[channel];
    if (c.bend == bend)
        return;
    c.bend = bend;
    out.send ((uint8_t) (0xE0 | channel), (uint8_t) (bend & 0x7F), (uint8_t) ((bend >> 7) & 0x7F));
}

int RetuneEngine::pickChannel (int wantedBend, MidiSink& out)
{
    int best = -1;
    bool bestMatches = false;

    for (int ch = 1; ch <= memberChannels; ++ch)
    {
        const auto& c = channels[ch];
        if (c.key >= 0)
            continue;

        const bool matches = c.bend == wantedBend;
        // Prefer a free channel already bent to the right value (no bend jump on
        // a still-ringing release tail), otherwise the one released longest ago.
        if (best < 0 || (matches && ! bestMatches)
            || (matches == bestMatches && c.offAge < channels[best].offAge))
        {
            best = ch;
            bestMatches = matches;
        }
    }

    if (best >= 0)
        return best;

    // All channels busy: steal the oldest note.
    best = 1;
    for (int ch = 2; ch <= memberChannels; ++ch)
        if (channels[ch].onAge < channels[best].onAge)
            best = ch;

    auto& c = channels[best];
    out.send ((uint8_t) (0x80 | best), (uint8_t) c.outNote, 0);
    keyToChannel[c.key] = -1;
    c.key = -1;
    c.offAge = clock++;
    return best;
}

void RetuneEngine::noteOn (int inChannel, int note, int velocity, MidiSink& out)
{
    const int key = inChannel * 128 + note;
    if (keyToChannel[key] >= 0)
        noteOff (inChannel, note, 0, out);

    int outNote = 0;
    double cents = 0.0;
    target (note, outNote, cents);
    const int bend = centsToBend (cents, bendRange);

    if (mode == Mode::singleChannel)
    {
        sendBend (0, bend, out);
        out.send (0x90, (uint8_t) outNote, (uint8_t) velocity);
        keyToChannel[key] = outNote;
        held.push_back (key);
        return;
    }

    const int ch = pickChannel (bend, out);
    sendBend (ch, bend, out);
    out.send ((uint8_t) (0x90 | ch), (uint8_t) outNote, (uint8_t) velocity);

    auto& c = channels[ch];
    c.key = key;
    c.inNote = note;
    c.outNote = outNote;
    c.onAge = clock++;
    keyToChannel[key] = ch;
}

void RetuneEngine::noteOff (int inChannel, int note, int velocity, MidiSink& out)
{
    const int key = inChannel * 128 + note;
    const int mapped = keyToChannel[key];
    if (mapped < 0)
        return;   // not ours (or stolen already)

    keyToChannel[key] = -1;

    if (mode == Mode::singleChannel)
    {
        out.send (0x80, (uint8_t) mapped, (uint8_t) velocity);
        held.erase (std::remove (held.begin(), held.end(), key), held.end());
        if (! held.empty())
            retuneActive (out);   // bend follows the newest still-held note
        return;
    }

    auto& c = channels[mapped];
    out.send ((uint8_t) (0x80 | mapped), (uint8_t) c.outNote, (uint8_t) velocity);
    c.key = -1;
    c.offAge = clock++;
}

void RetuneEngine::retuneActive (MidiSink& out)
{
    if (mode == Mode::singleChannel)
    {
        if (held.empty())
            return;
        const int key = held.back();
        const int note = key % 128;
        const int outNote = keyToChannel[key];
        const double cents = note * 100.0 + offsetForNote (offsets, root, note) - outNote * 100.0;
        sendBend (0, centsToBend (cents, bendRange), out);
        return;
    }

    for (int ch = 1; ch <= 15; ++ch)
    {
        auto& c = channels[ch];
        if (c.key < 0)
            continue;
        // Keep the sounding MIDI note, only move the bend.
        const double cents = c.inNote * 100.0 + offsetForNote (offsets, root, c.inNote) - c.outNote * 100.0;
        sendBend (ch, centsToBend (cents, bendRange), out);
    }
}

void RetuneEngine::sendSetup (MidiSink& out)
{
    auto rpn = [&out] (int ch, int lsb, int value)
    {
        const auto s = (uint8_t) (0xB0 | ch);
        out.send (s, 101, 0);
        out.send (s, 100, (uint8_t) lsb);
        out.send (s, 6, (uint8_t) value);
        out.send (s, 38, 0);
        out.send (s, 101, 127);   // RPN null
        out.send (s, 100, 127);
    };

    if (mode == Mode::mpe)
    {
        rpn (0, 6, memberChannels);   // MPE Configuration Message: lower zone
        for (int ch = 1; ch <= memberChannels; ++ch)
            rpn (ch, 0, bendRange);   // pitch bend sensitivity
    }
    else
    {
        rpn (0, 0, bendRange);
    }

    for (auto& c : channels)
        c.bend = -1;
}

void RetuneEngine::allNotesOff (MidiSink& out)
{
    if (mode == Mode::singleChannel)
    {
        for (int key : held)
            if (keyToChannel[key] >= 0)
                out.send (0x80, (uint8_t) keyToChannel[key], 0);
    }
    else
    {
        for (int ch = 1; ch <= 15; ++ch)
            if (channels[ch].key >= 0)
                out.send ((uint8_t) (0x80 | ch), (uint8_t) channels[ch].outNote, 0);
    }

    for (auto& c : channels)
    {
        c.key = -1;
        c.offAge = clock++;
    }
    std::fill (std::begin (keyToChannel), std::end (keyToChannel), -1);
    held.clear();
}

void RetuneEngine::forward (uint8_t statusNoChannel, int outChannel, const uint8_t* data, int size, MidiSink& out)
{
    out.send ((uint8_t) (statusNoChannel | outChannel), size > 1 ? data[1] : 0, size > 2 ? data[2] : 0);
}

void RetuneEngine::process (const uint8_t* data, int size, MidiSink& out)
{
    if (size < 1)
        return;

    const uint8_t status = data[0];
    if (status >= 0xF0)
    {
        out.send (status, size > 1 ? data[1] : 0, size > 2 ? data[2] : 0);
        return;
    }

    const uint8_t type = status & 0xF0;
    const int inChannel = status & 0x0F;
    const int d1 = size > 1 ? (data[1] & 0x7F) : 0;
    const int d2 = size > 2 ? (data[2] & 0x7F) : 0;

    switch (type)
    {
        case 0x90:
            if (d2 > 0)
                noteOn (inChannel, d1, d2, out);
            else
                noteOff (inChannel, d1, 64, out);
            break;

        case 0x80:
            noteOff (inChannel, d1, d2, out);
            break;

        case 0xA0:   // poly aftertouch follows its note
        {
            const int mapped = keyToChannel[inChannel * 128 + d1];
            if (mapped < 0)
                break;
            if (mode == Mode::singleChannel)
                out.send (0xA0, (uint8_t) mapped, (uint8_t) d2);
            else
                out.send ((uint8_t) (0xA0 | mapped), (uint8_t) channels[mapped].outNote, (uint8_t) d2);
            break;
        }

        case 0xB0:
            if (d1 == 120 || d1 == 123)
                allNotesOff (out);
            forward (0xB0, 0, data, size, out);
            break;

        case 0xE0:
            // MPE: master-channel bend is added by the synth to every note.
            // Single channel: the bend is ours, so incoming bend is dropped.
            if (mode == Mode::mpe)
                forward (0xE0, 0, data, size, out);
            break;

        default:   // program change, channel pressure -> master channel
            forward (type, 0, data, size, out);
            break;
    }
}

} // namespace mt
