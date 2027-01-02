# PianoPulse

[Official website](https://gianluigiantonelli.eu/pianopulse.html) · [Downloads](https://gianluigiantonelli.eu/downloads.html) · [Support the project](https://gianluigiantonelli.eu/buymeacappuccino.html)

**PianoPulse** is a physical-modelling piano instrument by Gianluigi Antonelli. It uses a Karplus–Strong string model driven by an impulse response, so an acoustic character can be selected from the supplied piano impulses or created from a compatible audio file.

## Instrument

- Eight-voice physical string engine.
- Supplied Concert Grand, Concert Upright and Parlor Grand excitation impulses.
- Drag-and-drop WAV, AIFF or MP3 impulse loading, with adjustable impulse position and window.
- Adjustable stereo width, from mono to stereo.
- Loop high-pass and low-pass filtering, decay, pitch reference and output level control.
- Equal temperament, natural, Pythagorean, meantone, Zarlino, Werckmeister III and Bach 1722 tunings.
- User preset save/load, including the selected impulse when it is available locally.

## Formats

- macOS standalone application, Audio Unit and VST3
- Windows standalone application and VST3
- Linux standalone application and VST3

## Platform compatibility

PianoPulse 1.0.1 has passed automated build and runtime tests on Windows Server 2022 (x64), Ubuntu 24.04 (x64) and macOS 15 (Apple Silicon). Tests include standalone startup and graceful shutdown, audio and state regression checks, VST3 validation with pluginval at strictness level 5, and Audio Unit validation with auval on macOS.

Windows 10 LTSB 2016 compatibility has not yet been confirmed. Intel Mac and other operating system versions are not covered by this test matrix. See [community compatibility testing (#1)](https://github.com/glg73/PianoPulse/issues/1).

Community testing, feedback and contributions are welcome.

## Build

PianoPulse is built with JUCE 8.0.10 and CMake 3.22 or newer. The default CMake configuration downloads the pinned JUCE source when it is not already available. To use an existing JUCE checkout, set `JUCE_ROOT`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DJUCE_ROOT=/path/to/JUCE
cmake --build build --config Release
cmake --build build --config Release --target PianoPulseChecks
ctest --test-dir build --output-on-failure
```

The plug-in artefacts are written below `build/PianoPulse_artefacts/Release/` on single-configuration generators. On Visual Studio, use the selected configuration directory.

`PianoPulse.jucer` is included for Projucer users. It expects JUCE 8.0.10 at `JUCE/` in the repository root; obtain that checkout with:

```sh
git clone --depth 1 --branch 8.0.10 https://github.com/juce-framework/JUCE.git JUCE
```

Generated projects and build products are intentionally not versioned.

## Releases and downloads

This repository is the source and development record for PianoPulse. Official precompiled packages, when issued, are published through [gianluigiantonelli.eu](https://gianluigiantonelli.eu). See [`docs/DISTRIBUTION.md`](docs/DISTRIBUTION.md).

## Contributing

Read [`CONTRIBUTING.md`](CONTRIBUTING.md) and [`SECURITY.md`](SECURITY.md) before opening an issue or pull request.

## License

Copyright (C) 2026 Gianluigi Antonelli.

PianoPulse is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by the Free Software Foundation, either version 3 of the License, or, at your option, any later version. See [`LICENSE`](LICENSE).

PianoPulse uses JUCE under its AGPLv3 option and embeds the Manrope font under the SIL Open Font License 1.1. See [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

## Name and artwork

The PianoPulse name, icon and logo identify the official project. See [`TRADEMARKS.md`](TRADEMARKS.md).

## Author

Created by **Gianluigi Antonelli**.
