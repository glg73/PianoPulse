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

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>
#include "PianoPulseProcessor.h"
#include "PianoPulseEditor.h"
#include "BinaryData.h"
#include "StringGeometry.h"

// === SR-HELPERS: resampling buffer→buffer (Lagrange) ======================================
namespace {
    inline uint32_t nextHumanizationSeed(uint32_t& state) noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    // Resample offline: porta 'src' da srcSR → dstSR usando juce::LagrangeInterpolator (uno per canale).
    inline juce::AudioBuffer<float> resampleBuffer(const juce::AudioBuffer<float>& src,
                                                   double srcSR, double dstSR)
    {
        if (srcSR <= 0.0 || dstSR <= 0.0 || std::abs(dstSR - srcSR) < 1.0e-9)
            return src; // SR invalida o identica: nessun resample

        const int C = src.getNumChannels();
        const int inN = src.getNumSamples();
        const double speed = srcSR / dstSR;         // rapporto di consumo input / produzione output
        const int outN = std::max(1, (int) std::llround(inN * (dstSR / srcSR)));

        juce::AudioBuffer<float> dst(C, outN);
        dst.clear();

        // Pad di sicurezza per l’interpolatore
        const int pad = 8;
        for (int ch = 0; ch < C; ++ch)
        {
            juce::LagrangeInterpolator interp;
            interp.reset();

            juce::HeapBlock<float> tmp(inN + pad);
            std::memset(tmp.get(), 0, (size_t) (inN + pad) * sizeof(float));
            std::memcpy(tmp.get(), src.getReadPointer(ch), (size_t) inN * sizeof(float));

            float* out = dst.getWritePointer(ch);
            ignoreUnused(interp.process(speed, tmp.get(), out, outN));
        }

        return dst;
    }
} // namespace
// ===========================================================================================

namespace {
    inline float computeLinearDensityKgPerM(float gauge_mm, int midi)
    {
        const float rho = 7850.0f; // kg/m^3 (steel)
        const float g_mm = juce::jlimit(0.2f, 6.0f, gauge_mm);
        const float t = StringGeometry::norm01FromMidi(midi);
        const float d_core_mm = juce::jlimit(0.1f * g_mm, 0.95f * g_mm, juce::jmap(t, 0.35f, 0.85f) * g_mm);
        const float d_tot_m  = g_mm * 0.001f;
        const float d_core_m = d_core_mm * 0.001f;
        const float area_core = juce::MathConstants<float>::pi * 0.25f * d_core_m * d_core_m;
        const float area_wrap = juce::MathConstants<float>::pi * 0.25f * juce::jmax(0.0f, d_tot_m*d_tot_m - d_core_m*d_core_m);
        const float k_fill = 0.65f;
        const float mu = rho * (area_core + k_fill * area_wrap);
        return juce::jmax(1.0e-4f, mu);
    }
    inline float computeTensionN(float L_m, float mu_kg_m, float f_Hz)
    {
        return juce::jmax(1.0e-3f, mu_kg_m * (float) std::pow(2.0 * L_m * f_Hz, 2.0));
    }
    inline float median_T_over_mu()
    {
        static float cached = 0.0f;
        if (cached > 0.0f) return cached;
        std::vector<float> vals; vals.reserve(88);
        for (int n = 21; n <= 108; ++n)
        {
            const float L = StringGeometry::stringLengthMeters(n);
            const float g = StringGeometry::stringGaugeMm(n);
            const float mu = computeLinearDensityKgPerM(g, n);
            const float f = 440.0f * std::pow(2.0f, (n - 69) / 12.0f);
            const float T = computeTensionN(L, mu, f);
            vals.push_back(juce::jmax(1.0e-6f, T / juce::jmax(1.0e-6f, mu)));
        }
        std::sort(vals.begin(), vals.end());
        cached = vals[vals.size()/2];
        return cached;
    }
}

inline float decayT60FromMidi(int midiNote);

/* static inline float decayScaleFromD(float d01)
{
    const float d = juce::jlimit(0.0f, 1.0f, d01);
    const float minScale = 0.0002f;
    const float maxScale = 1024.0f;
    return std::exp(std::log(minScale) + d * (std::log(maxScale) - std::log(minScale)));
}
*/
//=====================================================
PianoPulseAudioProcessor::PianoPulseAudioProcessor()
: AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
                 .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
                 .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
                 ),
apvts(*this, nullptr, "Parameters", createParameterLayout()) // Inizializzazione del puntatore a editor
#ifndef JucePlugin_PreferredChannelConfigurations
, editor(nullptr)
    #endif
    , impulse()
{
#if JucePlugin_Build_Standalone
    static juce::Typeface* standaloneTypeface = nullptr;
    if (standaloneTypeface == nullptr)
    {
        if (auto tf = juce::Typeface::createSystemTypefaceFor(BinaryData::Brasley_Medium_otf,
                                                              BinaryData::Brasley_Medium_otfSize))
        {
            standaloneTypeface = tf.get();
            standaloneTypeface->incReferenceCount(); // Keep alive for process lifetime to avoid shutdown order crashes.
            juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface(tf);
        }
    }
#endif
    formatManager.registerBasicFormats();
    directoryScannerBackgroundThread.startThread(juce::Thread::Priority::normal);

    if (wrapperType == wrapperType_Standalone)
        loadStateFromDisk();
    // Hidden physics/unison flags default (ValueTree, not UI parameters)
    if (! apvts.state.hasProperty("PHYS_GEOM"))
        apvts.state.setProperty("PHYS_GEOM", true, nullptr);
    if (! apvts.state.hasProperty("UNISON_ENABLE"))
        apvts.state.setProperty("UNISON_ENABLE", true, nullptr);
    if (! apvts.state.hasProperty("UNISON_SPREAD_CENTS"))
        apvts.state.setProperty("UNISON_SPREAD_CENTS", 3.0f, nullptr);
}

PianoPulseAudioProcessor::~PianoPulseAudioProcessor()
{
    if (wrapperType == wrapperType_Standalone)
        saveStateToDisk();
}

//=====================================================
const juce::String PianoPulseAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PianoPulseAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool PianoPulseAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool PianoPulseAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double PianoPulseAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PianoPulseAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int PianoPulseAudioProcessor::getCurrentProgram()
{
    return 0;
}

void PianoPulseAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String PianoPulseAudioProcessor::getProgramName (int index)
{
    return {};
}

void PianoPulseAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//=====================================================
void PianoPulseAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Host domain config and transport preview
    hostFs = juce::jmax(1.0, sampleRate);
    // LagrangeInterpolator::process richiede speed = srcSR / dstSR (engine -> host)
    resampRatioOut = kEngineFs / hostFs;
    transportSource.prepareToPlay(samplesPerBlock, sampleRate);
    if (editor != nullptr) {
        editor->clearThumbnail();
    }
    // Prepare KS voices to fixed engine rate (48k)
    for (auto& v : ksVoices) v.prepare(kEngineFs, 4096);
    for (auto& vn : voiceNote) vn = -1;
    for (auto& kd : voiceKeyDown) kd = false;
    for (auto& sus : voiceSustained) sus = false;
    sustainDown = false;
    dcL.reset();
    dcR.reset();
    // Micro tilt EQ runs in engine domain (48k) right after per-note panning
    engineMaxBlock = (int) std::ceil(samplesPerBlock * (kEngineFs / hostFs)) + 64;
    tiltEQ.prepare(kEngineFs, 0.015f);
    tiltEQ.reset();
    tiltEQBody.prepare(kEngineFs, 0.015f);
    tiltEQBody.reset();

    // Prepara convoluzione finale (stereo) nel dominio engine (48k)
    {
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = kEngineFs;
        spec.maximumBlockSize = (juce::uint32) engineMaxBlock;
        spec.numChannels = (juce::uint32) getTotalNumOutputChannels();
        // Pre-size engine-domain temporary buffers
        irTemp.setSize((int) spec.numChannels, engineMaxBlock, false, false, true);
        engineBuffer.setSize((int) spec.numChannels, engineMaxBlock, false, false, true);
        bodySendBuffer.setSize((int) spec.numChannels, engineMaxBlock, false, false, true);
        // Load selectable IR variants (BinaryData-based with fallbacks)
        loadFinalIRVariants(spec);
    }

    // Prepare output resamplers (engine -> host)
    outResampL = std::make_unique<juce::LagrangeInterpolator>();
    outResampR = std::make_unique<juce::LagrangeInterpolator>();
    outResampL->reset();
    outResampR->reset();

    // Report initial latency based on selected IRs (converted to host samples)
    int sel = getSelectedIRIndex();
    int lat48 = finalIRLoaded[sel] ? (int) finalIRs[sel].getLatency() : 0;
    lastLatencyHost = (int) std::lround(lat48 * (hostFs / kEngineFs));
    setLatencySamples(lastLatencyHost);

    // IR wet tail decay (150 ms) at engine rate
    irWetCoeff = SRUtils::smoothCoeffMs(kEngineFs, 150.0);
    irWetEnv = 1.0f;
    irDecaying = false;
    woodRes.prepare(kEngineFs);
}

void PianoPulseAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
    if (outResampL) outResampL->reset();
    if (outResampR) outResampR->reset();
    dcL.reset();
    dcR.reset();
    tiltEQ.reset();
    tiltEQBody.reset();
    woodRes.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PianoPulseAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

namespace {
    // Median of L*mu proxy for energy across 88 keys (for register gain shaping)
    inline float median_L_mu()
    {
        static float cached = 0.0f;
        if (cached > 0.0f) return cached;
        std::vector<float> vals; vals.reserve(88);
        for (int n = 21; n <= 108; ++n)
        {
            const float L = StringGeometry::stringLengthMeters(n);
            const float g = StringGeometry::stringGaugeMm(n);
            const float mu = computeLinearDensityKgPerM(g, n);
            vals.push_back(L * mu);
        }
        std::sort(vals.begin(), vals.end());
        cached = vals[vals.size()/2];
        return cached;
    }
    // Physics-aware register gain: less boost where physical energy is larger
    inline float registerGainFromPhys(int midiNote)
    {
        const float L = StringGeometry::stringLengthMeters(midiNote);
        const float g = StringGeometry::stringGaugeMm(midiNote);
        const float mu = computeLinearDensityKgPerM(g, midiNote);
        const float Em = juce::jmax(1.0e-6f, median_L_mu());
        const float E  = juce::jmax(1.0e-6f, L * mu);
        float factor = std::pow(juce::jlimit(0.1f, 10.0f, E / Em), -0.20f);
        // keep similar dynamic span as legacy 1..2
        float base01 = (float) (juce::jlimit(21,108,midiNote) - 21) / 87.0f;
        float gBase = juce::jmap(base01, 1.0f, 2.0f);
        float gOut = juce::jlimit(0.5f, 3.0f, gBase * factor);
        // preserve presets: limit deviation ±15%
        float gMin = 0.85f * gBase, gMax = 1.15f * gBase;
        return juce::jlimit(gMin, gMax, gOut);
    }
}

float PianoPulseAudioProcessor::stringPos01(int midiNote) noexcept
{
    const int lo = 21, hi = 108;
    const float t = juce::jlimit(0.0f, 1.0f, (midiNote - lo) / (float) (hi - lo));
    const float s = 0.5f + 0.5f * std::tanh((t - 0.5f) * 2.0f);
    return juce::jlimit(0.0f, 1.0f, s);
}

float PianoPulseAudioProcessor::panFullFromMidi(int midiNote) noexcept
{
    // map to [-1..+1]
    return 2.0f * stringPos01(midiNote) - 1.0f;
}

void PianoPulseAudioProcessor::TiltMicroEQ::prepare(double sampleRate, float smoothingMs) noexcept
{
    fs = juce::jmax(1.0, sampleRate);
    smoothingSeconds = juce::jlimit(0.001f, 0.250f, smoothingMs);
    const double dt = 1.0 / fs;
    const double rcHigh = 1.0 / (juce::MathConstants<double>::twoPi * 3000.0);
    const double rcLow  = 1.0 / (juce::MathConstants<double>::twoPi * 300.0);
    alphaHigh = (float) (rcHigh / (rcHigh + dt));
    alphaLow  = (float) (dt / (rcLow + dt));

    highGainL.reset(fs, smoothingSeconds);
    highGainR.reset(fs, smoothingSeconds);
    lowGainL.reset(fs, smoothingSeconds);
    lowGainR.reset(fs, smoothingSeconds);
    highGainL.setCurrentAndTargetValue(0.0f);
    highGainR.setCurrentAndTargetValue(0.0f);
    lowGainL.setCurrentAndTargetValue(0.0f);
    lowGainR.setCurrentAndTargetValue(0.0f);
    reset();
}

void PianoPulseAudioProcessor::TiltMicroEQ::reset() noexcept
{
    hiStateL = hiStateR = 0.0f;
    loStateL = loStateR = 0.0f;
    prevInL = prevInR = 0.0f;
    highGainL.setCurrentAndTargetValue(0.0f);
    highGainR.setCurrentAndTargetValue(0.0f);
    lowGainL.setCurrentAndTargetValue(0.0f);
    lowGainR.setCurrentAndTargetValue(0.0f);
}

void PianoPulseAudioProcessor::TiltMicroEQ::setTargets(float highL, float highR,
                                                       float lowL, float lowR) noexcept
{
    constexpr float kTiltMax = 3.0f;
    const float clampedHighL = juce::jlimit(-kTiltMax, kTiltMax, highL);
    const float clampedHighR = juce::jlimit(-kTiltMax, kTiltMax, highR);
    const float clampedLowL  = juce::jlimit(-kTiltMax, kTiltMax, lowL);
    const float clampedLowR  = juce::jlimit(-kTiltMax, kTiltMax, lowR);

    const float gainHighL = juce::Decibels::decibelsToGain(clampedHighL) - 1.0f;
    const float gainHighR = juce::Decibels::decibelsToGain(clampedHighR) - 1.0f;
    const float gainLowL  = juce::Decibels::decibelsToGain(clampedLowL)  - 1.0f;
    const float gainLowR  = juce::Decibels::decibelsToGain(clampedLowR)  - 1.0f;

    highGainL.setTargetValue(gainHighL);
    highGainR.setTargetValue(gainHighR);
    lowGainL.setTargetValue(gainLowL);
    lowGainR.setTargetValue(gainLowR);
}

void PianoPulseAudioProcessor::TiltMicroEQ::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) noexcept
{
    const int channels = buffer.getNumChannels();
    if (channels <= 0 || numSamples <= 0)
        return;

    auto* left = buffer.getWritePointer(0, startSample);
    float* right = channels > 1 ? buffer.getWritePointer(1, startSample) : nullptr;

    if (right == nullptr)
    {
        highGainR.setCurrentAndTargetValue(0.0f);
        lowGainR.setCurrentAndTargetValue(0.0f);
        hiStateR = loStateR = 0.0f;
        prevInR = 0.0f;
    }

    for (int n = 0; n < numSamples; ++n)
    {
        const float inL = left[n];
        const float hiBlendL = highGainL.getNextValue();
        const float loBlendL = lowGainL.getNextValue();
        const float hpL = alphaHigh * (hiStateL + inL - prevInL);
        hiStateL = hpL;
        const float lpL = loStateL + alphaLow * (inL - loStateL);
        loStateL = lpL;
        prevInL = inL;
        left[n] = inL + hiBlendL * hpL + loBlendL * lpL;

        if (right != nullptr)
        {
            const float inR = right[n];
            const float hiBlendR = highGainR.getNextValue();
            const float loBlendR = lowGainR.getNextValue();
            const float hpR = alphaHigh * (hiStateR + inR - prevInR);
            hiStateR = hpR;
            const float lpR = loStateR + alphaLow * (inR - loStateR);
            loStateR = lpR;
            prevInR = inR;
            right[n] = inR + hiBlendR * hpR + loBlendR * lpR;
        }
    }
}

void PianoPulseAudioProcessor::smoothPanGains(PanState& st, float targetL, float targetR, float sr, float smoothMs) noexcept
{
    const double samples = juce::jmax(1.0, (smoothMs * 0.001) * (double)sr);
    const float a = (float) std::pow(0.001, 1.0 / samples); // -60 dB after smoothMs
    st.zL = a * st.zL + (1.0f - a) * targetL;
    st.zR = a * st.zR + (1.0f - a) * targetR;
    st.gL = st.zL;
    st.gR = st.zR;
}

void PianoPulseAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    if (clearVoicesRequested.exchange(false))
    {
        for (size_t i = 0; i < ksVoices.size(); ++i)
        {
            ksVoices[i].hardKill();
            voiceNote[i] = -1;
            voiceKeyDown[i] = false;
            voiceSustained[i] = false;
        }
        sustainDown = false;
        activeNotesCount.set(0);
        smokeAlphaTarget.set(0.0f);
    }
    auto seedPtr = impulse.getSeedShared();
    double seedSR = impulse.getSeedSampleRate();
    auto seedPtrVerify = impulse.getSeedShared();
    if (seedPtrVerify != seedPtr)
    {
        seedPtr = seedPtrVerify;
        seedSR = impulse.getSeedSampleRate();
    }
    const bool seedOk = (seedPtr && seedPtr->getNumSamples() > 0);

    if (! seedOk)
    {
        buffer.clear();
        return;
    }

    juce::ScopedNoDenormals noDenormals;
    const int numOut = buffer.getNumSamples();
    const int engineN = (int) std::ceil(numOut * (kEngineFs / hostFs));
    const int outputChannels = juce::jmax(1, getTotalNumOutputChannels());
    engineBuffer.setSize(outputChannels, engineN, false, false, true);
    bodySendBuffer.setSize(outputChannels, engineN, false, false, true);
    engineBuffer.clear();
    bodySendBuffer.clear();

    const float dAmt01 = juce::jlimit(0.0f, 1.0f,
                                      apvts.getRawParameterValue("D") ? apvts.getRawParameterValue("D")->load() : 0.5f);
    float lpHz = apvts.getRawParameterValue("LP")->load();
    float hpHz = apvts.getRawParameterValue("HP")->load();
    hpHz = juce::jlimit(20.0f, juce::jmin(500.0f, lpHz - 50.0f), hpHz);
    lpHz = juce::jlimit(juce::jmax(600.0f, hpHz + 50.0f), 20000.0f, lpHz);
    const float outGain = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("V")->load());
    const float msPct = apvts.getRawParameterValue("MS") ? apvts.getRawParameterValue("MS")->load() : 100.0f;
    const float width01 = juce::jlimit(0.0f, 1.0f, msPct * 0.01f);
    int rendered = 0;
    auto renderUntil = [&](int position)
    {
        const int end = juce::jlimit(rendered, engineN, position);
        const int length = end - rendered;
        if (length <= 0)
            return;
        float tiltHighL = 0.0f, tiltHighR = 0.0f;
        float tiltLowL = 0.0f, tiltLowR = 0.0f;
        renderVoicesWithPanning(rendered, length, outGain, dAmt01, lpHz, hpHz, width01,
                                tiltHighL, tiltHighR, tiltLowL, tiltLowR, bodySendBuffer);
        tiltEQ.setTargets(tiltHighL, tiltHighR, tiltLowL, tiltLowR);
        tiltEQ.process(engineBuffer, rendered, length);
        tiltEQBody.setTargets(tiltHighL, tiltHighR, tiltLowL, tiltLowR);
        tiltEQBody.process(bodySendBuffer, rendered, length);
        rendered = end;
    };
    const float decayMul = std::pow(2.0f, (dAmt01 - 0.5f) * 4.0f);
    auto mapReleaseMs = [decayMul, dAmt01](int midiNote)
    {
        const int lowA = 21;   // A0
        const int highC = 108; // C8
        const double minMs = 30.0;  // at C8
        const double maxMs = 100.0; // at A0
        int n = juce::jlimit(lowA, highC, midiNote);
        double t = (double)(n - lowA) / (double)(highC - lowA); // 0 at A0 .. 1 at C8
        const float baseMs = (float) juce::jmap((float) t, (float) maxMs, (float) minMs);
        const float d = dAmt01;
        const float minRelMs = 25.0f;
        const float maxRelMs = 600000.0f;
        const float relMsFromD = std::exp(std::log(minRelMs) + d * (std::log(maxRelMs) - std::log(minRelMs)));
        const float relMs = juce::jmax(baseMs, relMsFromD);
        return juce::jlimit(20.0f, 600000.0f, relMs);
    };

    const int seedLen = seedPtr->getNumSamples();

    // Gestione MIDI: richiedi start su NoteOn (deferito al MessageThread via timer UI)
    for (const auto metadata : midiMessages)
    {
        const int hostPosition = juce::jlimit(0, numOut, metadata.samplePosition);
        renderUntil((int) std::ceil(hostPosition * (kEngineFs / hostFs)));
        const auto message = metadata.getMessage();

        if (message.isNoteOnOrOff())
        {
            auto findVoiceForNote = [&](int midi) -> int
            {
                for (int i = 0; i < (int) ksVoices.size(); ++i)
                    if (voiceNote[(size_t) i] == midi && ksVoices[(size_t) i].isActive())
                        return i;
                return -1;
            };

            // Treat Note-On with velocity 0 as Note-Off
            const bool isZeroVel = message.isNoteOn() && message.getFloatVelocity() <= 0.0f;
            if (message.isNoteOn() && !isZeroVel)
            {
                // Calcola la frequenza in base all'accordatura selezionata e al riferimento A4
                const int noteNum = message.getNoteNumber();
                // Limita l'estensione alle 88 note del pianoforte (A0..C8)
                if (noteNum < 21 || noteNum > 108)
                    continue;

                for (size_t i = 0; i < ksVoices.size(); ++i)
                {
                    if (voiceNote[i] == noteNum && ksVoices[i].isActive())
                    {
                        if (voiceKeyDown[i])
                            activeNotesCount.set(juce::jmax(0, activeNotesCount.get() - 1));
                        ksVoices[i].hardKill();
                        voiceNote[i] = -1;
                        voiceKeyDown[i] = false;
                        voiceSustained[i] = false;
                    }
                }

                const float freq = tunedFrequency(noteNum);
                const int vel7 = juce::jlimit(0, 127, (int) std::lround((double) message.getFloatVelocity() * 127.0));
                // alpha con curva via moltiplicazione del fattore shape
                const float vNorm = juce::jlimit(0.0f, 1.0f, (float) (vel7 / 127.0f) * 3);

                // Curva leggera: il fattore di moltiplicazione cresce con la velocity.
                // Es.: 0.8× ai colpi deboli → 1.2× ai colpi forti (tweakabile).
                const float shape = juce::jmap(vNorm, 1.2f, 0.7f);

                // Applica la curva e limita a [0..1]
                const float alpha = juce::jlimit(0.0f, 1.0f, vNorm * shape);
                smokeAlphaTarget.set(alpha);

                int chosen = findVoiceForNote(noteNum);
                const bool retriggerSame = (chosen >= 0);
                if (! retriggerSame)
                {
                    for (int i = 0; i < (int) ksVoices.size(); ++i)
                        if (! ksVoices[(size_t) i].isActive()) { chosen = i; break; }
                    if (chosen < 0)
                    {
                        chosen = lastStolen;
                        lastStolen = (lastStolen + 1) % (int) ksVoices.size();
                    }
                    activeNotesCount.set(activeNotesCount.get() + 1);
                }

                // pick position fisso (0..1)
                float pick = 0.3f;
                if (seedOk)
                {
                    ksVoices[(size_t) chosen].setTargetT60(decayT60FromMidi(noteNum));
                    // Durata finestra impulso (ms) controllata da parametro IS, come in ArcoPulse (1..32 ms)
                    float isMs = 20.0f;
                    if (auto* p = apvts.getRawParameterValue("IS")) isMs = p->load();
                    isMs = juce::jlimit(1.0f, 32.0f, isMs);
                    // Velocity scaling (graphics unaffected): concave curve for softer low-vel attacks
                    {
                        const int v = juce::jlimit(1, 127, vel7);
                        const float vNorm2 = (float) (v - 1) / 126.0f; // [0..1]
                        // gamma-concave mapping; range ~[0.45 .. 1.15]
                        const float gamma = 0.55f;
                        const float t     = std::pow(vNorm2, gamma);
                        const float scale = juce::jlimit(0.45f, 1.15f, 1.15f - 0.70f * t);
                        isMs *= scale;
                    }
                    const int winSamples = juce::jlimit(1, seedLen, (int) std::llround(isMs * seedSR * 0.001));

                    float posNorm = 0.0f;
                    if (auto* p = apvts.getRawParameterValue("IRPOS"))
                        posNorm = p->load();
                    const int maxStart = juce::jmax(0, seedLen - juce::jmax(1, winSamples));
                    const int rawStart = (seedLen > 1)
                        ? (int) std::round(posNorm * (double) (seedLen - 1))
                        : 0;
                    const int startSample = juce::jlimit(0, maxStart, rawStart);
                    const float vel01 = juce::jlimit(0.0f, 1.0f, (float) vel7 / 127.0f);
                    // Pan per-voice sarà applicato e aggiornato in base a MS prima del render.
                    // Applica guadagno di registro in base a L e mu
                    ksVoices[(size_t) chosen].setRegisterGain(registerGainFromPhys(noteNum));
                    const bool unisonOn = (bool) apvts.state.getProperty("UNISON_ENABLE", true);
                    const int nSub = unisonOn ? StringGeometry::unisonCountForMidi(noteNum) : 1;
                    const float spreadCents = (float) (double) apvts.state.getProperty("UNISON_SPREAD_CENTS", 3.0f);
                    const uint32_t humanizationSeed = nextHumanizationSeed(humanizationState);
                    ksVoices[(size_t) chosen].noteOnUnison(noteNum, freq, vel01, pick,
                                                           *seedPtr, winSamples, startSample, seedSR,
                                                           nSub, juce::jlimit(0.0f, 25.0f, spreadCents),
                                                           humanizationSeed);
                    voiceNote[(size_t) chosen] = noteNum;
                    voiceKeyDown[(size_t) chosen] = true;
                    voiceSustained[(size_t) chosen] = false;
                }
            }
        else if (message.isNoteOff() || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
        {
            const int offNote = message.getNoteNumber();
            // Ignora rilasci fuori dall'estensione 88 tasti
            if (offNote < 21 || offNote > 108)
                continue;
            bool decremented = false;
            for (size_t i = 0; i < ksVoices.size(); ++i)
            {
                if (voiceNote[i] == offNote)
                {
                    if (sustainDown)
                    {
                        // rimanda lo stop fino al rilascio del pedale
                        voiceKeyDown[i] = false;
                        voiceSustained[i] = true;
                        // imposta coda di sustain lunga in base al registro e alla velocity della nota
                        // mappa: gravi (<=45): 20-30s, medi (46..72): 10-20s, acuti (>72): 4-8s
                        const float vel01 = message.getFloatVelocity();
                        double minS = 10.0, maxS = 20.0;
                        if (offNote <= 45) { minS = 20.0; maxS = 30.0; }
                        else if (offNote > 72) { minS = 4.0; maxS = 8.0; }
                        // interpola con la velocity
                        const double sustainSec = minS + (maxS - minS) * juce::jlimit(0.0f, 1.0f, vel01);
                        ksVoices[i].startSustainTail(sustainSec);
                        // Nota fisicamente rilasciata: decrementa il contatore dei tasti premuti
                        activeNotesCount.set(juce::jmax(0, activeNotesCount.get() - 1));
                        decremented = true;
                    }
                    else
                    {
                        ksVoices[i].noteOff(mapReleaseMs(offNote));
                        // Non azzerare subito: verrà azzerata quando la voce termina
                        voiceKeyDown[i] = false;
                        voiceSustained[i] = false;
                        activeNotesCount.set(juce::jmax(0, activeNotesCount.get() - 1));
                        decremented = true;
                    }
                    break;
                }
            }
            // Fallback: if the voice was stolen or not found, still decrement to allow smoke to fade
            if (!decremented)
                activeNotesCount.set(juce::jmax(0, activeNotesCount.get() - 1));
        }
        }
        else if (message.isController())
        {
            if (message.getControllerNumber() == 64) // sustain pedal
            {
                const int val = message.getControllerValue();
                const bool nowDown = val >= 64;
                if (nowDown && !sustainDown)
                {
                    sustainDown = true;
                }
                else if (!nowDown && sustainDown)
                {
                    sustainDown = false;
                    // rilascia tutte le voci che sono solo sostenute (tasto non premuto)
                    for (size_t i = 0; i < ksVoices.size(); ++i)
                    {
                        // Rilascia qualsiasi voce non tenuta fisicamente, anche se il flag voiceSustained
                        // non fosse stato impostato per via di messaggi fuori ordine
                        if (voiceNote[i] != -1 && !voiceKeyDown[i])
                        {
                            ksVoices[i].noteOff(mapReleaseMs(voiceNote[i]));
                            // ritarda l'azzeramento finché la voice non è spenta
                            voiceSustained[i] = false;
                        }
                    }
                }
            }
        }
        else if (message.isAllNotesOff())
        {
            sustainDown = false;
            activeNotesCount.set(0);
            for (size_t i = 0; i < ksVoices.size(); ++i)
            {
                int n = voiceNote[i] >= 0 ? voiceNote[i] : 69;
                ksVoices[i].noteOff(mapReleaseMs(n));
                // flags cleared when voice really stops
                voiceKeyDown[i] = false;
                voiceSustained[i] = false;
            }
        }
    }
    renderUntil(engineN);

    // Trigger IR wet decay when no keys are down and sustain is off
    if (!sustainDown && activeNotesCount.get() <= 0)
    {
        if (!irDecaying) { irDecaying = true; irWetEnv = 1.0f; }
    }
    else
    {
        irDecaying = false;
        irWetEnv = 1.0f;
    }
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());
    
    const float wet = apvts.getRawParameterValue("IRW") ? apvts.getRawParameterValue("IRW")->load() : 1.0f;
    if (bodySendBuffer.getNumChannels() > 0)
    {
        if (irTemp.getNumChannels() != bodySendBuffer.getNumChannels() || irTemp.getNumSamples() < engineN)
            irTemp.setSize(bodySendBuffer.getNumChannels(), engineN, false, false, true);
        for (int ch = 0; ch < bodySendBuffer.getNumChannels(); ++ch)
        {
            const float* in = bodySendBuffer.getReadPointer(ch);
            float* out = irTemp.getWritePointer(ch);
            const bool right = (ch == 1);
            for (int n = 0; n < engineN; ++n)
                out[n] = woodRes.processSample(in[n], right);
        }
    }

    const int dcChannels = engineBuffer.getNumChannels();
    if (dcChannels > 0)
    {
        auto* L = engineBuffer.getWritePointer(0);
        auto* R = dcChannels > 1 ? engineBuffer.getWritePointer(1) : nullptr;
        for (int n = 0; n < engineN; ++n)
        {
            float l = dcL.process(L[n], 0.995f);
            if (!std::isfinite(l)) l = 0.0f;
            L[n] = l;
            if (R != nullptr)
            {
                float r = dcR.process(R[n], 0.995f);
                if (!std::isfinite(r)) r = 0.0f;
                R[n] = r;
            }
        }
        if (R == nullptr)
            dcR.reset();
    }

    // Convoluzione finale stereo (engine domain) con controllo wet/dry
    {
        int sel = getSelectedIRIndex();
        juce::dsp::Convolution* conv = nullptr;
        if (sel >= 0 && sel < kNumIRVariants && finalIRLoaded[sel])
            conv = &finalIRs[sel];
        else
        {
            for (int i = 0; i < kNumIRVariants; ++i) if (finalIRLoaded[i]) { conv = &finalIRs[i]; break; }
        }
        if (conv != nullptr)
        {
            const float dry = 1.0f - wet;

            if (wet > 0.001f)
            {
                juce::dsp::AudioBlock<float> bodyBlock(bodySendBuffer);
                juce::dsp::ProcessContextReplacing<float> bodyCtx(bodyBlock);
                conv->process(bodyCtx);

                if (wet >= 0.999f)
                {
                    if (irDecaying)
                    {
                        for (int n = 0; n < engineN; ++n)
                        {
                            irWetEnv *= irWetCoeff;
                            for (int ch = 0; ch < bodySendBuffer.getNumChannels(); ++ch)
                                bodySendBuffer.getWritePointer(ch)[n] *= irWetEnv;
                        }
                    }

                    for (int ch = 0; ch < engineBuffer.getNumChannels(); ++ch)
                        engineBuffer.copyFrom(ch, 0, bodySendBuffer, ch, 0, engineN);
                }
                else
                {
                    if (irDecaying)
                    {
                        for (int n = 0; n < engineN; ++n)
                        {
                            irWetEnv *= irWetCoeff;
                            const float wetN = wet * irWetEnv;
                            for (int ch = 0; ch < engineBuffer.getNumChannels(); ++ch)
                            {
                                float* d = engineBuffer.getWritePointer(ch);
                                const float* w = bodySendBuffer.getReadPointer(ch);
                                d[n] = dry * d[n] + wetN * w[n];
                            }
                        }
                    }
                    else
                    {
                        for (int ch = 0; ch < engineBuffer.getNumChannels(); ++ch)
                        {
                            float* d = engineBuffer.getWritePointer(ch);
                            const float* w = bodySendBuffer.getReadPointer(ch);
                            for (int n = 0; n < engineN; ++n)
                                d[n] = dry * d[n] + wet * w[n];
                        }
                    }
                }
            }
        }
    }

    const float woodMix = 0.12f * wet;
    if (woodMix > 0.0001f && irTemp.getNumChannels() > 0)
    {
        for (int ch = 0; ch < engineBuffer.getNumChannels(); ++ch)
        {
            float* d = engineBuffer.getWritePointer(ch);
            const float* w = irTemp.getReadPointer(ch);
            for (int n = 0; n < engineN; ++n)
                d[n] += w[n] * woodMix;
        }
    }

    // Stereo width (Mid/Side) post-IR in engine domain
    if (engineBuffer.getNumChannels() >= 2 && std::abs(width01 - 1.0f) > 1.0e-6f)
    {
        auto* L = engineBuffer.getWritePointer(0);
        auto* R = engineBuffer.getWritePointer(1);
        for (int i = 0; i < engineN; ++i)
        {
            const float mid  = 0.5f * (L[i] + R[i]);
            const float side = 0.5f * (L[i] - R[i]) * width01;
            L[i] = mid + side;
            R[i] = mid - side;
        }
    }

    for (int ch = 0; ch < engineBuffer.getNumChannels(); ++ch)
    {
        auto* data = engineBuffer.getWritePointer(ch);
        for (int n = 0; n < engineN; ++n)
        {
            float s = data[n];
            if (!std::isfinite(s)) s = 0.0f;
            data[n] = softClip(s);
        }
    }

    // Resample engine -> host
    buffer.clear();
    if (buffer.getNumChannels() > 0)
        juce::ignoreUnused(outResampL->process(resampRatioOut, engineBuffer.getReadPointer(0), buffer.getWritePointer(0), numOut));
    if (buffer.getNumChannels() > 1)
        juce::ignoreUnused(outResampR->process(resampRatioOut, engineBuffer.getReadPointer(1), buffer.getWritePointer(1), numOut));

   #if JUCE_DEBUG
    {
        static bool printed = false;
        if (!printed)
        {
            printed = true;
            juce::Logger::writeToLog(juce::String::formatted("[SR] hostFs=%.1f engineFs=%.1f ratioOut=%.6f seedFs=%.1f",
                                        hostFs, kEngineFs, resampRatioOut, seedSR));
        }
    }
   #endif

    // Update latency if IR selection changed
    {
        int sel2 = getSelectedIRIndex();
        int lat48 = finalIRLoaded[sel2] ? (int) finalIRs[sel2].getLatency() : 0;
        int latH = (int) std::lround(lat48 * (hostFs / kEngineFs));
        if (latH != lastLatencyHost) { setLatencySamples(latH); lastLatencyHost = latH; }
    }
}

//=====================================================
bool PianoPulseAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* PianoPulseAudioProcessor::createEditor()
{
    return new PianoPulseAudioProcessorEditor (*this);
}

int PianoPulseAudioProcessor::getSelectedIRIndex() const
{
    int idx = 0;
    if (auto* p = apvts.getRawParameterValue("IRSEL"))
        idx = (int) p->load();
    return juce::jlimit(0, kNumIRVariants - 1, idx);
}

void PianoPulseAudioProcessor::renderVoicesWithPanning(int startSample, int engineSamples, float outGain,
                                                       float dAmt01, float lpHz, float hpHz,
                                                       float width01,
                                                       float& hiTiltLeft, float& hiTiltRight,
                                                       float& loTiltLeft, float& loTiltRight,
                                                       juce::AudioBuffer<float>& bodyBuffer)
{
    hiTiltLeft = hiTiltRight = loTiltLeft = loTiltRight = 0.0f;
    int tiltContribs = 0;
    constexpr float kTiltMax = 3.0f;
    constexpr float kTiltShape = 0.70f;
    constexpr float fracHigh = 0.85f;
    constexpr float fracLow  = 0.15f;

    const float dClamped = juce::jlimit(0.0f, 1.0f, dAmt01);

    // Update per-voice base pan and assign unison spread
    for (size_t i = 0; i < ksVoices.size(); ++i)
    {
        if (voiceNote[i] >= 0 && ksVoices[i].isActive())
        {
            const float panFull = panFullFromMidi(voiceNote[i]); // -1..+1
            const float panScaled = panFull * width01; // apply width control
            // equal-power mapping with soft extremes to reach ~95%/5%
            const float pan01 = juce::jlimit(0.0f, 1.0f, panScaled * 0.5f + 0.5f);
            const float epsilon = (float) (std::asin(std::sqrt(0.05)) / juce::MathConstants<float>::halfPi); // ~0.143
            const float pan01c = juce::jlimit(0.0f, 1.0f, epsilon + (1.0f - 2.0f * epsilon) * pan01);
            const float spread01 = juce::jmap(width01, 0.0f, 1.0f, 0.0f, 0.06f);
            ksVoices[i].setUnisonPan(pan01c, spread01);

            const float panAbs = std::abs(panScaled);
            if (panAbs > 1.0e-4f)
            {
                const float shaped = std::pow(panAbs, kTiltShape);
                const float base = juce::jlimit(0.0f, kTiltMax, kTiltMax * shaped * width01);
                const float hi = base * fracHigh;
                const float lo = base * fracLow;
                const bool panIsLeft = (panScaled < 0.0f);
                if (panIsLeft)
                {
                    hiTiltLeft  += hi;
                    hiTiltRight -= hi;
                    loTiltLeft  -= lo;
                    loTiltRight += lo;
                }
                else
                {
                    hiTiltLeft  -= hi;
                    hiTiltRight += hi;
                    loTiltLeft  += lo;
                    loTiltRight -= lo;
                }
                ++tiltContribs;
            }
        }
    }

    const bool physOn = (bool) apvts.state.getProperty("PHYS_GEOM", true);
#if JUCE_DEBUG
    jassert(physOn && "PHYS_GEOM should remain enabled; legacy KS path is deprecated");
#endif
    static std::array<bool, 128> logged{};

    for (size_t i = 0; i < ksVoices.size(); ++i)
    {
        auto& v = ksVoices[i];
        if (physOn && voiceNote[i] >= 0 && v.isActive())
        {
            const int n = voiceNote[i];
            StringPhys sp;
            sp.midi = n;
            sp.L_m = StringGeometry::stringLengthMeters(n);
            sp.gauge_mm = StringGeometry::stringGaugeMm(n);
            sp.mu_kg_m = computeLinearDensityKgPerM(sp.gauge_mm, n);
            const float f = tunedFrequency(n);
            sp.T_N = computeTensionN(sp.L_m, sp.mu_kg_m, f);

            ksVoices[i].setTargetT60(decayT60FromMidi(n));

           #if JUCE_DEBUG
            auto clampWarn = [&](const char* what, float& val, float lo, float hi)
            {
                if (val < lo || val > hi)
                {
                    juce::Logger::writeToLog(juce::String::formatted("[PHYS] WARN %s out of range for MIDI %d: %.3f -> clamped to [%.3f..%.3f]", what, n, val, lo, hi));
                    val = juce::jlimit(lo, hi, val);
                }
            };
            clampWarn("L(m)", sp.L_m, 0.08f, 2.80f);
            clampWarn("gauge(mm)", sp.gauge_mm, 0.50f, 4.00f);
            clampWarn("T(N)", sp.T_N, 300.0f, 1000.0f);
           #endif

            v.setParamsPhysicalAware(dClamped, lpHz, hpHz, sp);

            if (!logged[(size_t) n])
            {
                const float t60Min = 0.25f;
                const float t60Max = 30.0f;
                const float t60Curve = std::pow(dClamped, 0.8f);
                const float t60 = std::exp(std::log(t60Min) + t60Curve * (std::log(t60Max) - std::log(t60Min)));
                const double fb = loopLossFor(sp, t60, kEngineFs);
                const float tau = juce::jmax(1.0e-6f, sp.T_N / juce::jmax(1.0e-6f, sp.mu_kg_m));
                const float K = median_T_over_mu();
                float physScaleLP = juce::jlimit(0.85f, 1.35f, std::pow(juce::jlimit(0.2f, 5.0f, tau / juce::jmax(1.0e-6f, K)), 0.12f));
                float physScaleHP = physScaleLP;
                const float lpToneScale = juce::jmap(dClamped, 0.88f, 1.12f);
                const float hpToneScale = juce::jmap(dClamped, 1.12f, 0.88f);
                const float lpDisplayHz = lpHz * physScaleLP * lpToneScale;
                const float hpDisplayHz = hpHz * physScaleHP * hpToneScale;
                const bool unisonOn = (bool) apvts.state.getProperty("UNISON_ENABLE", true);
                const int nSub = unisonOn ? StringGeometry::unisonCountForMidi(n) : 1;
                const float spreadCents = (float) (double) apvts.state.getProperty("UNISON_SPREAD_CENTS", 3.0f);
                const float msPct2 = apvts.getRawParameterValue("MS") ? apvts.getRawParameterValue("MS")->load() : 100.0f;
                const float width01b = juce::jlimit(0.0f, 1.0f, msPct2 * 0.01f);
                const float panFull = panFullFromMidi(n);
                const float pan01 = juce::jlimit(0.0f, 1.0f, panFull * 0.5f + 0.5f);
                const float epsilon = (float) (std::asin(std::sqrt(0.05)) / juce::MathConstants<float>::halfPi);
                const float panBase = juce::jlimit(0.0f, 1.0f, epsilon + (1.0f - 2.0f * epsilon) * pan01);
                const float spread01 = juce::jmap(width01b, 0.0f, 1.0f, 0.0f, 0.06f);
                juce::Logger::writeToLog(juce::String::formatted(
                    "[PHYS][Unison] MIDI %d: N=%d Δ=%.1fc L=%.3fm g=%.2fmm μ=%.5fkg/m T=%.1fN fb=%.6f LP=%.1fHz HP=%.1fHz panBase=%.3f spread=%.3f",
                    n, nSub, spreadCents, sp.L_m, sp.gauge_mm, sp.mu_kg_m, sp.T_N, fb, lpDisplayHz, hpDisplayHz, panBase, spread01));
                logged[(size_t) n] = true;
            }
        }
        else
        {
            v.setTargetT60(decayT60FromMidi(voiceNote[i] >= 0 ? voiceNote[i] : 69));
            v.setParams(dClamped, lpHz, hpHz);
        }
        v.render(engineBuffer, bodyBuffer, startSample, engineSamples, outGain);
        // Dopo il render, azzera voiceNote quando la voce è realmente spenta
        if (voiceNote[i] >= 0 && !ksVoices[i].isActive())
        {
            voiceNote[i] = -1;
            voiceKeyDown[i] = false;
            voiceSustained[i] = false;
        }
    }

    if (tiltContribs > 0)
    {
        const float inv = 1.0f / (float) tiltContribs;
        hiTiltLeft  = juce::jlimit(-kTiltMax, kTiltMax, hiTiltLeft  * inv);
        hiTiltRight = juce::jlimit(-kTiltMax, kTiltMax, hiTiltRight * inv);
        loTiltLeft  = juce::jlimit(-kTiltMax, kTiltMax, loTiltLeft  * inv);
        loTiltRight = juce::jlimit(-kTiltMax, kTiltMax, loTiltRight * inv);
    }
    else
    {
        hiTiltLeft = hiTiltRight = loTiltLeft = loTiltRight = 0.0f;
    }
}

void PianoPulseAudioProcessor::loadFinalIRVariants(const juce::dsp::ProcessSpec& spec)
{
    for (int i = 0; i < kNumIRVariants; ++i)
    {
        finalIRs[i].reset();
        finalIRs[i].prepare(spec);
        finalIRLoaded[i] = false;
    }

    auto loadFromBinaryNames = [&](int which, std::initializer_list<const char*> names)
    {
        for (const char* nm : names)
        {
            int size = 0;
            const void* data = BinaryData::getNamedResource(nm, size);
            if (data != nullptr && size > 0)
            {
                juce::AudioFormatManager afm; afm.registerBasicFormats();
                auto mem = std::make_unique<juce::MemoryInputStream>(data, (size_t) size, false);
                std::unique_ptr<juce::AudioFormatReader> rdr(afm.createReaderFor(std::move(mem)));
                if (rdr != nullptr)
                {
                    juce::AudioBuffer<float> ir((int) rdr->numChannels, (int) rdr->lengthInSamples);
                    rdr->read(&ir, 0, (int) rdr->lengthInSamples, 0, true, true);
                    try
                    {
                        // Resample IR directly to engine SR (48k) before load
                        juce::AudioBuffer<float> irEng = resampleBuffer(ir, rdr->sampleRate, kEngineFs);
                        finalIRs[which].loadImpulseResponse(std::move(irEng), kEngineFs,
                                                             juce::dsp::Convolution::Stereo::yes,
                                                             juce::dsp::Convolution::Trim::no,
                                                             juce::dsp::Convolution::Normalise::yes);
                        finalIRLoaded[which] = true;
                        juce::Logger::writeToLog(juce::String("Loaded IR variant ") + juce::String(which) +
                                                 " at engine SR " + juce::String((int) kEngineFs) +
                                                 " from BinaryData: " + nm);
                        return;
                    }
                    catch (...) { finalIRLoaded[which] = false; }
                }
            }
        }
    };

    // Index mapping: 0 -> Concert Grand, 1 -> Concert Upright, 2 -> Parlor Grand
    loadFromBinaryNames(0, { "Concert_Grand_wav" });
    loadFromBinaryNames(1, { "Concert_Upright_wav" });
    loadFromBinaryNames(2, { "Parlor_Grand_wav" });

    if (!finalIRLoaded[0] && !finalIRLoaded[1] && !finalIRLoaded[2])
        juce::Logger::writeToLog("No piano IRs found (Concert/Parlor/Upright); convolver bypassed (dry-only)");
}

//=====================================================
void PianoPulseAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
    // Aggiorna il path corrente nel ValueTree se disponibile
    if (impulse.isLoaded() && impulse.getFile().existsAsFile())
        apvts.state.setProperty("CurrentFile", impulse.getFile().getFullPathName(), nullptr);
    else
        apvts.state.removeProperty("CurrentFile", nullptr);

    juce::MemoryOutputStream mos(destData, true);
    apvts.state.writeToStream(mos);
}

void PianoPulseAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
    auto tree = juce::ValueTree::readFromData(data, sizeInBytes);
    if( tree.isValid() )
    {
        apvts.replaceState(tree);
        stateLoadedFromHost = true;
        if (auto url = apvts.state.getProperty("CurrentFile", {}); url != var())
        {
            File file(url.toString());
            if (file.existsAsFile())
            {
                // Carica l'impulso per l'eccitazione KS
                loadAudioFile(file);

                if (getLoadedAudioFile() == file)
                    transportSourceCreator.requestTransportForURL(juce::URL(file));
                else
                    clearLoadedAudio();
            }
            else
                clearLoadedAudio();
        }
        else
            clearLoadedAudio();

        if (wrapperType == wrapperType_Standalone)
            saveStateToDisk();
    }
}

AudioProcessorValueTreeState::ParameterLayout PianoPulseAudioProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    // IS (ms): finestra impulso 1..32 ms, step 0.1 ms
    {
        juce::NormalisableRange<float> r (1.0f, 32.0f, 0.1f);
        layout.add(std::make_unique<juce::AudioParameterFloat>("IS", "IS", r, 20.0f));
    }

    // LP (Hz): 600..20000, skew log con centro ~1000 Hz
    {
        juce::NormalisableRange<float> r (600.0f, 20000.0f, 0.0f, 0.5f);
        r.setSkewForCentre(1000.0f);
        layout.add(std::make_unique<juce::AudioParameterFloat>("LP", "LP", r, 6000.0f));
    }

    // HP (Hz): 20..500, skew log con centro ~200 Hz
    {
        juce::NormalisableRange<float> r (20.0f, 500.0f, 0.0f, 0.5f);
        r.setSkewForCentre(200.0f);
        layout.add(std::make_unique<juce::AudioParameterFloat>("HP", "HP", r, 20.0f));
    }

    // D (decay/amount): 0..1
    layout.add(std::make_unique<juce::AudioParameterFloat>("D", "D",
                                                           juce::NormalisableRange<float>(0.0f, 1.0f, 0.0f), 0.5f));

    // P (Hz): Pitch A4 reference, 415..455 integer, default 440 Hz
    layout.add(std::make_unique<juce::AudioParameterInt>("P", "P", 415, 455, 440));

    // V (dB): -24..+6 dB
    layout.add(std::make_unique<juce::AudioParameterFloat>("V", "V",
                                                           juce::NormalisableRange<float>(-24.0f, 6.0f, 0.01f), 0.0f));

    // IRPOS: start position within impulse (0..1)
    layout.add(std::make_unique<juce::AudioParameterFloat>("IRPOS", "IRPOS",
                                                           juce::NormalisableRange<float>(0.0f, 1.0f, 0.0f), 0.0f));

    // IRW: final IR wet mix (0..1) – keep if already exists
    layout.add(std::make_unique<juce::AudioParameterFloat>("IRW", "IRW",
                                                           juce::NormalisableRange<float>(0.0f, 1.0f, 0.0f), 1.0f));

    // MS: stereo control percent (0..100). 0=mono center, 100=max panning + HF amount
    layout.add(std::make_unique<juce::AudioParameterFloat>("MS", "MS",
                                                           juce::NormalisableRange<float>(0.0f, 100.0f, 0.0f), 100.0f));

    // IR selection: 0=Concert Grand, 1=Concert Upright, 2=Parlor Grand
    {
        juce::StringArray choices { "Concert Grand", "Concert Upright", "Parlor Grand" };
        layout.add(std::make_unique<juce::AudioParameterChoice>("IRSEL", "IRSEL", choices, 0));
    }

    // Accordatura (temperament)
    {
        juce::StringArray choices {
            "Temperata",
            "Naturale",
            "Pitagorica",
            "Mesotonica",
            "Zarlino",
            "Werckmeister III",
            "Bach 1722"
        };
        layout.add(std::make_unique<juce::AudioParameterChoice>("TUNING", "TUNING", choices, 0));
    }

    // Nessuna TONIC: le tabelle sono riferite a C

    return layout;
}
//=====================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PianoPulseAudioProcessor();
}

//=====================================================
// Accordature: tabelle di cent per 12 semitoni nell'ottava, riferite a C.
// Le tabelle sono riferite a C (nessuna rotazione per TONIC).
static inline const std::array<double, 12>& getCentsTableForTuning(int tuningIndex)
{
    // 0: temperata (12-TET)
    static const std::array<double,12> equal = { 0.0, 100.0, 200.0, 300.0, 400.0, 500.0, 600.0, 700.0, 800.0, 900.0, 1000.0, 1100.0 };
    // 1: naturale (just intonation, cromatica tipica in C)
    static const std::array<double,12> just = { 0.0, 111.731, 203.910, 315.641, 386.314, 498.045, 590.224, 701.955, 813.686, 884.359, 1017.596, 1088.269 };
    // 2: pitagorica (da C)
    static const std::array<double,12> pyth = { 0.0, 113.685, 203.910, 317.595, 407.820, 498.045, 611.730, 701.955, 815.640, 905.865, 1019.550, 1109.775 };
    // 3: mesotonica (1/4 di comma, da C)
    static const std::array<double,12> meantone = { 0.0, 76.049, 193.156, 310.263, 386.314, 503.421, 579.472, 696.578, 772.629, 889.736, 1006.842, 1082.893 };

    // 4: Zarlino (5-limit JI cromatico tipico da C) – uguale alla nostra tabella JI
    static const std::array<double,12> zarlino = just;
    // 5: Werckmeister III (approssimazione usuale, da C)
    static const std::array<double,12> werck3 = { 0.0, 90.225, 192.180, 294.135, 390.225, 498.045, 588.270, 696.090, 792.180, 894.135, 996.090, 1092.180 };
    // 6: Bach 1722 (approssimazione tipo Kellner/Vallotti, da C)
    static const std::array<double,12> bach1722 = { 0.0, 96.000, 192.000, 294.000, 390.000, 498.000, 588.000, 696.000, 792.000, 888.000, 996.000, 1092.000 };
    switch (tuningIndex)
    {
        case 0: return equal;
        case 1: return just;
        case 2: return pyth;
        case 3: return meantone;
        case 4: return zarlino;
        case 5: return werck3;
        case 6: return bach1722;
        default: return equal;
    }
}

float PianoPulseAudioProcessor::tunedFrequency(int midiNote) const
{
    const float aRef = apvts.getRawParameterValue("P")->load(); // 415..455 Hz
    const int tuningIndex = apvts.getRawParameterValue("TUNING")
                                ? (int) apvts.getRawParameterValue("TUNING")->load() : 0;

    const auto& base = getCentsTableForTuning(tuningIndex);

    auto centsTemp = [&](int pc) -> double { return base[(size_t)pc]; };
    auto centsEqual = [&](int pc) -> double { return 100.0 * (double)pc; };

    const int pc = ((midiNote % 12) + 12) % 12; // 0=C .. 11=B
    const int n  = midiNote - 69;               // semitoni da A4
    const double devCents = centsTemp(pc) - centsEqual(pc);
    return (float) (aRef * std::pow(2.0, (double)n / 12.0) * std::pow(2.0, devCents / 1200.0));
}

// =============================================================
// Curva realistica di decadimento T60 (derivata da piano reale)
// =============================================================
inline float decayT60FromMidi(int midiNote)
{
    const float a = 25.15f;   // ampiezza iniziale
    const float b = 0.0348f;  // coefficiente di decadimento esponenziale
    const float c = 0.50f;    // offset minimo (code residue alte)
    const float midi0 = 21.0f; // A0 = prima nota del pianoforte

    return 10.0f * (a * std::exp(-b * (midiNote - midi0)) + c);
}

void PianoPulseAudioProcessor::loadAudioFile(const juce::File& file)
{
    juce::Logger::writeToLog("Attempting to load file: " + file.getFullPathName());

    if (! file.existsAsFile())
    {
        fileLoaded = impulse.isLoaded();
        juce::Logger::writeToLog("File does not exist: " + file.getFullPathName());
        return;
    }

    if (impulse.loadFile(file, formatManager))
    {
        fileLoaded = true;
        apvts.state.setProperty("CurrentFile", file.getFullPathName(), nullptr);
        saveStateToDisk();
        juce::Logger::writeToLog("Impulse loaded: " + file.getFullPathName());
    }
    else
    {
        fileLoaded = impulse.isLoaded();
        juce::Logger::writeToLog("Failed to load impulse: " + file.getFullPathName());
    }
}

bool PianoPulseAudioProcessor::isFileLoaded() const
{
    return fileLoaded;
}

void PianoPulseAudioProcessor::clearLoadedAudio()
{
    transportSourceCreator.cancelPending();
    transportSource.stop();
    transportSource.setSource(nullptr);
    activeSource = nullptr;
    impulse.clear();
    clearVoicesRequested.store(true);
    fileLoaded = false;
    apvts.state.removeProperty("CurrentFile", nullptr);
    saveStateToDisk();
}

//=====================================================
juce::File PianoPulseAudioProcessor::getStateFile() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                    .getChildFile("PianoPulse");
    dir.createDirectory();
    return dir.getChildFile("LastState.xml");
}

void PianoPulseAudioProcessor::saveStateToDisk()
{
    if (wrapperType != wrapperType_Standalone)
        return;
    // Serializza il ValueTree dell'APVTS su XML e salva
    auto xml = apvts.state.createXml();
    if (xml != nullptr)
    {
        auto file = getStateFile();
        xml->writeTo(file);
    }
}

void PianoPulseAudioProcessor::loadStateFromDisk()
{
    if (wrapperType != wrapperType_Standalone)
        return;
    if (stateLoadedFromHost)
        return; // non sovrascrivere lo stato fornito dal DAW

    auto newFile = getStateFile();

    juce::File stateToLoad = newFile;

    if (! newFile.existsAsFile())
    {
        // Migrazione: prova a leggere dal vecchio percorso "PianoPulse4/LastState.xml"
        auto oldDir  = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                           .getChildFile("PianoPulse4");
        auto oldFile = oldDir.getChildFile("LastState.xml");

        if (oldFile.existsAsFile())
        {
            stateToLoad = oldFile;

            // Copia nel nuovo percorso per le prossime esecuzioni
            newFile.getParentDirectory().createDirectory();
            ignoreUnused(oldFile.copyFileTo(newFile));
        }
        else
        {
            return; // nessuno stato da caricare
        }
    }

    std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse(stateToLoad));
    if (xml != nullptr)
    {
        auto vt = juce::ValueTree::fromXml(*xml);
        if (vt.isValid())
        {
            apvts.replaceState(vt);
            stateLoadedFromDisk = true;

            if (auto url = apvts.state.getProperty("CurrentFile", {}); url != var())
            {
                juce::File f(url.toString());
                if (f.existsAsFile())
                {
                    loadAudioFile(f);
                    transportSourceCreator.requestTransportForURL(juce::URL(f));
                }
            }
        }
    }
}
