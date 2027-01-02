# Changelog

All notable changes to PianoPulse are documented in this file.

## 1.0.1 — Unreleased

- Improve cross-platform compilation and preserve all official 1.0.0 resources and preset functionality.
- Remove process-wide font mutation; retain Manrope in the editor-local look and feel.
- Stop reader and UI callbacks during shutdown and detach transport sources before destroying their owners.
- Verified standalone startup and graceful shutdown, audio processing and state restoration at 44.1, 48 and 96 kHz, and VST3 validation with pluginval (strictness level 5) on Windows Server 2022 x64, Ubuntu 24.04 x64 and macOS 15 ARM64. Audio Unit validation with auval also passed on macOS.
- Fixed the Linux VST3 unload crash reproduced during validation.
- Thanks to [@LoveBodhi](https://github.com/LoveBodhi) for reporting startup freezes in both Windows formats ([issue #1](https://github.com/glg73/PianoPulse/issues/1)). Compatibility on Windows 10 LTSB 2016 still requires confirmation.

## 1.0.0 — 2026-12-01

- Official baseline release of the completed PianoPulse source tree.
- Includes the physical Karplus–Strong piano engine, eight voices and the supplied Concert Grand, Concert Upright and Parlor Grand excitation impulses.
- Includes impulse drag-and-drop, impulse-position/window control, adjustable stereo width, loop filtering, decay, pitch reference and output controls.
- Includes equal, natural, Pythagorean, meantone, Zarlino, Werckmeister III and Bach 1722 tunings.
- Includes user preset saving and loading, the finished two-page interface, Manrope typography and official PianoPulse artwork.
- Provides reproducible CMake builds with JUCE 8.0.10, source checks and GitHub Actions verification for macOS, Windows and Linux.
- Keeps GitHub source-only: generated projects, temporary files, local JUCE copies and compiled artefacts are excluded.
