#include "Detector.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace htm
{

namespace
{
    constexpr double hysteresisDb = 3.0;
    constexpr double onsetFloorDb = 12.0;
    constexpr double peakWindowMs = 3.0;
    constexpr double dcBlockHz = 10.0;
    constexpr double maxRatioDb = 12.0;

    double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
    double gainToDb (double g) { return 20.0 * std::log10 (std::max (g, 1e-9)); }
    double onePole (double ms, double sr) { return std::exp (-1000.0 / (ms * sr)); }
    double follow (double env, double x, double attack, double release)
    {
        const auto c = x > env ? attack : release;
        return c * env + (1.0 - c) * x;
    }
} // namespace

double Detector::Biquad::process (double x)
{
    const auto y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
}

int velocityForPeak (double peakDb, const DetectorSettings& s)
{
    if (s.fixedVelocity)
        return s.velocityMax;

    const auto t = std::clamp ((peakDb - s.thresholdDb) / -s.thresholdDb, 0.0, 1.0);
    const auto shaped = std::pow (t, std::pow (3.0, s.velocityCurve));
    const auto v = (int) std::lround (s.velocityMin + shaped * (s.velocityMax - s.velocityMin));
    return std::clamp (v, 1, 127);
}

void Detector::prepare (double sr, const DetectorSettings& s)
{
    sampleRate = sr;
    setSettings (s);
    reset();
}

void Detector::setSettings (const DetectorSettings& s)
{
    const auto sr = sampleRate;
    settings = s;

    // RBJ Butterworth biquads
    auto design = [sr] (double hz, bool isHighPass)
    {
        const auto w0 = 2.0 * std::numbers::pi * std::min (hz, 0.49 * sr) / sr;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / std::numbers::sqrt2;
        const auto a0 = 1.0 + alpha;
        Biquad b;
        b.b0 = (isHighPass ? 1.0 + cosW : 1.0 - cosW) / 2.0 / a0;
        b.b1 = (isHighPass ? -(1.0 + cosW) : 1.0 - cosW) / a0;
        b.b2 = b.b0;
        b.a1 = -2.0 * cosW / a0;
        b.a2 = (1.0 - alpha) / a0;
        return b;
    };

    useHighPass = s.highPassHz > 0.0;
    useLowPass = s.lowPassHz > 0.0;
    auto keepState = [] (Biquad& filter, Biquad next)
    {
        next.z1 = filter.z1;
        next.z2 = filter.z2;
        filter = next;
    };
    if (useHighPass)
        keepState (highPass, design (s.highPassHz, true));
    if (useLowPass)
        keepState (lowPass, design (s.lowPassHz, false));

    dcCoef = std::exp (-2.0 * std::numbers::pi * dcBlockHz / sr);
    fastAttack = onePole (1.0, sr);
    fastRelease = onePole (10.0, sr);
    slowAttack = onePole (20.0, sr);
    slowRelease = onePole (100.0, sr);

    threshold = dbToGain (s.thresholdDb);
    rearmLevel = dbToGain (s.thresholdDb - hysteresisDb);
    onsetFloor = dbToGain (s.thresholdDb - onsetFloorDb);
    requiredRatio = dbToGain ((1.0 - s.sensitivity) * maxRatioDb);
    retriggerSamples = std::llround (s.retriggerMs * sr / 1000.0);
    peakWindowSamples = std::llround (peakWindowMs * sr / 1000.0);
}

void Detector::reset()
{
    dcX = dcY = detection = 0;
    highPass.z1 = highPass.z2 = lowPass.z1 = lowPass.z2 = 0;
    fast = slow = 0;
    position = 0;
    lastOnset = lastQuiet = triggeredAt = 0;
    armed = fellBelow = true;
    measuring = false;
    peak = 0;
}

bool Detector::step (float x)
{
    auto s = x - dcX + dcCoef * dcY;
    dcX = x;
    dcY = s;
    if (useHighPass)
        s = highPass.process (s);
    if (useLowPass)
        s = lowPass.process (s);
    detection = s;

    const auto r = std::abs (s);
    fast = follow (fast, r, fastAttack, fastRelease);
    slow = follow (slow, r, slowAttack, slowRelease);

    bool reported = false;

    if (measuring)
    {
        peak = std::max (peak, r);
        if (position - triggeredAt + 1 >= peakWindowSamples)
        {
            pending.emitted = position;
            pending.velocity = velocityForPeak (gainToDb (peak), settings);
            measuring = false;
            reported = true;
        }
    }

    // The fast envelope crosses the threshold late on hits close to it, so the onset is the last
    // sample where the envelope was still at the background level.
    if (fast <= std::max (onsetFloor, slow))
        lastQuiet = position;
    if (fast < rearmLevel)
        fellBelow = true;
    if (! armed && fellBelow && position - lastOnset >= retriggerSamples)
        armed = true;

    if (armed && ! measuring && fast > threshold && fast > slow * requiredRatio)
    {
        armed = fellBelow = false;
        measuring = true;
        triggeredAt = position;
        lastOnset = pending.onset = std::min (lastQuiet + 1, position);
        peak = r;
    }

    ++position;
    return reported;
}

std::vector<Hit> detectAll (const float* const* channels, int numChannels, int64_t numSamples,
                            double sampleRate, const DetectorSettings& settings)
{
    Detector d;
    d.prepare (sampleRate, settings);

    std::vector<Hit> hits;
    auto collect = [&hits] (const Hit& h) { hits.push_back (h); };

    std::vector<const float*> ptrs (numChannels);
    constexpr int64_t chunk = 1 << 16;
    for (int64_t start = 0; start < numSamples; start += chunk)
    {
        for (int c = 0; c < numChannels; ++c)
            ptrs[c] = channels[c] + start;
        d.process (ptrs.data(), numChannels, (int) std::min (chunk, numSamples - start), collect);
    }

    std::vector<float> silence ((size_t) std::ceil (peakWindowMs * sampleRate / 1000.0) + 1);
    std::fill (ptrs.begin(), ptrs.end(), silence.data());
    d.process (ptrs.data(), numChannels, (int) silence.size(), collect);

    return hits;
}

} // namespace htm
