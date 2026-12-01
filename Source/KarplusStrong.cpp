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

#include "KarplusStrong.h"
#include "SRUtils.h"
#include <algorithm>
#include <array>

namespace {
    inline uint32_t humanizeHash(uint32_t x) noexcept
    {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }

    inline float humanizeSigned(uint32_t x) noexcept
    {
        return ((float) (humanizeHash(x) & 0xffffu) / 65535.0f) * 2.0f - 1.0f;
    }

    // Estimate linear density mu (kg/m) from gauge and note position
    inline float computeLinearDensityKgPerM(float gauge_mm, int midi)
    {
        const float rho = 7850.0f; // kg/m^3 (steel)
        const float g_mm = juce::jlimit(0.2f, 6.0f, gauge_mm);
        const float t = StringGeometry::norm01FromMidi(midi);
        // core diameter as fraction of total (0.35..0.85) depending on register
        const float d_core_mm = juce::jlimit(0.1f * g_mm, 0.95f * g_mm, juce::jmap(t, 0.35f, 0.85f) * g_mm);
        const float d_tot_m  = g_mm * 0.001f;
        const float d_core_m = d_core_mm * 0.001f;
        const float area_core = juce::MathConstants<float>::pi * 0.25f * d_core_m * d_core_m;
        const float area_wrap = juce::MathConstants<float>::pi * 0.25f * juce::jmax(0.0f, d_tot_m*d_tot_m - d_core_m*d_core_m);
        const float k_fill = 0.65f; // default fill factor for wound
        const float mu = rho * (area_core + k_fill * area_wrap);
        return juce::jmax(1.0e-4f, mu);
    }

    // Compute median K of (T/mu) across 88 keys with 12-TET A4=440 (approx)
    inline float median_T_over_mu()
    {
        static const float cached = []
        {
            std::array<float, 88> vals {};
            for (int n = 21; n <= 108; ++n)
            {
                const float L = StringGeometry::stringLengthMeters(n);
                const float g = StringGeometry::stringGaugeMm(n);
                const float mu = computeLinearDensityKgPerM(g, n);
                const float f = 440.0f * std::pow(2.0f, (n - 69) / 12.0f);
                const float T = mu * std::pow(2.0f * L * f, 2.0f);
                vals[(size_t) (n - 21)] = juce::jmax(1.0e-6f, T / juce::jmax(1.0e-6f, mu));
            }
            std::sort(vals.begin(), vals.end());
            return vals[vals.size() / 2];
        }();
        return cached;
    }

    inline float medianStringLength()
    {
        static const float cached = []
        {
            std::array<float, 88> lengths {};
            for (int n = 21; n <= 108; ++n)
                lengths[(size_t) (n - 21)] = StringGeometry::stringLengthMeters(n);
            std::sort(lengths.begin(), lengths.end());
            return lengths[lengths.size() / 2];
        }();
        return cached;
    }

}

double loopLossFor(const StringPhys& sp, double baseT60_s, double sr)
{
    const double samples = juce::jmax(1.0, (double) sr * juce::jmax(0.001, (double) baseT60_s));
    const double fb0 = std::pow(0.001, 1.0 / samples);

    // Physics-based adjustment: longer L -> higher fb; higher (T/mu) -> slightly lower fb
    const float Ktau = median_T_over_mu();
    const float tau = juce::jmax(1.0e-6f, sp.T_N / juce::jmax(1.0e-6f, sp.mu_kg_m));
    // Normalize
    const float tauN = juce::jlimit(0.2f, 5.0f, tau / juce::jmax(1.0e-6f, Ktau));
    // Normalize length around median ~0.38 m? Estimate empirically using the model
    const float KL = medianStringLength();
    const float lN = juce::jlimit(0.1f, 10.0f, sp.L_m / juce::jmax(1.0e-6f, KL));

    // Small exponents to keep impact within ±10%
    const float expL  = 0.10f;
    const float expT  = 0.06f;
    double scale = std::pow(lN, expL) / std::pow(tauN, expT);
    scale = juce::jlimit(0.90, 1.10, scale); // ±10%
    double fb = juce::jlimit(0.90, 0.999999995, fb0 * scale);

    // Ensure minimum feedback for very short delays (avoid HF kill)
    const float f = 440.0f * std::pow(2.0f, (sp.midi - 69) / 12.0f);
    const int delaySamp = (int) std::lround(sr / juce::jmax(1.0f, f));
    if (delaySamp > 0 && delaySamp < 60)
        fb = juce::jmax(fb, 0.9990);
    return fb;
}

void KSVoice::setPan01(float pan01)
{
    pan01 = juce::jlimit(0.0f, 1.0f, pan01);
    const float angle = pan01 * juce::MathConstants<float>::halfPi; // equal-power
    panL = std::cos(angle);
    panR = std::sin(angle);
}

void KSVoice::setPanGains(float gL, float gR)
{
    panL = juce::jlimit(0.0f, 1.0f, gL);
    panR = juce::jlimit(0.0f, 1.0f, gR);
}

void KSVoice::setUnisonPan(float basePan, float spread)
{
    basePan01 = juce::jlimit(0.0f, 1.0f, basePan);
    panSpread01 = juce::jlimit(0.0f, 0.25f, spread); // hard safety
    // assign per-sub pan now (updated on note start or width change)
    const float offsets[3][3] = {
        { 0.0f, 0.0f, 0.0f },
        { -1.0f, +1.0f, 0.0f },
        { -1.0f, 0.0f, +1.0f }
    };
    const int pattern = juce::jlimit(1, kMaxUnison, nSub) - 1;
    for (int i = 0; i < nSub; ++i)
    {
        float p = basePan01 + offsets[pattern][i] * panSpread01;
        subs[i].pan01 = juce::jlimit(0.0f, 1.0f, p);
    }
}

void KSVoice::setRegisterGain(float g)
{
    regGain = juce::jlimit(0.25f, 3.0f, g);
}

void KSVoice::prepare(double sampleRate, int maxDelaySamples)
{
    juce::ignoreUnused(median_T_over_mu(), medianStringLength());
    sr = sampleRate;
    for (int i = 0; i < kMaxUnison; ++i)
    {
        subs[i].delayBuffer.resize((size_t) juce::jmax(1, maxDelaySamples));
        subs[i].writeIndex = 0;
        subs[i].delaySamples = 0;
        subs[i].active = false;
        subs[i].ap_a = 0.0f; subs[i].ap_z = 0.0f;
        subs[i].feedback = 0.98f;
    }
    zLP = 0.0f;
    zHP_LP = 0.0f;
    active = false;
    releasing = false;
    releaseSamples = 0;
    releaseRemaining = 0;
    releaseEnv = 1.0f;
    releaseCoeff = 0.999f;
    sustainTail = false;
    sustainEnv = 1.0f;
    sustainCoeff = 0.9999f;
    loopEnv = 1.0f;
    targetT60 = 5.0f;
    // Dynamic filter envelope smoothing (attack ~5ms, release ~200ms)
    const double attMs = 5.0;
    const double relMs = 200.0;
    dynAttackCoeff  = (float) std::exp(-1.0 / juce::jmax(1.0, (attMs * 0.001) * sr));
    dynReleaseCoeff = (float) std::exp(-1.0 / juce::jmax(1.0, (relMs * 0.001) * sr));
    dynEnv = 0.0f;
    // Tone envelope (time-based closure)
    toneEnv = 0.0f;
    toneCoeff = 1.0f;
    bodyEnv.prepare(sr);
}

void KSVoice::setParams(float dAmt01, float loopLPHz, float loopHPHz)
{
    const double d = juce::jlimit(0.0, 1.0, (double) dAmt01);
    const double baseT60 = juce::jmax(0.05, (double) targetT60);
    lastD = (float) d;
    const double decayMul = std::pow(2.0, (d - 0.5) * 4.0);
    const double t60 = juce::jlimit(0.05, 6000.0, baseT60 * decayMul);
    const double fs = sr > 0.0 ? sr : 48000.0;
    const double denom = juce::jmax(1.0, fs * (2.0 * t60));
    const double fb = std::pow(0.001, 1.0 / denom);
    const double baseFb = juce::jlimit(0.90, 0.99999995, fb);
    const double baseFb2 = std::pow(baseFb, 0.5);
    const double fbScale = 0.95 + 0.05 * std::cbrt(d);
    for (int i = 0; i < nSub; ++i)
        subs[i].feedback = baseFb2 * fbScale;

    const float lpToneScale = juce::jmap((float) d, 0.88f, 1.12f);
    const float hpToneScale = juce::jmap((float) d, 1.12f, 0.88f);

    const double safeSr = sr > 0.0 ? sr : 48000.0;
    const float lpHzUse = juce::jlimit(10.0f, (float) (0.45 * safeSr), loopLPHz * lpToneScale);
    float xLP = SRUtils::onePoleAlphaHz(safeSr, lpHzUse);
    lpA = xLP;
    lpA_base = xLP;

    const float brightMul = juce::jmap((float) d, 2.0f, 7.0f);
    float fHz = lastFrequencyHz > 0.0f ? lastFrequencyHz : 440.0f;
    float hiBright = juce::jlimit(1.0f, 1.6f, (float) std::pow(fHz / 880.0f, 0.20f));
    float lpBrightHz = juce::jlimit(10.0f, (float) (0.45 * safeSr), lpHzUse * brightMul * hiBright);
    lpA_bright = SRUtils::onePoleAlphaHz(safeSr, lpBrightHz);
    dynAmount = juce::jlimit(0.2f, 0.95f, 0.35f + 0.55f * (float) d);

    float loopHPHzClamped = loopHPHz * hpToneScale;
    int effDelay = 0;
    for (int i = 0; i < nSub; ++i)
        if (subs[i].delaySamples > 0)
            effDelay = (effDelay == 0 ? subs[i].delaySamples : juce::jmin(effDelay, subs[i].delaySamples));

    if (effDelay > 0 && effDelay < 36)
        loopHPHzClamped = juce::jmin(loopHPHzClamped, 120.0f);
    else if (effDelay < 60 && effDelay > 0)
        loopHPHzClamped = juce::jmin(loopHPHzClamped, 180.0f);

    loopHPHzClamped = juce::jlimit(10.0f, 500.0f, loopHPHzClamped);
    float xHP = SRUtils::onePoleAlphaHz(safeSr, loopHPHzClamped);
    hpA = xHP;
}

void KSVoice::setParamsPhysicalAware(float dAmt01, float loopLPHz, float loopHPHz, const StringPhys& sp)
{
    const double d = juce::jlimit(0.0, 1.0, (double) dAmt01);
    const double baseT60 = juce::jmax(0.05, (double) targetT60);
    lastD = (float) d;
    const double decayMul = std::pow(2.0, (d - 0.5) * 4.0);
    const double t60 = juce::jlimit(0.05, 6000.0, baseT60 * decayMul);

    const double fs = 48000.0; // engine sample-rate
    const double fb = loopLossFor(sp, 2.0 * t60, fs);
    const double baseFb = juce::jlimit(0.90, 0.99999995, fb);

    auto sustainCompFor = [](int midi) -> float
    {
        const float center = 56.0f;
        const float width  = 8.0f;
        const float d = (float) midi - center;
        const float norm = juce::jlimit(0.0f, 1.0f, 1.0f - (d * d) / (width * width));
        return 1.0f + 0.015f * norm;
    };

    const float comp = sustainCompFor(sp.midi);
    const double baseFbComp = juce::jlimit(0.90, 0.99999995, baseFb * (double) comp);

    // LP/HP scaling by (T/mu) median factor + D micro-shaping
    const float tau = juce::jmax(1.0e-6f, sp.T_N / juce::jmax(1.0e-6f, sp.mu_kg_m));
    const float Ktau = median_T_over_mu();
    float physScaleLP = std::pow(juce::jlimit(0.2f, 5.0f, tau / juce::jmax(1.0e-6f, Ktau)), 0.12f);
    physScaleLP = juce::jlimit(0.85f, 1.35f, physScaleLP);
    float physScaleHP = physScaleLP;

    const float lpToneScale = juce::jmap((float) d, 0.88f, 1.12f);
    const float hpToneScale = juce::jmap((float) d, 1.12f, 0.88f);

    const double safeSr = sr > 0.0 ? sr : 48000.0;
    const float lpHzUse = juce::jlimit(10.0f, (float) (0.45 * safeSr), loopLPHz * physScaleLP * lpToneScale);
    float xLP = SRUtils::onePoleAlphaHz(safeSr, lpHzUse);
    lpA = xLP;
    lpA_base = xLP;

    // brighter target cutoff for dynamic envelope
    const float brightMul = juce::jmap((float) d, 2.0f, 7.0f);
    float fHz = lastFrequencyHz > 0.0f ? lastFrequencyHz : 440.0f;
    float hiBright = juce::jlimit(1.0f, 1.6f, (float) std::pow(fHz / 880.0f, 0.20f));
    float lpBrightHz = juce::jlimit(10.0f, (float) (0.45 * safeSr), lpHzUse * brightMul * hiBright);
    lpA_bright = SRUtils::onePoleAlphaHz(safeSr, lpBrightHz);
    dynAmount = juce::jlimit(0.2f, 0.95f, 0.35f + 0.55f * (float) d);

    float hpHzUse = juce::jlimit(10.0f, 500.0f, loopHPHz * physScaleHP * hpToneScale);
    int effDelay2 = 0;
    for (int i = 0; i < nSub; ++i)
        if (subs[i].delaySamples > 0)
            effDelay2 = (effDelay2 == 0 ? subs[i].delaySamples : juce::jmin(effDelay2, subs[i].delaySamples));
    if (effDelay2 > 0 && effDelay2 < 36)
        hpHzUse = juce::jmin(hpHzUse, 120.0f);
    else if (effDelay2 < 60 && effDelay2 > 0)
        hpHzUse = juce::jmin(hpHzUse, 180.0f);
    hpHzUse = juce::jlimit(10.0f, 500.0f, hpHzUse);
    float xHP = SRUtils::onePoleAlphaHz(safeSr, hpHzUse);
    hpA = xHP;

    // Apply per-sub loop-loss jitter ±1% with zero-mean when three unisons are present
    auto jitterFor = [&](int midi, int idx)
    {
        uint32_t h = (uint32_t) ((midi * 1315423911u) ^ (idx * 2654435761u));
        h ^= h << 13; h ^= h >> 17; h ^= h << 5;
        float u = (h & 0xFFFF) / 65535.0f;
        return juce::jmap(u, -0.01f, 0.01f);
    };
    float j[3] { 0.0f, 0.0f, 0.0f };
    for (int idx = 0; idx < juce::jmin(nSub, 3); ++idx)
        j[idx] = jitterFor(sp.midi, idx);
    if (nSub == 3)
        j[1] = -(j[0] + j[2]);

    for (int i = 0; i < nSub; ++i)
    {
        const double fbSub = juce::jlimit(0.90, 0.99999995,
                                           baseFbComp * (1.0 + (double) j[i] + (double) noteFeedbackJitter[i]));
        const double fbSub2 = std::pow(fbSub, 0.5);
        const double fbScale = 0.95 + 0.05 * std::cbrt(d);
        subs[i].feedback = fbSub2 * fbScale;
        // tiny dispersion coefficient proportional to (T/mu) and inverse to L
        const float tauLocal = juce::jmax(1.0e-6f, sp.T_N / juce::jmax(1.0e-6f, sp.mu_kg_m));
        float a = juce::jlimit(0.0f, 0.08f, 0.02f * (float) std::log10(1.0f + tauLocal) * (0.5f / juce::jmax(0.1f, sp.L_m)));
        subs[i].ap_a = a;
    }
}

void KSVoice::noteOnUnison(int midiNote, float frequencyHz, float velocity01, float pick01,
                     const juce::AudioBuffer<float>& excitationMono,
                     int excitationWindowSamples,
                     int excitationStartSample,
                     double excitationSampleRate,
                     int nUnison, float detuneSpreadCents, uint32_t humanizationSeed)
{
    if (sr <= 0.0 || excitationMono.getNumSamples() <= 0)
        return;

    currentMidiNote = juce::jlimit(21, 108, midiNote);
    bodyEnv.noteOn();
    lastFrequencyHz = juce::jmax(1.0f, frequencyHz);
    lastVelocity01  = juce::jlimit(0.0f, 1.0f, velocity01);
    nSub = juce::jlimit(1, kMaxUnison, nUnison);
    // Detune pattern symmetric
    float cents[3] { 0.0f, 0.0f, 0.0f };
    if (nSub == 2) { cents[0] = -detuneSpreadCents; cents[1] = +detuneSpreadCents; }
    else if (nSub == 3) { cents[0] = -detuneSpreadCents; cents[1] = 0.0f; cents[2] = +detuneSpreadCents; }
    else { cents[0] = 0.0f; }

    float detuneVariation[kMaxUnison] {};
    float attackVariation[kMaxUnison] {};
    float feedbackVariation[kMaxUnison] {};
    if (nSub > 1)
    {
        float detuneMean = 0.0f;
        float attackMean = 0.0f;
        float feedbackMean = 0.0f;
        for (int si = 0; si < nSub; ++si)
        {
            const uint32_t base = humanizationSeed ^ ((uint32_t) currentMidiNote * 0x9e3779b9u) ^ ((uint32_t) si * 0x85ebca6bu);
            detuneVariation[si] = humanizeSigned(base ^ 0x68bc21ebu) * 0.35f;
            attackVariation[si] = humanizeSigned(base ^ 0x02e5be93u) * 0.00008f;
            feedbackVariation[si] = humanizeSigned(base ^ 0x967a889bu) * 0.0015f;
            detuneMean += detuneVariation[si];
            attackMean += attackVariation[si];
            feedbackMean += feedbackVariation[si];
        }
        detuneMean /= (float) nSub;
        attackMean /= (float) nSub;
        feedbackMean /= (float) nSub;
        for (int si = 0; si < nSub; ++si)
        {
            cents[si] += detuneVariation[si] - detuneMean;
            attackVariation[si] -= attackMean;
            noteFeedbackJitter[si] = feedbackVariation[si] - feedbackMean;
        }
    }
    else
    {
        noteFeedbackJitter[0] = 0.0f;
    }

    const float humanizedPick = juce::jlimit(0.0f, 1.0f,
                                               pick01 + humanizeSigned(humanizationSeed ^ 0x9c7f4a15u) * 0.012f);

    // --- Hard reset leggero per evitare accumulo tra retrigger ravvicinati ---
    releasing   = false;
    sustainTail = false;
    loopEnv     = 1.0f;
    releaseSamples = releaseRemaining = 0;
    releaseEnv  = 1.0f;
    zLP    = 0.0f;
    zHP_LP = 0.0f;
    for (int i = 0; i < kMaxUnison; ++i)
    {
        subs[i].ap_z = 0.0f;
        subs[i].writeIndex = 0;
        // La finestra di eccitazione riscrive il tratto iniziale, quindi niente clear totale
    }

    // --- Flush del loop prima di una nuova eccitazione ---
    for (int i = 0; i < nSub; ++i)
    {
        auto& s = subs[i];
        const int N = (int) s.delayBuffer.size();
        if (N > 0)
        {
            const int flushN = juce::jmin(N, 512);
            std::fill(s.delayBuffer.begin(), s.delayBuffer.begin() + flushN, 0.0f);
        }
    }

    // Riempie il delay con l'impulso (mono), nessun rumore, resampling time-correct
    const int srcN = excitationMono.getNumSamples();
    const int winN = juce::jlimit(1, srcN, excitationWindowSamples);
    const int start = juce::jlimit(0, juce::jmax(0, srcN - 1), excitationStartSample);
    const float* src = excitationMono.getReadPointer(0);
    const double winTimeSec = (excitationSampleRate > 0.0 ? (double) winN / excitationSampleRate : (double) winN / sr);

    // --- Attack ramp (fade-in) dipendente dalla velocity ---
    // Mappa: a bassa vel (0.0) rampa ~5.0 ms; ad alta vel (1.0) rampa ~0.4 ms
    const float v01 = juce::jlimit(0.0f, 1.0f, lastVelocity01);
    const float rampMs = juce::jlimit(0.2f, 8.0f, juce::jmap(v01, 5.0f, 0.4f));
    // Converti in campioni nella SR dell’impulso (se definita), altrimenti nella SR interna
    const double effSR = (excitationSampleRate > 0.0 ? excitationSampleRate : sr);
    int rampSamp = (int) std::round((rampMs * 0.001) * effSR);
    // Non superare metà finestra e >=1 campione
    rampSamp = juce::jlimit(1, juce::jmax(1, winN / 2), rampSamp);

    // --- Micro-latenza (pre-delay) dell'attacco dipendente dalla velocity ---
    // Mappa: a bassa vel (0.0) pre-delay ~0.8 ms; ad alta vel (1.0) ~0.0–0.1 ms
    const float preMinMs = 0.0f;
    const float preMaxMs = 0.8f;
    const float preMs = juce::jlimit(preMinMs, preMaxMs, preMaxMs * (1.0f - std::pow(v01, 0.65f)));
    const double preDelaySec = (double) preMs * 0.001;

    // Shaping dell'attacco in base alla velocity (più morbido a bassa vel)
    const float slopeK = juce::jmap(lastVelocity01, 0.7f, 3.0f);      // più largo e morbido a bassa vel
    const float gamma  = juce::jmap(lastVelocity01, 0.5f, 1.6f);      // gamma < 1 ammorbidisce
    float smoothState = 0.0f;
    const float preA  = juce::jmap(lastVelocity01, 0.98f, 0.15f);     // LP molto forte a bassa vel

    for (int si = 0; si < nSub; ++si)
    {
        float f_si = lastFrequencyHz * (float) std::pow(2.0, cents[si] / 1200.0);
        float period_si = (float) sr / juce::jmax(1.0f, f_si);
        subs[si].delaySamples = juce::jlimit(2, (int) subs[si].delayBuffer.size() - 1, (int) std::round(period_si));
        subs[si].writeIndex = 0;
        subs[si].active = true;
        subs[si].ap_z = 0.0f;

        const int flushCount = juce::jmin(subs[si].delaySamples, (int) subs[si].delayBuffer.size());
        if (flushCount > 0)
            std::fill(subs[si].delayBuffer.begin(), subs[si].delayBuffer.begin() + flushCount, 0.0f);

        for (int i = 0; i < subs[si].delaySamples; ++i)
        {
            const double tSec = (double) i / sr;
            // Envelope "pick" opzionale sul periodo di delay
            float tNorm = (float) i / (float) juce::jmax(1, subs[si].delaySamples - 1);
            float env = 1.0f - std::abs(slopeK * (tNorm - humanizedPick));
            env = juce::jlimit(0.0f, 1.0f, env);
            env = (float) std::pow(env, gamma);

            float v = 0.0f;
            // Applica pre-delay: inizialmente v=0 finché non si supera preDelaySec
            const double tInSrc = tSec - juce::jmax(0.0, preDelaySec + (double) attackVariation[si]);
            if (tInSrc > 0.0 && tInSrc <= winTimeSec)
            {
                // indice frazionario nel buffer sorgente
                double idxF = (double) start + tInSrc * (excitationSampleRate > 0.0 ? excitationSampleRate : sr);
                int i0 = (int) std::floor(idxF);
                double frac = idxF - (double) i0;
                if (i0 >= 0 && i0 < srcN)
                {
                    int i1 = juce::jmin(i0 + 1, srcN - 1);
                    float s0 = src[i0];
                    float s1 = src[i1];
                    v = (float) ((1.0 - frac) * (double) s0 + frac * (double) s1);
                }

                // Applica half-Hann fade-in sui primi rampSamp campioni della finestra (in dominio sorgente)
                const double posInSrc = tInSrc * effSR; // campioni percorsi nel dominio sorgente al netto del pre-delay
                if (posInSrc < (double) rampSamp)
                {
                    const float phi = juce::MathConstants<float>::pi * (float) (posInSrc / (double) rampSamp);
                    const float w   = 0.5f * (1.0f - std::cos(phi));
                    v *= w;
                }
            }
            // Smoothing dell'eccitazione (morbido alle basse velocity)
            float pre = (1.0f - preA) * v + preA * smoothState;
            smoothState = pre;
            subs[si].delayBuffer[(size_t) i] = pre * env;
        }
    }

    // no hammer felt filtering or saturation pre-emphasis (custom pre-emphasis added per-velocity below)

    // Normalizza l'energia iniziale per ridurre variazioni di volume tra note basse/alte
    for (int si = 0; si < nSub; ++si)
    {
        const int used = juce::jmin(subs[si].delaySamples, (int) std::round(winTimeSec * sr));
        if (used > 0)
        {
            double sumsq = 0.0;
            for (int i = 0; i < used; ++i)
            {
                float s = subs[si].delayBuffer[(size_t) i];
                sumsq += (double) s * (double) s;
            }
            double rms = std::sqrt(sumsq / (double) used);
            if (rms > 1.0e-6)
            {
                float scale = (float) (1.0 / rms);
                for (int i = 0; i < used; ++i)
                    subs[si].delayBuffer[(size_t) i] *= scale;
            }
        }
    }

    // Micro-boost dell'eccitazione per delay brevissimi (aiuta l'innesco del loop)
    if (nSub > 0 && subs[0].delaySamples < 30)
    {
        for (int si = 0; si < nSub; ++si)
        {
            const int n = juce::jmin(subs[si].delaySamples, (int) subs[si].delayBuffer.size());
            for (int i = 0; i < n; ++i)
                subs[si].delayBuffer[(size_t) i] *= 1.25f;
        }
    }
    else if (nSub > 0 && subs[0].delaySamples < 40)
    {
        for (int si = 0; si < nSub; ++si)
        {
            const int n = juce::jmin(subs[si].delaySamples, (int) subs[si].delayBuffer.size());
            for (int i = 0; i < n; ++i)
                subs[si].delayBuffer[(size_t) i] *= 1.15f; // 10..25% a gusto
        }
    }

    zLP = 0.0f;
    zHP_LP = 0.0f;
    active = true;
    // curva di dinamica: più ripida per ridurre volume alle basse velocity
    gain = std::pow(juce::jlimit(0.0f, 1.0f, velocity01), 2.0f);
    releasing = false;
    releaseSamples = 0;
    releaseRemaining = 0;
    releaseEnv = 1.0f;
    releaseCoeff = 0.999f;
    sustainTail = false;
    sustainEnv = 1.0f;
    sustainCoeff = 0.9999f;

    // Inviluppo tonale: inizialmente 1, poi decade verso 0 (chiusura filtro nel tempo)
    toneEnv = 1.0f;
    {
        // tempo di chiusura dipende dalla velocity e dal registro
        // base 250 ms: a bassa vel chiusura più rapida, ad alta vel più lenta
        const float baseMs = 250.0f;
        const float velScale  = juce::jmap(juce::jlimit(0.0f, 1.0f, velocity01), 0.6f, 1.1f);
        const float freqScale = (lastFrequencyHz > 0.0f ? (float) std::pow(440.0f / lastFrequencyHz, 0.25) : 1.0f);
        const float toneMs = juce::jlimit(60.0f, 900.0f, baseMs * velScale * freqScale) * 2.0f;
        const double samples = juce::jmax(1.0, (toneMs * 0.001) * sr);
        toneCoeff = (float) std::exp(-1.0 / samples); // ~63% in toneMs, ~-60dB in ~5*toneMs
    }
    // Seed minimo dell'envelope dinamico: molto basso a velocity ridotta
    dynEnv = juce::jmax(dynEnv, lastVelocity01 * lastVelocity01 * 0.1f);
    loopEnv = 1.0f;
}

void KSVoice::noteOn(float frequencyHz, float velocity01, float pick01,
                     const juce::AudioBuffer<float>& excitationMono,
                     int excitationWindowSamples,
                     int excitationStartSample,
                     double excitationSampleRate)
{
    // Backwards-compat: single string (no detune)
    noteOnUnison(69, frequencyHz, velocity01, pick01,
                 excitationMono, excitationWindowSamples, excitationStartSample, excitationSampleRate,
                 1, 0.0f, 0u);
}

void KSVoice::noteOff(float releaseMs)
{
    if (!active) return;
    releasing = true;
    sustainTail = false;
    loopEnv = 1.0f;
    // Avvio release con durata richiesta (ms)
    const double ms = juce::jlimit(1.0, 1200000.0, (double) releaseMs * 4.0);
    releaseSamples = (int) juce::jmax(1.0, std::round((ms * 0.001) * sr));
    releaseRemaining = releaseSamples;
    releaseEnv = 1.0f;
    // coefficiente tale che dopo releaseSamples, env ~ 0.001
    releaseCoeff = std::pow(0.001f, 1.0f / (float) juce::jmax(1, releaseSamples));
    // Micro-ramp anti-step: imponi una costante minima (~1 ms)
    {
        const float minReleaseMs = 1.0f;
        const float a = std::exp(-1.0f / (0.001f * (float) minReleaseMs * (float) sr));
        releaseCoeff = std::min(releaseCoeff, a);
    }
    const float bodyTailMs = SRUtils::bodyTailMsForMidiNote(currentMidiNote);
    bodyEnv.noteOffMs(juce::jmax((float) ms, bodyTailMs));
}

void KSVoice::setTargetT60(float t60Seconds)
{
    targetT60 = juce::jlimit(0.05f, 6000.0f, t60Seconds);
}

void KSVoice::hardKill()
{
    active = false;
    releasing = false;
    releaseEnv = 0.0f;
    sustainTail = false;
    sustainEnv = 0.0f;
    loopEnv = 0.0f;
    zLP = 0.0f;
    zHP_LP = 0.0f;
    targetT60 = 5.0f;
    for (int si = 0; si < kMaxUnison; ++si)
    {
        auto& s = subs[si];
        s.active = false;
        s.ap_z = 0.0f;
        s.writeIndex = 0;
        std::fill(s.delayBuffer.begin(), s.delayBuffer.end(), 0.0f);
    }
}

bool KSVoice::isActive() const noexcept { return active; }

void KSVoice::render(juce::AudioBuffer<float>& buffer,
                     juce::AudioBuffer<float>& bodyBuffer,
                     int start, int numSamples, float outGain)
{
    // ensure at least one sub is runnable
    bool anySub = false; for (int i=0;i<nSub;++i) if (subs[i].active && subs[i].delaySamples > 1) { anySub = true; break; }
    if (!anySub)
    {
        if (bodyEnv.isActive())
        {
            for (int n = 0; n < numSamples; ++n)
                bodyEnv.next();
            if (!bodyEnv.isActive())
                active = false;
        }
        return;
    }
    if (!active && !bodyEnv.isActive())
        return;

    float panGainsL[kMaxUnison] {};
    float panGainsR[kMaxUnison] {};
    for (int si = 0; si < nSub; ++si)
    {
        const float angle = juce::jlimit(0.0f, 1.0f, subs[si].pan01)
                          * juce::MathConstants<float>::halfPi;
        panGainsL[si] = std::cos(angle);
        panGainsR[si] = std::sin(angle);
    }

    auto* left = buffer.getWritePointer(0, start);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1, start) : nullptr;
    float* bodyLeft = bodyBuffer.getNumChannels() > 0 ? bodyBuffer.getWritePointer(0, start) : nullptr;
    float* bodyRight = bodyBuffer.getNumChannels() > 1 ? bodyBuffer.getWritePointer(1, start) : nullptr;

    // Optional: HP gentle cap in release to avoid DC in very short loops
    const float aHPcap = std::exp(-2.0f * juce::MathConstants<float>::pi * 150.0f / (float) sr);

    for (int n = 0; n < numSamples; ++n)
    {
        float mixL = 0.0f, mixR = 0.0f;
        const float bodyGain = bodyEnv.next();

        // Apply release envelope per-sample and couple to internal loop energy
        float env = 1.0f;
        if (releasing)
        {
            releaseEnv *= releaseCoeff;
            loopEnv = releaseEnv;
            env = releaseEnv;
            if (releaseEnv < 1.0e-4f)
            {
                releasing = false;
                if (!bodyEnv.isActive())
                    active = false;
                env = 0.0f;
            }
        }

        // compute dynamic state once per sample from a representative sub
        float probe = 0.0f;
        for (int si = 0; si < nSub; ++si) { if (subs[si].active && subs[si].delaySamples > 0) { probe = subs[si].delayBuffer[(size_t) subs[si].writeIndex]; break; } }
        // Optional per-sample HP cap when releasing
        const float hpA_inst = releasing ? juce::jmax(hpA, aHPcap) : hpA;
        float yLP_HP_probe = (1.0f - hpA_inst) * probe + hpA_inst * zHP_LP; // lowpass on probe for HP
        zHP_LP = yLP_HP_probe;
        float yHP_probe = probe - yLP_HP_probe;

        // Dynamic envelope from rectified yHP of probe
        float level = std::abs(yHP_probe);
        // Fast attack / slower release smoothing
        if (level > dynEnv)
            dynEnv = dynEnv + (level - dynEnv) * (1.0f - dynAttackCoeff);
        else
            dynEnv = dynEnv + (level - dynEnv) * (1.0f - dynReleaseCoeff);
        // Map envelope into [0..1] with soft knee e chiusura nel tempo
        float dyn = juce::jlimit(0.0f, 1.0f, level * 4.0f); // heuristic scaling (istantaneo)
        dyn = 0.6f * dyn + 0.4f * dynEnv;                   // blend instant and smoothed
        // Applica inviluppo temporale per garantire chiusura anche con sustain costante
        dyn *= toneEnv;
        // Riduci apertura dinamica a bassa velocity per ammorbidire ulteriormente
        const float velDynScale = juce::jmap(lastVelocity01, 0.5f, 1.0f);
        dyn *= velDynScale;
        dyn = juce::jlimit(0.0f, 1.0f, dyn) * dynAmount;

        // Interpolate LP coefficient between base (darker) and bright
        float aLPinst = lpA_base + (lpA_bright - lpA_base) * dyn; // smaller 'a' -> brighter

        // Render each sub and accumulate L/R
        for (int si = 0; si < nSub; ++si)
        {
            auto& ss = subs[si];
            if (!ss.active || ss.delaySamples <= 0) continue;
            float x = ss.delayBuffer[(size_t) ss.writeIndex];
            // apply tiny allpass dispersion
            float ap_y = -ss.ap_a * x + ss.ap_z;
            ss.ap_z = x + ss.ap_a * ap_y;

            // High-pass 1-pole nel loop using shared hpA (capped if releasing)
            float yLP_HP = (1.0f - hpA_inst) * ap_y + hpA_inst * zHP_LP; // shared state keeps coherence
            float yHP = ap_y - yLP_HP;

            // Low-pass 1-pole nel loop (dynamic), shared state
            float yLP = (1.0f - aLPinst) * yHP + aLPinst * zLP;

            // Apply loop release envelope to internal energy during release
            const double nextD = ss.feedback * (double) yLP * (double) loopEnv;
            float next = (float) nextD;

            // write back with (potential) release later
            ss.delayBuffer[(size_t) ss.writeIndex] = next; // envelope applied on output mix
            if (++ss.writeIndex >= ss.delaySamples)
                ss.writeIndex = 0;

            // per-sub pan to stereo
            float s = next;
            mixL += s * panGainsL[si];
            mixR += s * panGainsR[si];
        }

        // Update shared filter states after using them for all subs
        zLP = (1.0f - aLPinst) * yHP_probe + aLPinst * zLP; // approximate state update based on probe

        // Aggiorna inviluppo tonale (chiusura nel tempo)
        toneEnv *= toneCoeff;

        float sOutL = (mixL * env) * outGain * gain * regGain;
        float sOutR = (mixR * env) * outGain * gain * regGain;
        if (sustainTail && !releasing)
        {
            sustainEnv *= sustainCoeff;
            sOutL *= sustainEnv; sOutR *= sustainEnv;
            if (sustainEnv < 1.0e-4f)
            {
                sustainTail = false;
                if (!bodyEnv.isActive())
                    active = false;
            }
        }
        left[n]  += sOutL;
        if (right) right[n] += sOutR;
        if (bodyLeft)
        {
            bodyLeft[n] += sOutL * bodyGain;
            if (bodyRight) bodyRight[n] += sOutR * bodyGain;
        }
    }

    // spegni quando energia residua è bassa, ma non interrompere un release in corso
    if (!releasing && !sustainTail)
    {
        float energy = 0.0f;
        for (int si = 0; si < nSub; ++si)
        {
            const int ds = juce::jmax(1, subs[si].delaySamples);
            for (int i = 0; i < ds; i += juce::jmax(1, ds / 8))
                energy += std::abs(subs[si].delayBuffer[(size_t) i]);
        }
        float thr = 1.0e-10f;
        const float thrScale = juce::jlimit(0.25f, 1.0f, 1.0f - 0.75f * lastD);
        thr *= thrScale;
        int dsSum = 0; for (int si=0; si<nSub; ++si) dsSum += subs[si].delaySamples;
        if (dsSum > 0)
            thr *= std::sqrt(juce::jlimit(1.0f, 60.0f, 60.0f / (float) juce::jmax(1, dsSum / juce::jmax(1, nSub))));
        if (energy < thr && !bodyEnv.isActive())
            active = false;
    }
}
