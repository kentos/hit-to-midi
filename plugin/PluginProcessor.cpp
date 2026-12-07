#include "PluginProcessor.h"
#include "AnalyseFile.h"
#include "MidiFile.h"
#include "PluginEditor.h"

namespace
{
using namespace juce;

constexpr float highPassOff = 19.0f;   // below 20 Hz
constexpr float lowPassOff = 20500.0f; // above 20 kHz

String hz (float v) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; }
String ms (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " ms"; }

NormalisableRange<float> skewed (float min, float max, float centre)
{
    NormalisableRange<float> r (min, max);
    r.setSkewForCentre (centre);
    return r;
}

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    return {
        std::make_unique<AudioParameterInt> (ParameterID { "note", 1 }, "Note", 0, 127, 36,
            AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                { return MidiMessage::getMidiNoteName (v, true, true, 3) + " (" + String (v) + ")"; })),
        std::make_unique<AudioParameterFloat> (ParameterID { "threshold", 1 }, "Threshold",
            NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })),
        std::make_unique<AudioParameterChoice> (ParameterID { "velocityMode", 1 }, "Velocity mode", StringArray { "Dynamic", "Fixed" }, 0),
        std::make_unique<AudioParameterInt> (ParameterID { "velocityMin", 1 }, "Velocity min", 1, 127, 30),
        std::make_unique<AudioParameterInt> (ParameterID { "velocityMax", 1 }, "Velocity max", 1, 127, 127),
        std::make_unique<AudioParameterFloat> (ParameterID { "velocityCurve", 1 }, "Velocity curve",
            NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (std::abs (v) < 0.005f ? 0.0f : v, 2); })),
        std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity",
            NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })),
        std::make_unique<AudioParameterFloat> (ParameterID { "retrigger", 1 }, "Retrigger",
            skewed (5.0f, 500.0f, 50.0f), 50.0f, AudioParameterFloatAttributes().withStringFromValueFunction (ms)),
        std::make_unique<AudioParameterFloat> (ParameterID { "noteLength", 1 }, "Note length",
            skewed (5.0f, 1000.0f, 100.0f), 50.0f, AudioParameterFloatAttributes().withStringFromValueFunction (ms)),
        std::make_unique<AudioParameterInt> (ParameterID { "channel", 1 }, "MIDI channel", 1, 16, 1),
        std::make_unique<AudioParameterFloat> (ParameterID { "highPass", 1 }, "Detect high-pass",
            skewed (highPassOff, 5000.0f, 200.0f), highPassOff,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("Off") : hz (v); })),
        std::make_unique<AudioParameterFloat> (ParameterID { "lowPass", 1 }, "Detect low-pass",
            skewed (200.0f, lowPassOff, 2000.0f), lowPassOff,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v > 20000.0f ? String ("Off") : hz (v); })),
        std::make_unique<AudioParameterBool> (ParameterID { "listen", 1 }, "Listen", false),
    };
}
} // namespace

HitToMIDIProcessor::HitToMIDIProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo())
                          .withOutput ("Output", juce::AudioChannelSet::stereo())),
      params (*this, nullptr, "HitToMIDI", createLayout())
{
    startTimerHz (30);
}

juce::AudioProcessorEditor* HitToMIDIProcessor::createEditor()
{
    return new HitToMIDIEditor (*this);
}

bool HitToMIDIProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto out = layout.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && layout.getMainInputChannelSet() == out;
}

htm::DetectorSettings HitToMIDIProcessor::readSettings() const
{
    htm::DetectorSettings s;
    s.thresholdDb = threshold;
    s.sensitivity = sensitivity / 100.0;
    s.retriggerMs = retrigger;
    s.highPassHz = highPass < 20.0f ? 0.0 : (double) highPass;
    s.lowPassHz = lowPass > 20000.0f ? 0.0 : (double) lowPass;
    s.fixedVelocity = velocityMode > 0.5f;
    s.velocityMin = (int) velocityMin;
    s.velocityMax = (int) velocityMax;
    s.velocityCurve = velocityCurve;
    return s;
}

void HitToMIDIProcessor::prepareToPlay (double newSampleRate, int maxBlockSize)
{
    sampleRate = newSampleRate;
    detector.prepare (sampleRate, readSettings());
    listenBuffer.setSize (1, maxBlockSize);
    processed = 0;
    noteOffIn = -1;
    displayPointSamples = (int) std::lround (displayPointSeconds * sampleRate);
}

void HitToMIDIProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const int n = audio.getNumSamples();

    detector.setSettings (readSettings());

    if (learning)
        for (const auto m : midi)
            if ((m.data[0] & 0xf0) == 0x90 && m.numBytes == 3 && m.data[2] > 0)
            {
                learnedNote = m.data[1];
                learning = false;
                break;
            }

    std::optional<double> blockPpq;
    if (const auto pos = getPlayHead() != nullptr ? getPlayHead()->getPosition() : std::nullopt)
    {
        if (const auto hostBpm = pos->getBpm())
            bpm = *hostBpm;
        if (const auto ppq = pos->getPpqPosition(); ppq && pos->getIsPlaying())
            blockPpq = *ppq;
    }
    if (blockPpq)
    {
        if (*blockPpq < lastPpq)
            pushCapture ({ 0.0, 0 });
        lastPpq = *blockPpq;
    }
    const double qnPerSample = bpm / 60.0 / sampleRate;

    const int noteNumber = (int) note;
    const int midiChannel = (int) channel;
    const int noteSamples = (int) std::lround (noteLength * sampleRate / 1000.0);

    listenBuffer.setSize (1, n, false, false, true);
    numBlockHits = 0;

    detector.process (audio.getArrayOfReadPointers(), audio.getNumChannels(), n, [&] (const htm::Hit& hit)
    {
        const auto at = (int) (hit.emitted - processed);
        if (noteOffIn >= 0)
            midi.addEvent (juce::MidiMessage::noteOff (heldChannel, heldNote), std::min (noteOffIn, at));
        midi.addEvent (juce::MidiMessage::noteOn (midiChannel, noteNumber, (juce::uint8) hit.velocity), at);
        heldNote = noteNumber;
        heldChannel = midiChannel;
        noteOffIn = at + noteSamples;

        if (numBlockHits < (int) blockHits.size())
            blockHits[(size_t) numBlockHits++] = { at, hit.velocity };

        if (blockPpq)
            if (const auto ppq = *blockPpq + (double) (hit.onset - processed) * qnPerSample; ppq >= 0.0)
                pushCapture ({ ppq, hit.velocity });
    }, listenBuffer.getWritePointer (0));

    if (noteOffIn >= 0 && noteOffIn < n)
    {
        midi.addEvent (juce::MidiMessage::noteOff (heldChannel, heldNote), noteOffIn);
        noteOffIn = -1;
    }
    else if (noteOffIn >= 0)
    {
        noteOffIn -= n;
    }

    const auto* detection = listenBuffer.getReadPointer (0);
    for (int i = 0, h = 0; i < n; ++i)
    {
        for (; h < numBlockHits && blockHits[(size_t) h].first == i; ++h)
            displayVelocity = std::max (displayVelocity, blockHits[(size_t) h].second);
        displayPeak = std::max (displayPeak, std::abs (detection[i]));

        if (++displayFill >= displayPointSamples)
        {
            displayFifo.write (1).forEach ([&] (int f) { displayData[(size_t) f] = { displayPeak, displayVelocity }; });
            displayFill = displayVelocity = 0;
            displayPeak = 0.0f;
        }
    }

    if (listen > 0.5f)
        for (int c = 0; c < audio.getNumChannels(); ++c)
            audio.copyFrom (c, 0, listenBuffer, 0, 0, n);

    processed += n;
}

void HitToMIDIProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer& midi)
{
    if (noteOffIn >= 0)
        midi.addEvent (juce::MidiMessage::noteOff (heldChannel, heldNote), 0);
    noteOffIn = -1;
}

void HitToMIDIProcessor::pushCapture (CapturedHit hit)
{
    fifo.write (1).forEach ([&] (int i) { fifoData[(size_t) i] = hit; });
}

void HitToMIDIProcessor::collectCapture()
{
    fifo.read (fifo.getNumReady()).forEach ([this] (int i)
    {
        const auto hit = fifoData[(size_t) i];
        if (hit.velocity == 0)
            capture.clear();
        else
            capture.push_back (hit);
        analysisFailed = false;
    });

    const std::scoped_lock lock (analysisLock);
    if (analysed)
    {
        analysisFailed = ! *analysed;
        if (*analysed)
            capture = std::move (**analysed);
        analysed.reset();
        analysing = false;
    }
}

void HitToMIDIProcessor::clearCapture()
{
    capture.clear();
    stopAnalysis();
}

void HitToMIDIProcessor::stopAnalysis()
{
    const std::scoped_lock lock (analysisLock);
    ++analysisId;
    analysed.reset();
    analysing = analysisFailed = false;
}

std::vector<uint8_t> HitToMIDIProcessor::captureAsMidiFile() const
{
    const double lengthQn = noteLength / 1000.0 * bpm / 60.0;
    std::vector<htm::MidiNote> notes;
    for (size_t i = 0; i < capture.size(); ++i)
    {
        // Like the live output, a note ends at the next hit.
        const auto length = i + 1 < capture.size() ? std::min (lengthQn, capture[i + 1].ppq - capture[i].ppq) : lengthQn;
        notes.push_back ({ capture[i].ppq, length, (int) note, capture[i].velocity, (int) channel });
    }
    return htm::writeMidiFile (notes, bpm);
}

void HitToMIDIProcessor::analyseFile (const juce::File& file)
{
    stopAnalysis();
    analysing = true;
    analysisPool.addJob ([this, file, id = analysisId.load(), settings = readSettings(), tempo = bpm.load()]
    {
        const auto result = ::analyseFile (file, settings, [this, id] { return analysisId != id; });

        std::optional<std::vector<CapturedHit>> hits;
        if (result)
        {
            hits.emplace();
            for (const auto& h : result->hits)
                hits->push_back ({ (double) h.onset / result->sampleRate * tempo / 60.0, h.velocity });
        }

        const std::scoped_lock lock (analysisLock);
        if (analysisId == id)
            analysed = std::move (hits);
    });
}

void HitToMIDIProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (const auto xml = params.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void HitToMIDIProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        params.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HitToMIDIProcessor();
}
