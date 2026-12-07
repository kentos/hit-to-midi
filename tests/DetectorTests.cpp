#include "Detector.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <numbers>
#include <random>

using namespace htm;

namespace
{
using Signal = std::vector<float>;

double gain (double db) { return std::pow (10.0, db / 20.0); }

Signal silence (double sr, double seconds) { return Signal ((size_t) (sr * seconds)); }

void addBurst (Signal& x, int64_t at, double db, double sr)
{
    std::mt19937 rng ((uint32_t) at);
    const auto g = gain (db);
    for (int64_t i = 0; i < (int64_t) (0.2 * sr) && at + i < (int64_t) x.size(); ++i)
    {
        const auto noise = rng() / 4294967295.0 * 2.0 - 1.0;
        x[at + i] += (float) (g * noise * std::exp (-(double) i / (0.03 * sr)));
    }
}

void addClick (Signal& x, int64_t at, double db, double sr)
{
    for (int64_t i = 0; i < (int64_t) (0.001 * sr); ++i)
        x[at + i] += (float) gain (db);
}

// Fades in from -80 dB over one second, slow enough not to count as an onset.
void addFadedIn (Signal& x, double sr, auto&& sampleAt)
{
    for (size_t i = 0; i < x.size(); ++i)
    {
        const auto t = (double) i / sr;
        x[i] += (float) (sampleAt (t) * gain (std::min (0.0, -80.0 + 80.0 * t)));
    }
}

std::vector<int64_t> hitPositions (double sr)
{
    std::vector<int64_t> p;
    for (int i = 0; i < 8; ++i)
        p.push_back ((int64_t) ((1.1 + i * 0.25 + i * 0.0013) * sr));
    p.push_back (2048 * (p.back() / 2048 + 64) - 10); // velocity window straddles a 2048 block edge
    p.push_back (480 * (p.back() / 480 + 600) - 1);
    return p;
}

std::vector<Hit> detect (const Signal& x, double sr, const DetectorSettings& s = {})
{
    Detector d;
    d.prepare (sr, s);
    std::vector<Hit> hits;
    auto collect = [&hits] (const Hit& h) { hits.push_back (h); };
    const float* ch[] = { x.data() };
    d.process (ch, 1, (int) x.size(), collect);
    d.finish (collect);
    return hits;
}

void requireHitsAt (const std::vector<Hit>& hits, const std::vector<int64_t>& positions, double sr)
{
    REQUIRE (hits.size() == positions.size());
    for (size_t i = 0; i < hits.size(); ++i)
    {
        INFO ("hit " << i << " onset " << hits[i].onset << " expected " << positions[i]);
        CHECK (std::abs (hits[i].onset - positions[i]) <= (int64_t) (sr / 1000.0));
    }
}
} // namespace

TEST_CASE ("finds every hit within 1 ms with no false triggers")
{
    const auto sr = GENERATE (44100.0, 48000.0, 96000.0);
    const auto click = GENERATE (false, true);
    INFO ("sr " << sr << (click ? " clicks" : " bursts"));

    const auto positions = hitPositions (sr);
    auto x = silence (sr, (double) positions.back() / sr + 0.5);
    for (auto p : positions)
        click ? addClick (x, p, -6.0, sr) : addBurst (x, p, -6.0, sr);

    requireHitsAt (detect (x, sr), positions, sr);
}

TEST_CASE ("velocity follows level")
{
    const double sr = 48000.0;
    const std::vector<int64_t> positions { 24000, 48000, 72000, 96000 };
    auto x = silence (sr, 2.5);
    const double levels[] = { -18.0, -12.0, -6.0, 0.0 };
    for (size_t i = 0; i < positions.size(); ++i)
        addBurst (x, positions[i], levels[i], sr);

    auto hits = detect (x, sr);
    requireHitsAt (hits, positions, sr);
    for (size_t i = 1; i < hits.size(); ++i)
        CHECK (hits[i].velocity > hits[i - 1].velocity);
    CHECK (hits.back().velocity >= 120);

    DetectorSettings fixed;
    fixed.fixedVelocity = true;
    for (const auto& h : detect (x, sr, fixed))
        CHECK (h.velocity == fixed.velocityMax);
}

TEST_CASE ("velocity mapping")
{
    DetectorSettings s;
    CHECK (velocityForPeak (s.thresholdDb, s) == s.velocityMin);
    CHECK (velocityForPeak (0.0, s) == s.velocityMax);
    CHECK (velocityForPeak (6.0, s) == s.velocityMax);

    const auto linear = velocityForPeak (-12.0, s);
    s.velocityCurve = 1.0;
    CHECK (velocityForPeak (-12.0, s) < linear);
    s.velocityCurve = -1.0;
    CHECK (velocityForPeak (-12.0, s) > linear);

    s.thresholdDb = -0.5;
    CHECK (velocityForPeak (0.0, s) == s.velocityMax);
    s.thresholdDb = 0.0;
    CHECK (velocityForPeak (0.0, s) == s.velocityMin);
    CHECK (velocityForPeak (3.0, s) == s.velocityMax);
}

TEST_CASE ("silence gives no hits")
{
    CHECK (detect (silence (44100.0, 3.0), 44100.0).empty());
}

TEST_CASE ("sustained sine gives no hits")
{
    const double sr = 44100.0;
    auto x = silence (sr, 4.0);
    addFadedIn (x, sr, [] (double t) { return 0.5 * std::sin (2.0 * std::numbers::pi * 100.0 * t); });
    CHECK (detect (x, sr).empty());
}

TEST_CASE ("a signal that ends loud gives no false hit")
{
    constexpr double sr = 48000.0;
    auto x = silence (sr, 5.0);
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = (float) (0.1 * (double) i / sr);
    DetectorSettings s;
    s.thresholdDb = -50.0;
    CHECK (detect (x, sr, s).empty());
}

TEST_CASE ("DC offset does not hide hits")
{
    const double sr = 44100.0;
    const auto positions = hitPositions (sr);
    auto x = silence (sr, (double) positions.back() / sr + 0.5);
    addFadedIn (x, sr, [] (double) { return 0.2; });
    for (auto p : positions)
        addBurst (x, p, -6.0, sr);

    requireHitsAt (detect (x, sr), positions, sr);
}

TEST_CASE ("flam closer than retrigger time gives one hit")
{
    const double sr = 44100.0;
    auto x = silence (sr, 1.5);
    addBurst (x, 22050, -6.0, sr);
    addBurst (x, 22050 + (int64_t) (0.02 * sr), -6.0, sr);
    addBurst (x, 44100, -6.0, sr);

    requireHitsAt (detect (x, sr), { 22050, 44100 }, sr);
}

TEST_CASE ("block size does not change the result")
{
    const double sr = 48000.0;
    const auto positions = hitPositions (sr);
    auto x = silence (sr, (double) positions.back() / sr + 0.5);
    for (size_t i = 0; i < positions.size(); ++i)
        addBurst (x, positions[i], -12.0 + (double) i, sr);

    DetectorSettings s;
    s.highPassHz = 40.0;
    s.lowPassHz = 8000.0;
    const auto reference = detect (x, sr, s);
    REQUIRE (reference.size() == positions.size());

    const auto blockSize = GENERATE (1, 32, 480, 2048);
    INFO ("block size " << blockSize);

    Detector d;
    d.prepare (sr, s);
    std::vector<Hit> hits;
    for (size_t start = 0; start < x.size(); start += (size_t) blockSize)
    {
        const float* ch[] = { x.data() + start };
        d.process (ch, 1, (int) std::min ((size_t) blockSize, x.size() - start), [&] (const Hit& h) { hits.push_back (h); });
    }

    REQUIRE (hits.size() == reference.size());
    for (size_t i = 0; i < hits.size(); ++i)
    {
        CHECK (hits[i].onset == reference[i].onset);
        CHECK (hits[i].emitted == reference[i].emitted);
        CHECK (hits[i].velocity == reference[i].velocity);
    }
}
