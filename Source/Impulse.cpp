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

#include "Impulse.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <limits>

bool Impulse::loadFile (const juce::File& file, juce::AudioFormatManager& fm)
{
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor(file));
    if (r == nullptr)
        return false;

    const juce::int64 numSamples64 = r->lengthInSamples;
    if (numSamples64 <= 0 || numSamples64 > 10 * 60 * (juce::int64) r->sampleRate)
        return false;

    const int numSamples = (int) juce::jlimit<juce::int64>(0, std::numeric_limits<int>::max(), numSamples64);
    auto newBuf = std::make_shared<juce::AudioBuffer<float>>(1, numSamples);

    juce::AudioBuffer<float> tmp((int) r->numChannels, numSamples);
    r->read(&tmp, 0, numSamples, 0, true, true);

    newBuf->clear();
    const int channels = tmp.getNumChannels();
    if (channels > 0)
    {
        const float gain = 1.0f / (float) channels;
        for (int ch = 0; ch < channels; ++ch)
            newBuf->addFrom(0, 0, tmp, ch, 0, numSamples, gain);
    }

    const float peak = newBuf->getMagnitude(0, numSamples);
    if (peak > 1.0e-6f)
    {
        const float target = 0.5f / peak;
        newBuf->applyGain(0, 0, numSamples, juce::jlimit(0.0f, 1.0f, target));
    }

    std::atomic_store(&seedSR, r->sampleRate);
    std::atomic_store(&seedShared, newBuf);
    std::atomic_store(&loaded, true);
    currentFile = file;
    return true;
}

void Impulse::clear() noexcept
{
    std::atomic_store(&loaded, false);
    std::atomic_store(&seedShared, std::shared_ptr<juce::AudioBuffer<float>>{});
    currentFile = juce::File();
}

void Impulse::printDebugInfo() const
{
    auto ptr = std::atomic_load(&seedShared);
    const int samples = ptr ? ptr->getNumSamples() : 0;
    const double sr = std::atomic_load(&seedSR);
    DBG("Impulse: samples=" + juce::String(samples) +
        ", sr=" + juce::String(sr, 0) +
        ", file=" + (currentFile.existsAsFile() ? currentFile.getFullPathName() : juce::String("<none>")));
}
