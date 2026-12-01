/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

/*
=====================================================

    This file contains the basic framework code for PianoPulse.

=====================================================
*/

#pragma once

#include <atomic>
#include <memory>
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace juce { class AudioFormatManager; }

class Impulse
{
public:
    Impulse() = default;

    std::shared_ptr<const juce::AudioBuffer<float>> getSeedShared() const noexcept
    {
        return std::atomic_load(&seedShared);
    }

    double getSeedSampleRate() const noexcept { return std::atomic_load(&seedSR); }
    bool   isLoaded() const noexcept          { return std::atomic_load(&loaded); }

    bool loadFile (const juce::File& file, juce::AudioFormatManager& fm);
    void clear() noexcept;

    const juce::File& getFile() const noexcept { return currentFile; }
    void printDebugInfo() const;

private:
    std::shared_ptr<juce::AudioBuffer<float>> seedShared;
    std::atomic<double> seedSR { 48000.0 };
    std::atomic<bool>   loaded { false };
    juce::File currentFile;
};
