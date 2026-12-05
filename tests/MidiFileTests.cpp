#include "MidiFile.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>

using namespace htm;

namespace
{
struct ParsedEvent
{
    uint32_t tick;
    uint8_t status, note, velocity;
};

struct Parsed
{
    int ticksPerQn = 0;
    uint32_t usPerQn = 0;
    std::vector<ParsedEvent> events;
};

Parsed parse (const std::vector<uint8_t>& f)
{
    REQUIRE (std::string (f.begin(), f.begin() + 4) == "MThd");
    REQUIRE (std::string (f.begin() + 14, f.begin() + 18) == "MTrk");

    Parsed p;
    p.ticksPerQn = f[12] << 8 | f[13];
    const size_t end = 22 + (f[18] << 24 | f[19] << 16 | f[20] << 8 | f[21]);
    REQUIRE (end == f.size());

    uint32_t tick = 0;
    for (size_t i = 22; i < end;)
    {
        uint32_t delta = 0;
        do
            delta = delta << 7 | (f[i] & 0x7f);
        while (f[i++] & 0x80);
        tick += delta;

        if (f[i] == 0xff)
        {
            if (f[i + 1] == 0x51)
                p.usPerQn = f[i + 3] << 16 | f[i + 4] << 8 | f[i + 5];
            i += 3 + f[i + 2];
        }
        else
        {
            p.events.push_back ({ tick, f[i], f[i + 1], f[i + 2] });
            i += 3;
        }
    }
    return p;
}
} // namespace

TEST_CASE ("MIDI file round-trip keeps note times")
{
    const auto bpm = GENERATE (60.0, 120.0, 174.0);
    INFO ("bpm " << bpm);

    std::vector<MidiNote> notes;
    for (int i = 0; i < 20; ++i)
        notes.push_back ({ i * 0.5 + i * 0.013, 0.1, 36, 30 + i, 10 });

    const auto p = parse (writeMidiFile (notes, bpm));
    CHECK (p.ticksPerQn == 960);
    CHECK (p.usPerQn == (uint32_t) std::lround (60'000'000.0 / bpm));
    REQUIRE (p.events.size() == notes.size() * 2);

    size_t n = 0;
    for (const auto& e : p.events)
    {
        if (e.status != 0x99)
            continue;
        CHECK (e.tick == (uint32_t) std::lround (notes[n].startQn * 960));
        CHECK (e.note == 36);
        CHECK (e.velocity == notes[n].velocity);
        ++n;
    }
    CHECK (n == notes.size());
}

TEST_CASE ("note-off comes before note-on at the same tick")
{
    const auto p = parse (writeMidiFile ({ { 0.0, 1.0, 36, 100, 1 }, { 1.0, 1.0, 36, 100, 1 } }, 120.0));
    REQUIRE (p.events.size() == 4);
    CHECK (p.events[1].tick == p.events[2].tick);
    CHECK (p.events[1].status == 0x80);
    CHECK (p.events[2].status == 0x90);
}
