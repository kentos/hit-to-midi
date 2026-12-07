#pragma once

#include "Detector.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <mutex>
#include <optional>

class HitToMIDIProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    struct CapturedHit
    {
        double ppq; // timeline position in quarter notes
        int velocity;
    };

    struct DisplayPoint
    {
        float peak;   // of the detection signal over displayPointSeconds
        int velocity; // of a hit reported in this period, 0 = none
    };
    static constexpr double displayPointSeconds = 0.005;

    HitToMIDIProcessor();
    ~HitToMIDIProcessor() override { ++analysisId; }

    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void prepareToPlay (double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState params;

    // Capture store, message thread only.
    void collectCapture();
    const std::vector<CapturedHit>& getCapture() const { return capture; }
    void clearCapture()
    {
        capture.clear();
        analysisFailed = false;
    }
    std::vector<uint8_t> captureAsMidiFile() const;
    void analyseFile (const juce::File&);
    bool isAnalysing() const { return analysing; }
    bool hasAnalysisFailed() const { return analysisFailed; }

    template <typename Callback>
    void readDisplay (Callback&& callback)
    {
        displayFifo.read (displayFifo.getNumReady()).forEach ([&] (int i) { callback (displayData[(size_t) i]); });
    }

    // Learn: the audio thread sets learnedNote from the next incoming note-on.
    std::atomic<bool> learning { false };
    std::atomic<int> learnedNote { -1 };

private:
    void timerCallback() override { collectCapture(); }
    void pushCapture (CapturedHit);

    htm::DetectorSettings readSettings() const;

    std::atomic<float>& note = *params.getRawParameterValue ("note");
    std::atomic<float>& threshold = *params.getRawParameterValue ("threshold");
    std::atomic<float>& velocityMode = *params.getRawParameterValue ("velocityMode");
    std::atomic<float>& velocityMin = *params.getRawParameterValue ("velocityMin");
    std::atomic<float>& velocityMax = *params.getRawParameterValue ("velocityMax");
    std::atomic<float>& velocityCurve = *params.getRawParameterValue ("velocityCurve");
    std::atomic<float>& sensitivity = *params.getRawParameterValue ("sensitivity");
    std::atomic<float>& retrigger = *params.getRawParameterValue ("retrigger");
    std::atomic<float>& noteLength = *params.getRawParameterValue ("noteLength");
    std::atomic<float>& channel = *params.getRawParameterValue ("channel");
    std::atomic<float>& highPass = *params.getRawParameterValue ("highPass");
    std::atomic<float>& lowPass = *params.getRawParameterValue ("lowPass");
    std::atomic<float>& listen = *params.getRawParameterValue ("listen");

    htm::Detector detector;
    juce::AudioBuffer<float> listenBuffer;
    double sampleRate = 44100.0;
    juce::int64 processed = 0;

    int noteOffIn = -1; // samples from block start until the held note ends, -1 = no note held
    int heldNote = 0, heldChannel = 1;

    // A hit with velocity 0 tells the capture store to restart.
    static constexpr int fifoSize = 4096;
    juce::AbstractFifo fifo { fifoSize };
    std::array<CapturedHit, fifoSize> fifoData {};
    std::atomic<double> bpm { 120.0 };
    double lastPpq = 0.0;

    static constexpr int displayFifoSize = 2048;
    juce::AbstractFifo displayFifo { displayFifoSize };
    std::array<DisplayPoint, displayFifoSize> displayData {};
    int displayPointSamples = 240, displayFill = 0, displayVelocity = 0;
    float displayPeak = 0.0f;
    std::array<std::pair<int, int>, 128> blockHits {}; // sample offset and velocity of this block's hits
    int numBlockHits = 0;

    std::vector<CapturedHit> capture;
    std::mutex analysisLock;
    std::optional<std::vector<CapturedHit>> analysed;
    std::atomic<bool> analysing { false }, analysisFailed { false };
    std::atomic<int> analysisId { 0 }; // a job stops when a newer one starts or the processor is destroyed
    juce::ThreadPool analysisPool { juce::ThreadPoolOptions().withNumberOfThreads (1) };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitToMIDIProcessor)
};
