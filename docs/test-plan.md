# Test plan: Phases 0 to 5

The plugin detects hits, sends MIDI live (Phase 2), captures hits for drag-out (Phase 3), has its own interface (Phase 4), and has an installer (Phase 5).

## 1. Automated tests

```sh
cd ~/Github/hit-to-midi
ctest --test-dir build
```

Expected: `100% tests passed out of 13`. One test saves and restores the state of all parameters. The processor tests check that the MIDI output is the same for buffer sizes from 32 to 2048, and that captured hits are less than 1 ms from the beat at 60, 120 and 174 bpm.

## 2. Plugin in LUNA

Do each step with the VST3 and with the AU.

| # | Step | Expected | VST3 | AU |
|---|---|---|---|---|
| 2.1 | Add HitToMIDI as an insert on the BD track | Plugin loads, window opens | | |
| 2.2 | Play, then bypass the plugin and play again | Audio sounds the same in both cases | | |
| 2.3 | Save the session, close it, open it again | Plugin is still on the track, no error | | |
| 2.4 | Remove the plugin while the transport plays | No crash, audio continues | | |
| 2.5 | Put the plugin on a mono track | Plugin loads | | |
| 2.6 | Set Detect low-pass to 150 Hz, turn on Listen, play | You hear only the low part of the kick | | |
| 2.7 | Turn off Listen | Normal audio again | | |
| 2.8 | Change Threshold and Note, save, close and open the session | Values are kept | | |

## 3. Capture in LUNA

This is the main workflow. Do it with the VST3 and the AU, at 60, 120 and 174 bpm. Use a BD recording that is aligned to the grid, or the click: record the LUNA click to an audio track.

| # | Step | Expected | 60 | 120 | 174 |
|---|---|---|---|---|---|
| 3.1 | Set the session tempo. Add HitToMIDI to the BD track, Detect low-pass 200 Hz | | | | |
| 3.2 | Play from bar 1 to the end of the part | Hit count goes up while it plays | | | |
| 3.3 | Stop, play again from bar 1 | Count starts again from 0 (no doubled hits) | | | |
| 3.4 | Drag "Drag MIDI" to the empty area below the last track | A new instrument track named "HitToMIDI C1" appears | | | |
| 3.5 | Zoom in on 5 hits | Each note starts at its transient (less than 1 ms) | | | |
| 3.6 | Change Note to D1 (38), drag below the tracks again | New track "HitToMIDI D1" with note D1, same positions | | | |
| 3.7 | Clear | Count is 0, Drag MIDI is grey | | | |
| 3.8 | Drag a WAV file from Finder onto the plugin window | "Analysing...", then a hit count | | | |
| 3.9 | Drag MIDI below the tracks | New track, notes match the file from bar 1 | | | |
| 3.10 | Drag MIDI to the Finder desktop | A .mid file is saved | | | |

Notes:
- The clip always starts at bar 1 (session start). Below the tracks, LUNA places it there. On an existing track, drop it at bar 1.
- A dropped file is analysed at the session tempo, and its start is bar 1.
- If notes are late or early by a fixed amount in 3.5, write down by how much. Other plugins on the track before HitToMIDI can cause this.

## 4. Interface in LUNA

| # | Step | Expected | Result |
|---|---|---|---|
| 4.1 | Play the BD track | Level display scrolls smoothly, an orange marker shows on each kick | |
| 4.2 | Compare a loud kick with a soft kick | The loud kick has a higher marker | |
| 4.3 | Drag up and down on the level display | Threshold line and Threshold knob move together, LUNA records it as automation if armed | |
| 4.4 | Set Threshold above the kicks | No more markers, hit count stops | |
| 4.5 | Click Learn, play a note on a MIDI keyboard or the LUNA on-screen keyboard routed to the track | Note changes to the note you played, Learn turns off | |
| 4.6 | Drag the bottom-right corner of the window | Window resizes, nothing overlaps | |
| 4.7 | Close and open the window while playing | No glitch in the audio | |
| 4.8 | Drag a WAV file over the window | Blue border and "Drop to analyse the file" | |

4.5 can fail in LUNA if LUNA does not send MIDI to an insert on an audio track. Then set Note with the + and - buttons or by dragging the note box up and down.

## 5. wav2mid with your recordings

Export the BD track as a WAV file that starts at the session start (bar 1). Do the same for SN.

```sh
W=build/tools/wav2mid/wav2mid_artefacts/Release/wav2mid
$W ~/Desktop/BD.wav ~/Desktop/BD.mid --note 36 --lp 150 --bpm 120
$W ~/Desktop/SN.wav ~/Desktop/SN.mid --note 38 --hp 150 --bpm 120
```

Use the session tempo for `--bpm`. The tool writes the number of hits it found.

Drag each `.mid` file to an instrument track in LUNA at bar 1, then do these checks:

| # | Check | Expected | BD | SN |
|---|---|---|---|---|
| 5.1 | Count the hits in the audio and compare with the tool output | Same number | | |
| 5.2 | Zoom in on 5 hits | Each note starts at the start of its transient (less than 1 ms difference) | | |
| 5.3 | Look for notes where there is no hit | None | | |
| 5.4 | Look for hits with no note | None | | |
| 5.5 | Compare a loud hit with a soft hit | The loud hit has a higher velocity | | |
| 5.6 | Play the instrument track together with the audio | Sample plays in time, no flams | | |

If 5.3 or 5.4 fails, run the tool again with other values and write down the values that work:

- Missed hits: lower `--threshold` (for example `-30`) or raise `--sensitivity` (for example `70`).
- Extra hits: raise `--threshold`, lower `--sensitivity`, or raise `--retrigger` (for example `100`).
- SN hits on the BD track (bleed): use a lower `--lp`, for example `120`.

Values that work: BD `__________`  SN `__________`

## 6. Live MIDI in REAPER

LUNA cannot receive live MIDI from an insert, so use REAPER (free 60-day trial, reaper.fm).

1. Track 1: import the BD WAV. Add HitToMIDI (VST3) as an FX.
2. Track 2: add ReaSamplOmatic5000 with a kick sample. In its settings, set Mode to "Sample (ignores MIDI note)".
3. Track 1: in the routing window, add a send to track 2. Set "Audio" to None and "MIDI" to All.
4. Play.

| # | Check | Expected | Result |
|---|---|---|---|
| 6.1 | Listen to track 2 | Sample plays on each kick, in time | |
| 6.2 | Set the buffer size to 32, then 2048 (Preferences > Audio > Device) | Timing does not change | |
| 6.3 | Track 1: right-click the record button, select "Record: output (MIDI)", arm and record | Recorded notes are about 3 ms after each kick | |
| 6.4 | Change Note, MIDI channel, Velocity mode and Note length | The recorded MIDI changes as expected | |
| 6.5 | Bypass the plugin while a note plays | No stuck note | |
| 6.6 | Automate Threshold | Plugin follows the automation | |

## 7. Installer

| # | Step | Expected | Result |
|---|---|---|---|
| 7.1 | Run `tools/package.sh` | Ends with `Built dist/HitToMIDI-1.0.1.pkg` | works |
| 7.2 | Remove `HitToMIDI.vst3` and `HitToMIDI.component` from `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components` | | works |
| 7.3 | Open the pkg and install | Installer completes | works |
| 7.4 | Start LUNA, open a session that used HitToMIDI | Plugin loads once, with its saved settings | works |
| 7.5 | Open `/Applications/HitToMIDI.app` | Standalone window opens | works |

To build for development again after 7.2, run `cmake --build --preset macos-universal`. It copies the plugins to `~/Library` again, and then LUNA shows two copies. Use one or the other.

## 8. Report

Send the filled-in tables and the values that work. I use them to check the detector defaults.
