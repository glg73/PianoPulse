/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#include "PianoPulseProcessor.h"
#include <array>
#include <cmath>

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;

    for (const double sampleRate : std::array<double, 3> { 44100.0, 48000.0, 96000.0 })
    {
        PianoPulseAudioProcessor processor;
        processor.prepareToPlay(sampleRate, 256);
        processor.loadAudioFile(juce::File(argv[1]));
        if (! processor.isFileLoaded())
            return 2;

        processor.apvts.getParameter("IRW")->setValueNotifyingHost(0.0f);
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 69, (juce::uint8) 100), 128);
        processor.processBlock(audio, midi);

        if (audio.getMagnitude(0, 0, 128) > 1.0e-6f || audio.getMagnitude(1, 0, 128) > 1.0e-6f)
            return 3;
        if (audio.getMagnitude(0, 128, 128) <= 1.0e-6f)
            return 4;

        juce::MemoryBlock state;
        processor.getStateInformation(state);
        processor.apvts.getParameter("D")->setValueNotifyingHost(0.8f);
        processor.setStateInformation(state.getData(), (int) state.getSize());
        const auto restored = processor.apvts.getRawParameterValue("D")->load();
        if (std::abs(restored - 0.5f) > 1.0e-4f)
            return 5;
    }

    return 0;
}
