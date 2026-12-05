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

std::optional<FileAnalysis> analyseFile (const juce::File& file, const htm::DetectorSettings& settings)
{
    std::unique_ptr<juce::AudioFormatReader> reader (Formats().createReaderFor (file));
    if (reader == nullptr)
        return {};

    juce::AudioBuffer<float> audio ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);

    return FileAnalysis { htm::detectAll (audio.getArrayOfReadPointers(), audio.getNumChannels(), audio.getNumSamples(),
                                          reader->sampleRate, settings),
                          reader->sampleRate };
}
