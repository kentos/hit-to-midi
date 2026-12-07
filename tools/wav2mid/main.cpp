#include "AnalyseFile.h"
#include "MidiFile.h"

#include <iostream>

int main (int argc, char* argv[])
{
    const juce::ArgumentList args (argc, argv);
    if (args.size() < 2)
    {
        std::cerr << "usage: wav2mid <in.wav> <out.mid> [--note 36] [--threshold -24] [--sensitivity 50]\n"
                     "               [--retrigger 50] [--length 50] [--channel 1] [--bpm 120] [--hp Hz] [--lp Hz]\n";
        return 1;
    }

    // JUCE reads a long option's value only from "--name=value", and treats "-24" as an option.
    auto option = [&] (const char* name, double fallback)
    {
        for (int i = 2; i + 1 < args.size(); ++i)
            if (args[i].text == name)
                return args[i + 1].text.getDoubleValue();
        return fallback;
    };

    htm::DetectorSettings s;
    s.thresholdDb = option ("--threshold", s.thresholdDb);
    s.sensitivity = option ("--sensitivity", s.sensitivity * 100.0) / 100.0;
    s.retriggerMs = option ("--retrigger", s.retriggerMs);
    s.highPassHz = option ("--hp", 0.0);
    s.lowPassHz = option ("--lp", 0.0);
    const auto note = (int) option ("--note", 36);
    const auto channel = (int) option ("--channel", 1);
    const auto lengthMs = option ("--length", 50.0);
    const auto bpm = option ("--bpm", 120.0);

    const auto analysis = analyseFile (args[0].resolveAsExistingFile(), s);
    if (! analysis)
    {
        std::cerr << "cannot read " << args[0].text << "\n";
        return 1;
    }

    std::vector<htm::MidiNote> notes;
    for (const auto& h : analysis->hits)
        notes.push_back ({ (double) h.onset / analysis->sampleRate * bpm / 60.0, lengthMs / 1000.0 * bpm / 60.0, note, h.velocity, channel });

    const auto bytes = htm::writeMidiFile (notes, bpm);
    if (! args[1].resolveAsFile().replaceWithData (bytes.data(), bytes.size()))
    {
        std::cerr << "cannot write " << args[1].text << "\n";
        return 1;
    }

    std::cout << notes.size() << " hits\n";
    return 0;
}
