#include "PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <numbers>

namespace
{
constexpr double sr = 48000.0;

juce::AudioBuffer<float> kicks (double bpm, int offset)
{
    const auto beatSamples = sr * 60.0 / bpm;
    juce::AudioBuffer<float> audio (2, (int) (beatSamples * 8 + sr));
    audio.clear();
    for (int beat = 0; beat < 8; ++beat)
        for (int i = 0; i < (int) (0.3 * sr); ++i)
        {
            const auto t = i / sr;
            const auto v = (float) ((0.2 + 0.1 * beat) * std::exp (-t / 0.08)
                                    * std::sin (2.0 * std::numbers::pi * (50.0 + 100.0 * std::exp (-t / 0.02)) * t));
            const auto at = (int) std::lround (beat * beatSamples) + offset + i;
            audio.addSample (0, at, v);
            audio.addSample (1, at, v);
        }
    return audio;
}

struct PlayHead final : juce::AudioPlayHead
{
    double bpm = 120.0;
    juce::int64 sample = 0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (true);
        info.setTimeInSamples (sample);
        info.setPpqPosition ((double) sample / sr * bpm / 60.0);
        return info;
    }
};

struct Event
{
    juce::int64 sample;
    std::vector<juce::uint8> bytes;
    bool operator== (const Event&) const = default;
};

std::vector<Event> run (HitToMIDIProcessor& p, juce::AudioBuffer<float>& audio, int blockSize, PlayHead* playHead = nullptr)
{
    std::vector<Event> events;
    juce::MidiBuffer midi;
    for (int start = 0; start < audio.getNumSamples(); start += blockSize)
    {
        if (playHead != nullptr)
            playHead->sample = start;
        juce::AudioBuffer<float> block (audio.getArrayOfWritePointers(), 2, start, std::min (blockSize, audio.getNumSamples() - start));
        midi.clear();
        p.processBlock (block, midi);
        for (const auto m : midi)
            events.push_back ({ start + m.samplePosition, { m.data, m.data + m.numBytes } });
    }
    return events;
}

std::vector<Event> run (int blockSize, juce::AudioBuffer<float>& audio)
{
    HitToMIDIProcessor p;
    p.prepareToPlay (sr, blockSize);
    return run (p, audio, blockSize);
}
} // namespace

TEST_CASE ("processor MIDI output does not depend on block size")
{
    juce::ScopedJuceInitialiser_GUI juce;

    const auto input = kicks (120.0, 123);
    auto audio = input;
    const auto reference = run (2048, audio);

    REQUIRE (reference.size() == 16);
    for (size_t i = 0; i < reference.size(); i += 2)
    {
        CHECK (reference[i].bytes[0] == 0x90);
        CHECK (reference[i].bytes[1] == 36);
        CHECK (reference[i + 1].bytes[0] == 0x80);
        CHECK (reference[i + 1].sample - reference[i].sample == (juce::int64) (0.05 * sr));
    }
    for (int c = 0; c < 2; ++c)
        CHECK (std::memcmp (audio.getReadPointer (c), input.getReadPointer (c), sizeof (float) * (size_t) audio.getNumSamples()) == 0);

    const auto blockSize = GENERATE (32, 64, 128, 256, 480, 512, 1024, 1000);
    INFO ("block size " << blockSize);
    audio = input;
    CHECK (run (blockSize, audio) == reference);
}

TEST_CASE ("capture stamps hits on the timeline")
{
    juce::ScopedJuceInitialiser_GUI juce;

    PlayHead playHead;
    playHead.bpm = GENERATE (60.0, 120.0, 174.0);
    INFO ("bpm " << playHead.bpm);

    HitToMIDIProcessor p;
    p.setPlayHead (&playHead);
    p.prepareToPlay (sr, 512);

    auto audio = kicks (playHead.bpm, 0);
    run (p, audio, 512, &playHead);
    p.collectCapture();

    const auto& capture = p.getCapture();
    REQUIRE (capture.size() == 8);
    const auto oneMsInQn = 0.001 * playHead.bpm / 60.0;
    for (size_t beat = 0; beat < capture.size(); ++beat)
    {
        INFO ("beat " << beat << " at " << capture[beat].ppq);
        CHECK (std::abs (capture[beat].ppq - (double) beat) <= oneMsInQn);
    }

    SECTION ("playing again from an earlier position restarts the capture")
    {
        audio = kicks (playHead.bpm, 0);
        run (p, audio, 512, &playHead);
        p.collectCapture();
        CHECK (p.getCapture().size() == 8);
    }
}

TEST_CASE ("dragged MIDI notes end at the next hit")
{
    juce::ScopedJuceInitialiser_GUI juce;

    PlayHead playHead;
    HitToMIDIProcessor p;
    p.setPlayHead (&playHead);
    p.prepareToPlay (sr, 512);
    auto* noteLength = p.params.getParameter ("noteLength");
    noteLength->setValueNotifyingHost (noteLength->convertTo0to1 (1000.0f));

    auto audio = kicks (playHead.bpm, 0);
    run (p, audio, 512, &playHead);
    p.collectCapture();
    REQUIRE (p.getCapture().size() == 8);

    const auto bytes = p.captureAsMidiFile();
    juce::MemoryInputStream stream (bytes.data(), bytes.size(), false);
    juce::MidiFile file;
    REQUIRE (file.readFrom (stream));
    juce::MidiMessageSequence notes (*file.getTrack (0));
    notes.updateMatchedPairs();

    std::vector<int> noteOns;
    for (int i = 0; i < notes.getNumEvents(); ++i)
        if (notes.getEventPointer (i)->message.isNoteOn())
            noteOns.push_back (i);
    REQUIRE (noteOns.size() == 8);
    for (size_t i = 0; i + 1 < noteOns.size(); ++i)
        CHECK (notes.getTimeOfMatchingKeyUp (noteOns[i]) <= notes.getEventTime (noteOns[i + 1]));
}

TEST_CASE ("a file that cannot be read keeps the capture")
{
    juce::ScopedJuceInitialiser_GUI juce;

    PlayHead playHead;
    HitToMIDIProcessor p;
    p.setPlayHead (&playHead);
    p.prepareToPlay (sr, 512);

    auto audio = kicks (playHead.bpm, 0);
    run (p, audio, 512, &playHead);
    p.collectCapture();
    REQUIRE (p.getCapture().size() == 8);

    p.analyseFile (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("missing.wav"));
    for (int i = 0; i < 500 && p.isAnalysing(); ++i)
    {
        juce::Thread::sleep (10);
        p.collectCapture();
    }

    CHECK (p.hasAnalysisFailed());
    CHECK (p.getCapture().size() == 8);
}

TEST_CASE ("state save and restore keeps every parameter")
{
    juce::ScopedJuceInitialiser_GUI juce;

    HitToMIDIProcessor source;
    for (auto* param : source.getParameters())
        param->setValueNotifyingHost (0.7f);

    juce::MemoryBlock state;
    source.getStateInformation (state);

    HitToMIDIProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());

    const auto& params = restored.getParameters();
    REQUIRE (params.size() == 13);
    for (int i = 0; i < params.size(); ++i)
    {
        INFO (params[i]->getName (32));
        CHECK (params[i]->getCurrentValueAsText() == source.getParameters()[i]->getCurrentValueAsText());
        CHECK (std::abs (params[i]->getValue() - params[i]->getDefaultValue()) > 0.01f);
    }
}
