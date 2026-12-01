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

#include <JuceHeader.h>
#include "StringGeometry.h"

// Physical string parameters per MIDI note
struct StringPhys {
    int   midi { 69 };     // MIDI note number
    float L_m { 1.0f };    // speaking length (m)
    float gauge_mm { 1.0f };// total diameter incl. winding (mm)
    float mu_kg_m { 0.01f };// linear density (kg/m)
    float T_N { 400.0f };   // tension (N)
};

// Compute loop feedback coefficient given base T60 and string physics
double loopLossFor(const StringPhys& sp, double baseT60_s, double sr);

// Voce Karplus-Strong che usa esclusivamente l'impulso caricato come eccitazione (nessun rumore generato)
class KSVoice
{
public:
    void prepare(double sampleRate, int maxDelaySamples = 44100);
    void setParams(float dAmt01, float loopLPHz, float loopHPHz);
    void setParamsPhysicalAware(float dAmt01, float loopLPHz, float loopHPHz, const StringPhys& sp);
    void setPan01(float pan01);
    void setPanGains(float gL, float gR);
    void setRegisterGain(float g);
    // Unison pan spread: base pan in [0..1], spread (0..0.06 typical)
    void setUnisonPan(float basePan01, float spread01);

    // Eccita la corda con un impulso esterno (buffer mono)
    void noteOnUnison(int midiNote, float frequencyHz, float velocity01, float pick01,
                const juce::AudioBuffer<float>& excitationMono,
                int excitationWindowSamples,
                int excitationStartSample,
                double excitationSampleRate,
                int nSub, float detuneSpreadCents, uint32_t humanizationSeed);
    void noteOn(float frequencyHz, float velocity01, float pick01,
                const juce::AudioBuffer<float>& excitationMono,
                int excitationWindowSamples,
                int excitationStartSample,
                double excitationSampleRate);
    void noteOff(float releaseMs);
    void setTargetT60(float t60Seconds);
    void hardKill();

    bool isActive() const noexcept;
    void render(juce::AudioBuffer<float>& buffer,
                juce::AudioBuffer<float>& bodyBuffer,
                int start, int numSamples, float outGain);

private:
    double sr { 0.0 };
    static constexpr int kMaxUnison = 3;
    struct SubString {
        bool active { false };
        float detuneCents { 0.0f };
        float pan01 { 0.5f };
        std::vector<float> delayBuffer;
        int delaySamples { 0 };
        int writeIndex { 0 };
        double feedback { 0.98 };
        // simple one-pole allpass for slight dispersion/brightness tilt
        float ap_a { 0.0f };
        float ap_z { 0.0f };
    };
    SubString subs[kMaxUnison];
    int nSub { 1 };
    float basePan01 { 0.5f };
    float panSpread01 { 0.0f }; // 0..~0.06
    // legacy single-loop fields are retained for parameter mapping convenience
    float lpA { 0.9f };
    float hpA { 0.9f };
    float targetT60 { 5.0f };
    // Dynamic filter state
    float lpA_base { 0.9f };
    float lpA_bright { 0.7f };
    float dynEnv { 0.0f };            // 0..1 envelope driving dynamic filter
    float dynAttackCoeff { 0.0f };    // smoothing coeffs
    float dynReleaseCoeff { 0.0f };
    float dynAmount { 0.6f };         // mix amount 0..1
    // Time-based tonal envelope to ensure closure over time
    float toneEnv { 0.0f };           // 1 -> 0 over time
    float toneCoeff { 1.0f };         // per-sample decay coeff
    float zLP { 0.0f };
    float zHP_LP { 0.0f }; // stato del lowpass usato per ottenere l'highpass (yHP = x - yLP_HP)
    // no dispersion or non-linear state
    float gain { 1.0f };
    bool active { false };
    // release envelope
    bool releasing { false };
    int releaseSamples { 0 };
    int releaseRemaining { 0 };
    float releaseEnv { 1.0f };
    float releaseCoeff { 0.999f };

    // sustain tail (pedale) – lunga coda, solo output
    bool sustainTail { false };
    float sustainEnv { 1.0f };
    float sustainCoeff { 0.9999f };
    // ultima frequenza nota, per adattare il decadimento in funzione del registro
    float lastFrequencyHz { 440.0f };
    float lastVelocity01 { 1.0f };
    float lastD { 1.0f };
    int currentMidiNote { 69 };
    float panL { 1.0f }, panR { 1.0f }; // equal-power gains
    float regGain { 1.0f };             // register gain (boost highs)
    float noteFeedbackJitter[kMaxUnison] {};
    // Internal release coupling to loop energy
    float loopEnv { 1.0f };             // scales internal loop energy during release

    struct BodySendEnv
    {
        juce::ADSR adsr;
        juce::ADSR::Parameters params;
        void prepare(double sr)
        {
            adsr.setSampleRate(sr);
            adsr.reset();
            params.release = 0.0f;
        }
        void noteOn()
        {
            adsr.reset();
            params.attack = 0.0f;
            params.decay = 0.0f;
            params.sustain = 1.0f;
            params.release = 0.0f;
            adsr.setParameters(params);
            adsr.noteOn();
        }
        void noteOffMs(float tailMs)
        {
            params.release = juce::jmax(1.0f, tailMs) * 0.001f;
            adsr.setParameters(params);
            adsr.noteOff();
        }
        float next() { return adsr.getNextSample(); }
        bool isActive() const noexcept { return adsr.isActive(); }
    } bodyEnv;

public:
    void startSustainTail(double seconds)
    {
        if (seconds <= 0.0 || sr <= 0.0) return;
        sustainTail = true;
        sustainEnv = 1.0f;
        const double totalSamples = seconds * sr;
        const double denom = std::max(1.0, totalSamples);
        sustainCoeff = (float) std::pow(0.001, 1.0 / denom); // -60 dB al termine
    }
};
