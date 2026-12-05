# HitToMIDI user guide

HitToMIDI is an audio insert plugin. It finds the hits in a drum track and turns each hit into a MIDI note that you choose. The audio passes through unchanged.

## Install

1. Open `HitToMIDI-<version>.pkg` and follow the steps. It installs:
   - VST3: `/Library/Audio/Plug-Ins/VST3/HitToMIDI.vst3`
   - AU: `/Library/Audio/Plug-Ins/Components/HitToMIDI.component`
   - Standalone app: `/Applications/HitToMIDI.app`
2. If you built the plugin yourself before, remove the copies in `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`. If you do not, LUNA shows the plugin two times.

If macOS blocks a package that is not notarized, right-click the package and select Open.

## LUNA setup

1. Quit LUNA and start it again, so that it finds the plugin.
2. In LUNA settings, make sure VST3 is enabled. You can use the VST3 or the AU.
3. Add HitToMIDI as an insert on the drum track, for example the kick.

LUNA cannot send the live MIDI output of an insert to an instrument track. In LUNA, use Capture (below).

## Capture a drum track (LUNA)

1. Set **Note** to the pad of your drum sampler, for example C1 (36) for a kick. You can also click **Learn** and play the note.
2. Set the detection filter:
   - Kick: **Low-pass** at about 200 Hz.
   - Snare: **High-pass** at about 150 Hz.
   - Hi-hat: **High-pass** at about 5 kHz.
3. Turn on **Listen** to hear the filtered signal that the detector uses. Turn it off when you are done.
4. Play the track. Drag up or down on the level display to set the **Threshold**. Put it above the bleed and below the hits. Each detected hit shows an orange marker.
5. Play the part from bar 1 to the end. The hit count goes up.
6. Drag **Drag MIDI** to the empty area below the last track. LUNA makes a new instrument track, named after the note (for example "HitToMIDI C1"), with the notes aligned to the audio.

You can also drop the clip on an existing instrument track. Then drop it at **bar 1**, because the clip always starts at bar 1.

The capture starts again when you play from an earlier position. **Clear** removes all captured hits. The session does not save the captured hits, so drag the clip before you close the session.

You can change Note, MIDI channel and Note length after the capture. The next drag uses the new values.

## Analyse an audio file

Drag a WAV or AIFF file from Finder onto the plugin window. The plugin analyses the file with the current settings, at the session tempo. The file start is bar 1. Then drag the MIDI below the tracks as usual. You can also drag the MIDI to the Finder to save a `.mid` file.

## Live MIDI (other hosts)

In hosts that can route the MIDI output of a plugin (REAPER, Ableton Live, Bitwig), HitToMIDI sends each note live, about 3 ms after the hit. Send the MIDI from the HitToMIDI track to a track with a sampler.

## Parameters

| Parameter | What it does |
|---|---|
| Note | The MIDI note for each hit |
| Threshold | The minimum level for a hit |
| Velocity | Dynamic: velocity follows the hit level. Fixed: every hit gets Vel max |
| Vel min, Vel max | The velocity range. A hit at the threshold gets Vel min, a hit at 0 dBFS gets Vel max |
| Curve | Below 0: soft hits get higher velocities. Above 0: you must hit harder for a high velocity |
| Sensitivity | How sudden a level jump must be to count as a hit. Increase it if soft hits are missed |
| Retrigger | The minimum time between two hits. Increase it if one hit gives two notes |
| Length | The length of each MIDI note |
| Channel | The MIDI channel |
| High-pass, Low-pass | The filter for the detection signal only. The audio does not change |
| Listen | Replaces the output with the detection signal |

## Problems

| Problem | What to do |
|---|---|
| Hits are missed | Decrease Threshold or increase Sensitivity |
| One hit gives two notes | Increase Retrigger |
| Bleed from other drums gives notes | Increase Threshold, or set the filter closer to the drum |
| The clip does not align | Drop it below the tracks, or at bar 1 of an existing track |
| The plugin shows two times in LUNA | Remove the copies in `~/Library/Audio/Plug-Ins` |

## wav2mid (terminal)

`wav2mid` converts an audio file to a `.mid` file with the same detector:

```sh
wav2mid kick.wav kick.mid --note 36 --threshold -24 --lp 200 --bpm 120
```
