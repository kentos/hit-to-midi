#pragma once

#include <cstdint>
#include <vector>

namespace htm
{

struct DetectorSettings
{
    double thresholdDb = -24.0;
    double sensitivity = 0.5;
    double retriggerMs = 50.0;
    double highPassHz = 0.0; // 0 = off
    double lowPassHz = 0.0;  // 0 = off
    bool fixedVelocity = false;
    int velocityMin = 30;
    int velocityMax = 127;
    double velocityCurve = 0.0;
};

struct Hit
{
    int64_t onset;   // sample where the transient starts
    int64_t emitted; // sample where the velocity window ends and the hit is reported
    int velocity;
};

int velocityForPeak (double peakDb, const DetectorSettings&);

class Detector
{
public:
    void prepare (double sampleRate, const DetectorSettings&);
    void setSettings (const DetectorSettings&); // keeps the envelope and hit state
    void reset();

    // Call onHit(const Hit&) for every hit reported in this block. Block size does not change the result.
    // listen, if given, receives the filtered detection signal.
    template <typename OnHit>
    void process (const float* const* channels, int numChannels, int numSamples, OnHit&& onHit, float* listen = nullptr)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numChannels; ++c)
                mono += channels[c][i];

            if (step (mono / (float) numChannels))
                onHit (pending);
            if (listen != nullptr)
                listen[i] = (float) detection;
        }
    }

    // Feeds silence until the last velocity window ends, so a hit at the very end is reported.
    template <typename OnHit>
    void finish (OnHit&& onHit)
    {
        for (int64_t i = 0; i <= peakWindowSamples; ++i)
            if (step (0.0f))
                onHit (pending);
    }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double process (double x);
    };

    bool step (float x);

    DetectorSettings settings;
    double sampleRate = 44100.0;

    double dcCoef = 0, dcX = 0, dcY = 0, detection = 0;
    Biquad highPass, lowPass;
    bool useHighPass = false, useLowPass = false;

    double fastAttack = 0, fastRelease = 0, slowAttack = 0, slowRelease = 0;
    double fast = 0, slow = 0;
    double threshold = 0, rearmLevel = 0, onsetFloor = 0, requiredRatio = 1;

    int64_t position = 0;
    int64_t retriggerSamples = 0, peakWindowSamples = 0;
    int64_t lastOnset = 0, lastQuiet = 0, triggeredAt = 0;
    bool armed = true, fellBelow = true, measuring = false;
    double peak = 0;
    Hit pending {};
};

std::vector<Hit> detectAll (const float* const* channels, int numChannels, int64_t numSamples,
                            double sampleRate, const DetectorSettings&);

} // namespace htm
