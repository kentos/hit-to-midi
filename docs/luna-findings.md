# LUNA findings (Phase 0)

The Phase 0 build sends note C1 (36), velocity 100, on every beat. It follows the host beat while the transport plays. When the transport stops, it uses its own 120 bpm clock.

## Test script

1. Quit LUNA. Start LUNA again, so that it scans the new plugins.
2. In LUNA settings, make sure VST3 is enabled. Rescan plugins if LUNA asks.
3. Make an audio track. Put any audio on it.
4. Add HitToMIDI (VST3) as an insert on the audio track. Play. Make sure that the audio is unchanged.
5. Make an instrument track with a drum sampler or any synth.
6. On the instrument track, look for a MIDI input selector. Look for the audio track or "HitToMIDI" in the list.
7. If you find it: select it, arm the instrument track and enable input monitoring. Play. Listen for one note per beat.
8. Record 4 bars on the instrument track. Look at the recorded notes. Do they sit on the beats?
9. Do steps 4 to 8 again with the AU version.
10. Check if LUNA Studio Audio-to-MIDI is available to you, and if it gives a fixed note per hit.

## Results

| Question | VST3 | AU |
|---|---|---|
| Plugin loads | not tested | yes |
| Audio passes unchanged | not tested | yes |
| Plugin MIDI output shows as a source on an instrument track | no | no |
| Instrument track plays the notes live | no | no |
| Instrument track records the notes | no | no |
| Recorded notes sit on the beats | n/a | n/a |

Tested 2026-12-05 on macOS 26.6. The instrument track MIDI IN list shows only "None" and "All".
LUNA Studio Audio-to-MIDI covers the need: not available (no LUNA Studio licence).

## Conclusion

LUNA cannot route or record the MIDI output of an insert plugin. Capture with drag-out is the only workflow in LUNA. Live mode stays as a feature for hosts that route plugin MIDI (REAPER, Ableton Live, Bitwig), and Capture is the default view.

Not tested: the instrument track has MIDI FX and AUDIO IN slots. A later spike can check if one of them gives a live path.
