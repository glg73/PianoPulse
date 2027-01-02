/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

// SRUtils.h - sample-rate invariant helpers
#pragma once
#include <cmath>
#include <algorithm>

namespace SRUtils {

// smoothing coefficient for a time-constant in milliseconds (-60 dB in ms)
inline float smoothCoeffMs(double fs, double ms) {
    const double samples = std::max(1.0, (ms * 0.001) * fs);
    return (float) std::pow(0.001, 1.0 / samples);
}

// one-pole lowpass coefficient given a cutoff in Hz
inline float onePoleAlphaHz(double fs, double fc) {
    fc = std::max(1.0, fc);
    constexpr double pi = 3.141592653589793238462643383279502884;
    const double a = std::exp(-2.0 * pi * fc / fs);
    return (float) a;
}

// highpass via lowpass alpha (yHP = x - yLP)
inline float hpFromLpAlpha(float aLp) { return aLp; }

// feedback coefficient for target T60 seconds at fs (loop loss)
inline float loopLossForT60(double fs, double t60) {
    t60 = std::max(1.0e-4, t60);
    const double N = std::max(1.0, fs * t60);
    return (float) std::pow(0.001, 1.0 / N); // -60 dB in t60
}

inline float bodyTailMsForMidiNote(int midiNote)
{
    const int lowA = 21;
    const int highC = 108;
    const int nClamped = std::clamp(midiNote, lowA, highC);
    const float t = (float) (nClamped - lowA) / (float) (highC - lowA);
    const float s = t * t * (3.0f - 2.0f * t);
    const float tailLowMs  = 430.0f;
    const float tailHighMs = 130.0f;
    return tailLowMs + (tailHighMs - tailLowMs) * s;
}

}
