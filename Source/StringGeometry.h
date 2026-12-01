/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#pragma once
#include <cmath>
#include <algorithm>
#include <juce_core/juce_core.h>

namespace StringGeometry
{
    // Clamp helper
    inline int clampMidi(int n) { return juce::jlimit(21, 108, n); }

    // Normalizza MIDI 21..108 -> t in [0..1]
    inline float norm01FromMidi(int midiNote)
    {
        const int n = clampMidi(midiNote);
        return (float)(n - 21) / (float)(108 - 21);
    }

    // Smootherstep C1: 0..1 -> 0..1 (profilo morbido)
    inline float smootherstep(float t)
    {
        t = juce::jlimit(0.0f, 1.0f, t);
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    }

    // 1) LUNGHEZZA CORDA (metri)
    //
    // Modello decrescente, ancorato:
    //  - L_low ≈ 2.6 m su A0 (midi 21)
    //  - L_high ≈ 0.10 m su C8 (midi 108)
    //  - alpha controlla la curvatura (0.7..1.0 tipico)
    inline float stringLengthMeters(int midiNote,
                                    float L_low  = 2.60f,   // A0
                                    float L_high = 0.10f,   // C8
                                    float alpha  = 0.82f)
    {
        const float t = norm01FromMidi(midiNote);     // 0..1 dai bassi agli acuti
        // usiamo (1 - t)^alpha per dare più pendenza ai bassi
        const float shape = std::pow(1.0f - t, alpha);
        return L_high + (L_low - L_high) * shape;
    }

    // 2) SPESSORE / GAUGE (mm)
    //
    // Modello ibrido con crossfade tra "filate" (bassi) e "plain steel" (acuti).
    // Parametri default tipici gran coda:
    //  - Wound (filate): 4.5 mm -> 1.2 mm circa (A0 .. ~E3)
    //  - Plain:          1.00 mm -> 0.60 mm circa (~E3 .. C8)
    // Il crossfade è centrato attorno a midi ≈ 56 (G#3) con larghezza 12 note per ridurre i gradini.
    inline float stringGaugeMm(int midiNote,
                               // estremi wound (filate)
                               float woundMaxMm   = 4.50f,   // A0
                               float woundMinMm   = 1.20f,   // ~E3
                               float woundCurve   = 1.20f,   // >1: cala più in fretta verso gli acuti
                               // estremi plain steel
                               float plainMaxMm   = 1.00f,   // ingresso parte plain
                               float plainMinMm   = 0.60f,   // C8
                               float plainCurve   = 1.10f,   // >1: curva leggermente convessa
                               // crossfade tra famiglie
                               int   xfadeCenter  = 56,      // ~G#3 per transizione più dolce
                               int   xfadeWidth   = 12)      // larghezza maggiore per attenuare il gradino
    {
        const int n = clampMidi(midiNote);
        const float t = norm01FromMidi(n);            // 0..1 basso->alto

        // componente WOUND (decrescente con (1 - t)^woundCurve)
        const float woundShape = std::pow(1.0f - t, woundCurve);
        const float woundMm    = woundMinMm + (woundMaxMm - woundMinMm) * woundShape;

        // componente PLAIN (decrescente con t^plainCurve)
        const float plainShape = std::pow(t, plainCurve);
        const float plainMm    = plainMinMm + (plainMaxMm - plainMinMm) * (1.0f - plainShape); // decresce da plainMax->plainMin

        // crossfade morbido tra wound e plain centrato a xfadeCenter
        const float half = juce::jmax(1, xfadeWidth) * 0.5f;
        const float u    = juce::jlimit(-1.0f, 1.0f, (n - (float)xfadeCenter) / juce::jmax(1.0f, half));
        // mappa u∈[-1..1] -> x∈[0..1] con smootherstep
        const float x    = smootherstep(0.5f * (u + 1.0f));

        // mix: x=0 → tutto wound; x=1 → tutto plain
        const float mm = (1.0f - x) * woundMm + x * plainMm;

        return juce::jlimit(0.40f, 6.00f, mm); // guard-rail
    }

    // 3) NUMERO DI UNISONI PER NOTA (1/2/3 corde)
    inline int unisonCountForMidi(int m)
    {
        const int n = clampMidi(m);
        if (n <= 35) return 1;  // A0–B1 singola
        if (n <= 54) return 2;  // C2–F#3 doppia
        return 3;               // G3–C8 tripla
    }
}
