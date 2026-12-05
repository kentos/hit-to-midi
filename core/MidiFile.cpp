#include "MidiFile.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace htm
{

namespace
{
    void put32 (std::vector<uint8_t>& out, uint32_t v)
    {
        for (int shift = 24; shift >= 0; shift -= 8)
            out.push_back ((uint8_t) (v >> shift));
    }

    void putVarLen (std::vector<uint8_t>& out, uint32_t v)
    {
        uint8_t bytes[5];
        int n = 0;
        do
            bytes[n++] = v & 0x7f;
        while ((v >>= 7) != 0);
        while (n-- > 0)
            out.push_back (bytes[n] | (n > 0 ? 0x80 : 0));
    }
} // namespace

std::vector<uint8_t> writeMidiFile (const std::vector<MidiNote>& notes, double bpm, int ticksPerQn)
{
    struct Event
    {
        uint32_t tick;
        uint8_t status, data1, data2;
    };

    std::vector<Event> events;
    for (const auto& n : notes)
    {
        const auto on = (uint32_t) std::llround (std::max (0.0, n.startQn) * ticksPerQn);
        const auto off = std::max (on + 1, (uint32_t) std::llround (std::max (0.0, n.startQn + n.lengthQn) * ticksPerQn));
        const auto ch = (uint8_t) ((n.channel - 1) & 0x0f);
        events.push_back ({ on, (uint8_t) (0x90 | ch), (uint8_t) n.note, (uint8_t) n.velocity });
        events.push_back ({ off, (uint8_t) (0x80 | ch), (uint8_t) n.note, 0 });
    }

    // Note-off before note-on at the same tick, so repeated notes do not cut each other.
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
                      { return std::tuple (a.tick, a.status >= 0x90) < std::tuple (b.tick, b.status >= 0x90); });

    std::vector<uint8_t> track;
    const auto usPerQn = (uint32_t) std::llround (60'000'000.0 / bpm);
    track.insert (track.end(), { 0x00, 0xff, 0x51, 0x03, (uint8_t) (usPerQn >> 16), (uint8_t) (usPerQn >> 8), (uint8_t) usPerQn });

    uint32_t lastTick = 0;
    for (const auto& e : events)
    {
        putVarLen (track, e.tick - lastTick);
        track.insert (track.end(), { e.status, e.data1, e.data2 });
        lastTick = e.tick;
    }
    track.insert (track.end(), { 0x00, 0xff, 0x2f, 0x00 });

    std::vector<uint8_t> out { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1 };
    out.push_back ((uint8_t) (ticksPerQn >> 8));
    out.push_back ((uint8_t) ticksPerQn);
    out.insert (out.end(), { 'M', 'T', 'r', 'k' });
    put32 (out, (uint32_t) track.size());
    out.insert (out.end(), track.begin(), track.end());
    return out;
}

} // namespace htm
