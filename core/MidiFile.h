#pragma once

#include <cstdint>
#include <vector>

namespace htm
{

struct MidiNote
{
    double startQn;
    double lengthQn;
    int note;
    int velocity;
    int channel; // 1 to 16
};

// Standard MIDI file, format 0, with one tempo event.
std::vector<uint8_t> writeMidiFile (const std::vector<MidiNote>&, double bpm, int ticksPerQn = 960);

} // namespace htm
