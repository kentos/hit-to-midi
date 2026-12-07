#pragma once

#include "Detector.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <functional>
#include <optional>

struct FileAnalysis
{
    std::vector<htm::Hit> hits;
    double sampleRate;
};

bool canAnalyse (const juce::File&);
std::optional<FileAnalysis> analyseFile (const juce::File&, const htm::DetectorSettings&,
                                         const std::function<bool()>& shouldStop = [] { return false; });
