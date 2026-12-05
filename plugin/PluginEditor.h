#pragma once

#include "PluginProcessor.h"

class LevelDisplay final : public juce::Component
{
public:
    explicit LevelDisplay (HitToMIDIProcessor&);

    void update(); // reads new points from the processor
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    float yForDb (float db) const;

    HitToMIDIProcessor& hitToMidi;
    std::vector<HitToMIDIProcessor::DisplayPoint> points;
    size_t head = 0;
    float thresholdDb = -24.0f;
    juce::ParameterAttachment threshold;
};

class HitToMIDIEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit HitToMIDIEditor (HitToMIDIProcessor&);
    ~HitToMIDIEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct LookAndFeel final : juce::LookAndFeel_V4
    {
        LookAndFeel();
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    struct DragHandle final : juce::Component
    {
        std::function<void()> onDragStart;
        bool started = false;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { started = false; }
        void mouseDrag (const juce::MouseEvent&) override;
    };

    void timerCallback() override;
    void dragOut();
    void setUpKnob (Knob&, const char* paramId, const juce::String& name, bool large);

    LookAndFeel lookAndFeel;
    HitToMIDIProcessor& hitToMidi;

    juce::Label title, liveInfo;
    LevelDisplay display;

    juce::Label noteLabel, velocityLabel;
    juce::Slider note;
    juce::TextButton learn { "Learn" };
    Knob threshold;
    juce::ComboBox velocityMode;
    std::array<Knob, 9> secondary;
    juce::ToggleButton listen { "Listen" };

    juce::Label status;
    juce::TextButton clear { "Clear" };
    DragHandle dragHandle;
    bool fileOver = false;

    APVTS::SliderAttachment noteAttachment;
    APVTS::ButtonAttachment listenAttachment;
    std::unique_ptr<APVTS::ComboBoxAttachment> velocityModeAttachment;
};
