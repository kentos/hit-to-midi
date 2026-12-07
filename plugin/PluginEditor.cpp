#include "PluginEditor.h"
#include "AnalyseFile.h"

namespace
{
const juce::Colour accent { 0xff4fc3f7 };
const juce::Colour hitColour { 0xffffb74d };
constexpr float minDb = -60.0f;
constexpr double displaySeconds = 3.0;
} // namespace

//==============================================================================
LevelDisplay::LevelDisplay (HitToMIDIProcessor& p)
    : hitToMidi (p),
      points ((size_t) (displaySeconds / HitToMIDIProcessor::displayPointSeconds)),
      threshold (*p.params.getParameter ("threshold"), [this] (float db) { thresholdDb = db; repaint(); })
{
    threshold.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void LevelDisplay::update()
{
    bool changed = false;
    hitToMidi.readDisplay ([&] (const HitToMIDIProcessor::DisplayPoint& point)
    {
        points[head] = point;
        head = (head + 1) % points.size();
        changed = true;
    });
    if (changed)
        repaint();
}

float LevelDisplay::yForDb (float db) const
{
    return juce::jmap (juce::jlimit (minDb, 0.0f, db), minDb, 0.0f, (float) getHeight(), 0.0f);
}

void LevelDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setFont (11.0f);
    for (auto db : { -48.0f, -36.0f, -24.0f, -12.0f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine ((int) yForDb (db), 0.0f, bounds.getWidth());
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawText (juce::String ((int) db), 4, (int) yForDb (db) - 12, 30, 12, juce::Justification::left);
    }

    const auto columnWidth = bounds.getWidth() / (float) points.size();
    juce::Path level;
    level.startNewSubPath (0.0f, bounds.getBottom());
    for (size_t k = 0; k < points.size(); ++k)
        level.lineTo ((float) k * columnWidth, yForDb (juce::Decibels::gainToDecibels (points[(head + k) % points.size()].peak, minDb)));
    level.lineTo (bounds.getRight(), bounds.getBottom());
    level.closeSubPath();
    g.setColour (accent.withAlpha (0.35f));
    g.fillPath (level);

    g.setColour (hitColour);
    for (size_t k = 0; k < points.size(); ++k)
        if (const auto velocity = points[(head + k) % points.size()].velocity; velocity > 0)
        {
            const auto x = (float) k * columnWidth;
            const auto top = bounds.getBottom() - bounds.getHeight() * (float) velocity / 127.0f;
            g.drawLine (x, bounds.getBottom(), x, top, 2.0f);
            g.fillEllipse (x - 3.0f, top - 3.0f, 6.0f, 6.0f);
        }

    const auto y = yForDb (thresholdDb);
    g.setColour (accent);
    g.drawLine (0.0f, y, bounds.getRight(), y, 1.5f);
    g.drawText (juce::String (thresholdDb, 1) + " dB", getLocalBounds().removeFromRight (60).withY ((int) y - 14).withHeight (12),
                juce::Justification::right);
}

void LevelDisplay::mouseDown (const juce::MouseEvent& e)
{
    threshold.beginGesture();
    mouseDrag (e);
}

void LevelDisplay::mouseDrag (const juce::MouseEvent& e)
{
    threshold.setValueAsPartOfGesture (juce::jmap ((float) e.y, (float) getHeight(), 0.0f, minDb, 0.0f));
}

void LevelDisplay::mouseUp (const juce::MouseEvent&)
{
    threshold.endGesture();
}

//==============================================================================
HitToMIDIEditor::LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::thumbColourId, accent);
    setColour (juce::TextButton::buttonOnColourId, accent.darker (0.3f));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

juce::Label* HitToMIDIEditor::LookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (juce::FontOptions (slider.getProperties().contains ("large") ? 22.0f : 11.0f));
    return label;
}

HitToMIDIEditor::HitToMIDIEditor (HitToMIDIProcessor& p)
    : AudioProcessorEditor (p),
      hitToMidi (p),
      display (p),
      noteAttachment (p.params, "note", note),
      listenAttachment (p.params, "listen", listen)
{
    setLookAndFeel (&lookAndFeel);

    title.setText ("HitToMIDI", juce::dontSendNotification);
    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    liveInfo.setText ("Live MIDI out works in REAPER, Live and Bitwig. In LUNA, capture and drag.", juce::dontSendNotification);
    liveInfo.setFont (juce::FontOptions (11.0f));
    liveInfo.setJustificationType (juce::Justification::right);
    liveInfo.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.5f));

    noteLabel.setText ("Note", juce::dontSendNotification);
    velocityLabel.setText ("Velocity", juce::dontSendNotification);
    note.getProperties().set ("large", true);
    note.setSliderStyle (juce::Slider::IncDecButtons);
    note.setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
    note.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 110, 32);
    learn.setClickingTogglesState (true);
    learn.onClick = [this] { hitToMidi.learning = learn.getToggleState(); };

    setUpKnob (threshold, "threshold", "Threshold", true);

    velocityMode.addItemList (p.params.getParameter ("velocityMode")->getAllValueStrings(), 1);
    velocityModeAttachment = std::make_unique<APVTS::ComboBoxAttachment> (p.params, "velocityMode", velocityMode);

    const std::pair<const char*, const char*> secondaryParams[] = {
        { "velocityMin", "Vel min" }, { "velocityMax", "Vel max" }, { "velocityCurve", "Curve" },
        { "sensitivity", "Sensitivity" }, { "retrigger", "Retrigger" }, { "noteLength", "Length" },
        { "channel", "Channel" }, { "highPass", "High-pass" }, { "lowPass", "Low-pass" },
    };
    for (size_t i = 0; i < secondary.size(); ++i)
        setUpKnob (secondary[i], secondaryParams[i].first, secondaryParams[i].second, false);

    status.setFont (juce::FontOptions (13.0f));
    clear.onClick = [this] { hitToMidi.clearCapture(); };
    dragHandle.onDragStart = [this] { dragOut(); };

    for (auto* c : std::initializer_list<juce::Component*> { &title, &liveInfo, &display, &noteLabel, &note, &learn,
                                                            &velocityLabel, &velocityMode, &listen, &status, &clear, &dragHandle })
        addAndMakeVisible (c);

    setResizable (true, true);
    setResizeLimits (520, 320, 1400, 900);
    setSize (560, 340);
    timerCallback();
    startTimerHz (60);
}

HitToMIDIEditor::~HitToMIDIEditor()
{
    hitToMidi.learning = false;
    setLookAndFeel (nullptr);
}

void HitToMIDIEditor::setUpKnob (Knob& knob, const char* paramId, const juce::String& name, bool large)
{
    if (large)
        knob.slider.getProperties().set ("large", true);
    knob.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    knob.slider.setTextBoxStyle (large ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow, false, large ? 90 : 56, large ? 28 : 14);
    knob.label.setText (name, juce::dontSendNotification);
    knob.label.setFont (juce::FontOptions (large ? 15.0f : 11.0f));
    knob.label.setJustificationType (large ? juce::Justification::left : juce::Justification::centred);
    knob.attachment = std::make_unique<APVTS::SliderAttachment> (hitToMidi.params, paramId, knob.slider);
    addAndMakeVisible (knob.slider);
    addAndMakeVisible (knob.label);
}

void HitToMIDIEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void HitToMIDIEditor::paintOverChildren (juce::Graphics& g)
{
    if (fileOver)
    {
        g.setColour (accent);
        g.drawRect (getLocalBounds(), 3);
    }
}

void HitToMIDIEditor::resized()
{
    auto area = getLocalBounds().reduced (8);

    auto header = area.removeFromTop (22);
    title.setBounds (header.removeFromLeft (110));
    liveInfo.setBounds (header);

    auto capture = area.removeFromBottom (34);
    dragHandle.setBounds (capture.removeFromRight (120));
    capture.removeFromRight (6);
    clear.setBounds (capture.removeFromRight (60));
    status.setBounds (capture);
    area.removeFromBottom (6);

    auto row = area.removeFromBottom (juce::jlimit (66, 120, getHeight() / 5));
    const auto itemWidth = row.getWidth() / (int) (secondary.size() + 1);
    for (auto& knob : secondary)
    {
        auto item = row.removeFromLeft (itemWidth);
        knob.label.setBounds (item.removeFromTop (14));
        knob.slider.setBounds (item);
    }
    listen.setBounds (row.withSizeKeepingCentre (row.getWidth(), 24));
    area.removeFromBottom (6);

    auto controls = area.removeFromRight (190);
    area.removeFromRight (8);
    display.setBounds (area);

    noteLabel.setBounds (controls.removeFromTop (18));
    auto noteRow = controls.removeFromTop (34);
    learn.setBounds (noteRow.removeFromRight (52).reduced (0, 4));
    note.setBounds (noteRow);
    controls.removeFromTop (6);

    threshold.label.setBounds (controls.removeFromTop (18));
    threshold.slider.setBounds (controls.removeFromTop (juce::jlimit (48, 90, controls.getHeight() - 48)));
    controls.removeFromTop (4);

    velocityLabel.setBounds (controls.removeFromTop (18));
    velocityMode.setBounds (controls.removeFromTop (24));
}

void HitToMIDIEditor::timerCallback()
{
    display.update();

    if (const auto learned = hitToMidi.learnedNote.exchange (-1); learned >= 0)
    {
        auto* param = hitToMidi.params.getParameter ("note");
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) learned));
        param->endChangeGesture();
    }
    learn.setToggleState (hitToMidi.learning, juce::dontSendNotification);

    const auto count = (int) hitToMidi.getCapture().size();
    status.setText (fileOver                  ? "Drop to analyse the file"
                    : hitToMidi.isAnalysing() ? "Analysing..."
                    : hitToMidi.hasAnalysisFailed() ? "Cannot read the file"
                    : count == 0              ? "Play to capture hits, or drop an audio file here"
                                              : juce::String (count) + (count == 1 ? " hit" : " hits") + " captured\nDrag below the tracks for a new track",
                    juce::dontSendNotification);
    if (dragHandle.isEnabled() != (count > 0))
    {
        dragHandle.setEnabled (count > 0);
        dragHandle.repaint();
    }
}

void HitToMIDIEditor::dragOut()
{
    if (hitToMidi.getCapture().empty())
        return;

    const auto bytes = hitToMidi.captureAsMidiFile();
    // LUNA names the new track after the file, so each drag gets its own folder to keep the name clean.
    const auto noteName = juce::MidiMessage::getMidiNoteName ((int) *hitToMidi.params.getRawParameterValue ("note"), true, true, 3);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("HitToMIDI")
                          .getNonexistentChildFile ("drag", {}, false)
                          .getChildFile ("HitToMIDI " + noteName + ".mid");
    if (file.getParentDirectory().createDirectory() && file.replaceWithData (bytes.data(), bytes.size()))
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

bool HitToMIDIEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && canAnalyse (juce::File (files[0]));
}

void HitToMIDIEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    fileOver = true;
    repaint();
}

void HitToMIDIEditor::fileDragExit (const juce::StringArray&)
{
    fileOver = false;
    repaint();
}

void HitToMIDIEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileOver = false;
    repaint();
    hitToMidi.analyseFile (juce::File (files[0]));
}

void HitToMIDIEditor::DragHandle::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (accent.withAlpha (isEnabled() ? 1.0f : 0.25f));
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (juce::Colours::black.withAlpha (isEnabled() ? 0.85f : 0.5f));
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("Drag MIDI", bounds, juce::Justification::centred);
}

void HitToMIDIEditor::DragHandle::mouseDrag (const juce::MouseEvent& e)
{
    if (! started && e.getDistanceFromDragStart() > 4)
    {
        started = true;
        onDragStart();
    }
}
