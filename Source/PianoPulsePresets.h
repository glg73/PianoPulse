/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once

#include <JuceHeader.h>

class PianoPulsePresetManager final
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    static juce::File getPresetsDirectory();
    static bool ensurePresetsDirectory();
    static juce::StringArray getPresetNames();
    static bool presetExists(const juce::String& name);
    static bool savePreset(const juce::String& name, APVTS& state, const juce::File& impulseFile);
    static bool loadPreset(const juce::String& name, APVTS& state, juce::File& impulseFile);
};
