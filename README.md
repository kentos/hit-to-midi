# HitToMIDI

Audio insert plugin that turns transients into MIDI notes. VST3, AU and Standalone, macOS.

![HitToMIDI with eight kicks detected at different velocities](docs/screenshot.png)

See the [website](https://kentos.github.io/hit-to-midi/) and the [user guide](docs/user-guide.md).

## Build

```sh
brew install cmake ninja
cmake --preset macos-universal
cmake --build --preset macos-universal
```

The development build copies the plugins to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

## Release

```sh
tools/package.sh
```

Builds with the `macos-release` preset (no copy to `~/Library`), runs the tests, signs, and writes `dist/HitToMIDI-<version>.pkg`. The version comes from `project()` in `CMakeLists.txt`.

Without environment variables, the script signs ad hoc and does not notarize. That is enough for your own Mac. To sign and notarize for other Macs:

```sh
xcrun notarytool store-credentials hittomidi --apple-id <id> --team-id <team>
APP_IDENTITY="Developer ID Application: <name> (<team>)" \
INSTALLER_IDENTITY="Developer ID Installer: <name> (<team>)" \
NOTARY_PROFILE=hittomidi tools/package.sh
```

Run the tests:

```sh
cmake --build --preset macos-universal --target htm_tests
ctest --test-dir build
```

## wav2mid

Converts an audio file to a `.mid` file with the same detector as the plugin.

```sh
build/tools/wav2mid/wav2mid_artefacts/Release/wav2mid kick.wav kick.mid --note 36 --threshold -24 --lp 150 --bpm 120
```

Options: `--note`, `--threshold` (dB), `--sensitivity` (%), `--retrigger` (ms), `--length` (ms), `--channel`, `--bpm`, `--hp` and `--lp` (Hz).

## LUNA

LUNA cannot route the MIDI output of an insert to an instrument track (see `docs/luna-findings.md`). In LUNA, use Capture: play the track, then drag "Drag MIDI" below the last track. LUNA makes a new instrument track with the notes aligned. You can also drop an audio file on the plugin window to analyse it offline. Live MIDI output works in hosts that route plugin MIDI, such as REAPER, Ableton Live and Bitwig.

## Change before release

| Value | Placeholder | Where |
|---|---|---|
| Manufacturer code | `Xmpl` | `plugin/CMakeLists.txt` |
| Plugin code | `Htmd` | `plugin/CMakeLists.txt` |
| Bundle ID | `com.placeholder.hittomidi` | `plugin/CMakeLists.txt`, `tools/package.sh` |

## Licence

Copyright (C) 2026 Kent Cederström

HitToMIDI is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License version 3, as published by the Free Software Foundation. See [LICENSE](LICENSE).

HitToMIDI is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. You use it at your own risk.

The licence applies to the software, not to what you make with it. MIDI and music that you make with HitToMIDI are yours.

HitToMIDI uses JUCE under the AGPLv3, and the VST3 SDK (MIT), AudioUnitSDK (Apache 2.0) and other libraries under their own licences. See [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). The installer puts both files in each plugin and app bundle, in `Contents/Resources`.

### Trademarks

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units, Logic and macOS are trademarks of Apple Inc. LUNA is a trademark of Universal Audio, Inc. REAPER is a trademark of Cockos Incorporated, Ableton Live of Ableton AG, and Bitwig of Bitwig GmbH. HitToMIDI is not affiliated with or endorsed by any of these companies.
