#include "AnalyseFile.h"

namespace
{
struct Formats : juce::AudioFormatManager
{
    Formats() { registerBasicFormats(); }
};
} // namespace

bool canAnalyse (const juce::File& file)
{
    return Formats().findFormatForFileExtension (file.getFileExtension()) != nullptr;
}

std::optional<FileAnalysis> analyseFile (const juce::File& file, const htm::DetectorSettings& settings,
                                         const std::function<bool()>& shouldStop)
{
    std::unique_ptr<juce::AudioFormatReader> reader (Formats().createReaderFor (file));
    if (reader == nullptr)
        return {};

    htm::Detector detector;
    detector.prepare (reader->sampleRate, settings);
    FileAnalysis result { {}, reader->sampleRate };
    auto collect = [&result] (const htm::Hit& h) { result.hits.push_back (h); };

    juce::AudioBuffer<float> chunk ((int) reader->numChannels, 1 << 16);
    for (juce::int64 start = 0; start < reader->lengthInSamples; start += chunk.getNumSamples())
    {
        const auto n = (int) std::min<juce::int64> (chunk.getNumSamples(), reader->lengthInSamples - start);
        if (shouldStop())
            return {};
        if (! reader->read (&chunk, 0, n, start, true, true))
            break; // compressed formats can report an estimated length
        detector.process (chunk.getArrayOfReadPointers(), chunk.getNumChannels(), n, collect);
    }
    detector.finish (collect);
    return result;
}
