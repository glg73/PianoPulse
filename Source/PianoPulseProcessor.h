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
 
 The structure is composed of the following files:
 PianoPulsePocessor.h
 PianoPulsePocessor.cpp
 PianoPulseEditor.h
 PianoPulseEditor.cpp
 Impulse.h
 Impulse.cpp
 KarsplusStrong.h
 KarsplusStrong.cpp
 
=====================================================
*/

#pragma once

#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include "Impulse.h"
#include "KarplusStrong.h"
#include "SRUtils.h"

// Forward declaration per evitare dipendenza circolare con Editor.h
class DemoThumbnailComp;

using namespace juce;
//=====================================================
namespace Params
{
enum class Names
{
};

inline const std::map<Names, juce::String>& GetParamNames()
{
    static std::map<Names, juce::String> names =
    {
    };
    
    return names;
}
}
//=====================================================
template<typename T, size_t Size = 30>
struct Fifo
{
    size_t getSize() const noexcept { return Size; }
    
    bool push(const T& t)
    {
        auto write = fifo.write(1);
        if( write.blockSize1 > 0 )
        {
            size_t index = static_cast<size_t>(write.startIndex1);
            buffer[index] = t;
            return true;
        }
        
        return false;
    }
    
    bool pull(T& t)
    {
        auto read = fifo.read(1);
        if( read.blockSize1 > 0 )
        {
            t = buffer[static_cast<size_t>(read.startIndex1)];
            return true;
        }
        
        return false;
    }
    
    int getNumAvailableForReading() const
    {
        return fifo.getNumReady();
    }
    
    int getAvailableSpace() const
    {
        return fifo.getFreeSpace();
    }
private:
    juce::AbstractFifo fifo { Size };
    std::array<T, Size> buffer;
};
//=====================================================
template<typename ReferenceCountedType>
struct ReleasePool : juce::Timer
{
    ReleasePool()
    {
        deletionPool.reserve(5000);
        
        startTimer(1 * 1000);
    }
    
    ~ReleasePool() override
    {
        stopTimer();
    }
    
    using Ptr = typename ReferenceCountedType::Ptr;
    
    void add(Ptr ptr)
    {
        if( ptr == nullptr )
            return;
        
        if( juce::MessageManager::getInstance()->isThisTheMessageThread() )
        {
            addIfNotAlreadyThere(ptr);
        }
        else
        {
            if( fifo.push(ptr) )
            {
                successfullyAdded.set(true);
            }
            else
            {
                jassertfalse;
            }
        }
    }
    
    void timerCallback() override
    {
        if( successfullyAdded.compareAndSetBool(false, true))
        {
            Ptr ptr;
            while( fifo.pull(ptr) )
            {
                addIfNotAlreadyThere(ptr);
                ptr = nullptr;
            }
        }
        
        deletionPool.erase(std::remove_if(deletionPool.begin(),
                                          deletionPool.end(),
                                          [](const auto& ptr)
                                          {
                                              return ptr->getReferenceCount() <= 1;
                                          }),
                           deletionPool.end());
    }
private:
    Fifo<Ptr, 512> fifo;
    std::vector<Ptr> deletionPool;
    juce::Atomic<bool> successfullyAdded { false };
    
    void addIfNotAlreadyThere(Ptr ptr)
    {
        auto found = std::find_if(deletionPool.begin(),
                                  deletionPool.end(),
                                  [ptr](const auto& elem)
                                  {
                                      return elem.get() == ptr.get();
                                  });
        
        if( found == deletionPool.end() )
            deletionPool.push_back(ptr);
    }
};
//=====================================================
struct ReferencedTransportSourceData : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<ReferencedTransportSourceData>;
    
    std::unique_ptr<AudioFormatReaderSource> currentAudioFileSource;
    juce::URL currentAudioFile;
    double audioFileSourceSampleRate { 0 };
    uint64_t generation { 0 };
};

struct AudioFormatReaderSourceCreator : juce::Thread
{
    AudioFormatReaderSourceCreator(Fifo<ReferencedTransportSourceData::Ptr>& fifo,
                                   ReleasePool<ReferencedTransportSourceData>& pool,
                                   TimeSliceThread& tst,
                                   AudioFormatManager& afm) :
    juce::Thread("TransportSourceCreator"),
    transportSourceFifo(fifo),
    releasePool(pool),
    directoryScannerBackgroundThread(tst),
    formatManager(afm)
    {
        startThread();
    }
    
    ~AudioFormatReaderSourceCreator()
    {
        stopThread(500);
    }
    
    void run() override
    {
        //create a referenced transport source if there is a new URL to load
        while( !threadShouldExit() )
        {
            if( urlNeedsProcessingFlag.compareAndSetBool(false, true) )
            {
                Request request;
                while( urlFifo.getNumAvailableForReading() > 0 )
                {
                    if( urlFifo.pull(request) )
                    {
                        auto audioURL = request.url;
                        //create a new referenced transport source for this
                        std::unique_ptr<AudioFormatReader> reader;
                        
                        if (audioURL.isLocalFile())
                        {
                            reader.reset(formatManager.createReaderFor (audioURL.getLocalFile()));
                        }
                        else
                        {
                            auto options = URL::InputStreamOptions(URL::ParameterHandling::inAddress);
                            reader.reset(formatManager.createReaderFor (audioURL.createInputStream(options)));
                        }
                        
                        if (reader != nullptr)
                        {
                            using RTS = ReferencedTransportSourceData;
                            RTS::Ptr rts = new ReferencedTransportSourceData();
                            
                            rts->audioFileSourceSampleRate = reader->sampleRate;
                            
                            rts->currentAudioFileSource.reset (new AudioFormatReaderSource (reader.release(), true));
                            rts->currentAudioFile = audioURL;
                            rts->generation = request.generation;
                            
                            //add it to the release pool
                            releasePool.add(rts);
                            //add it to the transportSourceFifo
                            if (request.generation == generation.load())
                                transportSourceFifo.push(rts);
                        }
                        
                    }
                }
            }
            
            wait( 5 );
        }
    }
    
    bool requestTransportForURL(juce::URL url)
    {
        const auto next = generation.fetch_add(1) + 1;
        if( urlFifo.push({ url, next }) )
        {
            urlNeedsProcessingFlag.set(true);
            return true;
        }
        
        return false;
    }
    void cancelPending() noexcept { generation.fetch_add(1); }
    uint64_t getGeneration() const noexcept { return generation.load(); }
private:

    struct Request { juce::URL url; uint64_t generation; };
    Fifo<Request> urlFifo;
    std::atomic<uint64_t> generation { 0 };
    Fifo<ReferencedTransportSourceData::Ptr>& transportSourceFifo;
    ReleasePool<ReferencedTransportSourceData>& releasePool;
    TimeSliceThread& directoryScannerBackgroundThread;
    juce::Atomic<bool> urlNeedsProcessingFlag { false };
    AudioFormatManager& formatManager;
};
/**
*/
class PianoPulseAudioProcessor : public juce::AudioProcessor
{
public:
    //=====================================================
    PianoPulseAudioProcessor();
    ~PianoPulseAudioProcessor() override;
    
    void loadAudioFile(const juce::File& file);
    bool isFileLoaded() const;

    //=====================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //=====================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //=====================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //=====================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //=====================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    using APVTS = juce::AudioProcessorValueTreeState;
    static APVTS::ParameterLayout createParameterLayout();
    APVTS apvts { *this, nullptr, "Properties", createParameterLayout() };
    juce::Atomic<bool> transportIsPlaying { false };
    juce::Atomic<bool> startRequested { false };
    juce::Atomic<bool> stopRequested { false };
    
    TimeSliceThread directoryScannerBackgroundThread  { "  preview" };
    
    Fifo<ReferencedTransportSourceData::Ptr> fifo;
    ReleasePool<ReferencedTransportSourceData> pool;
    
    AudioTransportSource transportSource;
    AudioFormatManager formatManager;
    AudioFormatReaderSourceCreator transportSourceCreator {fifo, pool, directoryScannerBackgroundThread, formatManager};
    
    ReferencedTransportSourceData::Ptr activeSource;
    
    template<typename SourceType>
    static void refreshCurrentFileInAPVTS(APVTS& apvts, SourceType& currentAudioFile)
    {
        auto file = currentAudioFile.getLocalFile();
        if( file.existsAsFile() )
        {
            apvts.state.setProperty("CurrentFile", file.getFullPathName(), nullptr);
        }
    }
    juce::Atomic<bool> sourceHasChanged { false };
    std::atomic<bool> clearVoicesRequested { false };
    juce::File getLoadedAudioFile() const { return impulse.isLoaded() ? impulse.getFile() : juce::File(); }
    void clearLoadedAudio();
    
    // Persistenza stato
    void saveStateToDisk();
    void loadStateFromDisk();
    juce::File getStateFile() const;
    std::atomic<bool> stateLoadedFromHost { false };
    std::atomic<bool> stateLoadedFromDisk { false };

    // UI (Editor) accessors for smoke indicator
    int   getActiveNotesCount() const noexcept { return activeNotesCount.get(); }
    float getSmokeAlphaTarget() const noexcept { return smokeAlphaTarget.get(); }

    // Tuning helper
    float tunedFrequency(int midiNote) const;
private:
    // Fixed internal engine sample-rate (Hz)
    static constexpr double kEngineFs = 48000.0;
    int lastLatencyHost { -1 };
    // Host I/O sample-rate and resampling ratio (host / engine)
    double hostFs { 48000.0 };
    double resampRatioOut { 1.0 };
    std::unique_ptr<juce::LagrangeInterpolator> outResampL, outResampR;

    // Seed window cache resampled to 48k (filled outside audio thread)
    struct SeedCache48k {
        juce::AudioBuffer<float> buf; // mono
        int startSample { 0 };
        int windowSamples { 0 };
        double srcFs { 0.0 };
    } seed48;

    DemoThumbnailComp* editor; // non-owning (thumbnail), opzionale
    Impulse impulse;
    std::atomic<bool> fileLoaded { false };
    struct TiltMicroEQ
    {
        void prepare(double sampleRate, float smoothingMs) noexcept;
        void reset() noexcept;
        void setTargets(float highL, float highR, float lowL, float lowR) noexcept;
        void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) noexcept;

    private:
        double fs { 48000.0 };
        float smoothingSeconds { 0.015f };
        // Simple first-order shelf approximations (high/low) per channel
        float alphaHigh { 0.0f }, alphaLow { 0.0f };
        float hiStateL { 0.0f }, hiStateR { 0.0f };
        float loStateL { 0.0f }, loStateR { 0.0f };
        float prevInL { 0.0f }, prevInR { 0.0f };
        juce::SmoothedValue<float> highGainL, highGainR;
        juce::SmoothedValue<float> lowGainL, lowGainR;
    } tiltEQ;
    TiltMicroEQ tiltEQBody;
    // Motore di modellazione fisica: 8 voci Karplus-Strong
    static constexpr int maxVoices = 8;
    std::array<KSVoice, maxVoices> ksVoices;
    int lastStolen { 0 };
    uint32_t humanizationState { 0x6d2b79f5u };
    std::array<int, maxVoices> voiceNote { -1, -1, -1, -1, -1, -1, -1, -1 };
    std::array<bool, maxVoices> voiceKeyDown { false, false, false, false, false, false, false, false };
    std::array<bool, maxVoices> voiceSustained { false, false, false, false, false, false, false, false };
    bool sustainDown { false };

    // UI signalling for smoke alpha (cup smoke): updated from MIDI in audio thread
    juce::Atomic<int>  activeNotesCount { 0 };
    juce::Atomic<float> smokeAlphaTarget { 0.0f }; // 0..1 proportional to velocity

    // Nessun filtro in catena: HP/LP sono nel loop KS
    // Pan non lineare + smoothing
    struct PanState { float gL{0.0f}, gR{0.0f}; float zL{0.0f}, zR{0.0f}; };
    PanState panState;
    // Note position and panning helpers
    static float stringPos01(int midiNote) noexcept;
    static float panFullFromMidi(int midiNote) noexcept; // -1..+1 (L..R)
    static void smoothPanGains(PanState& st, float targetL, float targetR, float sr, float smoothMs) noexcept;

    struct DCBlock
    {
        float x1 { 0.0f }, y1 { 0.0f };
        void reset() noexcept { x1 = 0.0f; y1 = 0.0f; }
        float process(float x, float R = 0.995f) noexcept
        {
            const float y = x - x1 + R * y1;
            x1 = x;
            y1 = y;
            return y;
        }
    };

    // Convoluzione finale stereo: varianti selezionabili da UI (coda, 1:2 coda, upright)
    static constexpr int kNumIRVariants = 3; // 0=Concert Grand, 1=Concert Upright, 2=Parlor Grand
    juce::dsp::Convolution finalIRs[kNumIRVariants];
    bool finalIRLoaded[kNumIRVariants] { false, false, false };
    juce::AudioBuffer<float> irTemp;       // engine-domain temp (wood resonance)
    juce::AudioBuffer<float> engineBuffer; // engine-domain working buffer
    juce::AudioBuffer<float> bodySendBuffer; // per-voice body IR send (post-pan)
    int engineMaxBlock { 0 };
    int getSelectedIRIndex() const;
    void loadFinalIRVariants(const juce::dsp::ProcessSpec& spec);
    DCBlock dcL, dcR;

    void renderVoicesWithPanning(int startSample, int engineSamples, float outGain, float dAmt01,
                                 float lpHz, float hpHz, float width01,
                                 float& hiTiltLeft, float& hiTiltRight,
                                 float& loTiltLeft, float& loTiltRight,
                                 juce::AudioBuffer<float>& bodyBuffer);

    static inline float softClip(float x) noexcept
    {
        constexpr float g = 1.5f;
        const float y = std::tanh(g * x);
        return y / std::tanh(g);
    }

    // IR tail envelope (fade wet when no keys and sustain off)
    float irWetEnv { 1.0f };
    float irWetCoeff { 1.0f }; // 150 ms at engine rate
    bool  irDecaying { false };

    struct WoodResonator
    {
        void prepare(double sampleRate) noexcept
        {
            fs = sampleRate > 0.0 ? sampleRate : 48000.0;
            updateCoeffs();
            reset();
        }
        void reset() noexcept { z1L = z2L = z1R = z2R = 0.0f; }
        float processSample(float x, bool right) noexcept
        {
            float& z1 = right ? z1R : z1L;
            float& z2 = right ? z2R : z2L;
            const float y = b0 * x + a1 * z1 + a2 * z2;
            z2 = z1;
            z1 = y;
            return y;
        }

    private:
        void updateCoeffs() noexcept
        {
            const double freqHz = 240.0; // soundboard/wood resonance focus
            const double t60 = 1.2;      // seconds to -60 dB
            const double w0 = 2.0 * juce::MathConstants<double>::pi * freqHz / juce::jmax(1.0, fs);
            const double r = std::exp(-std::log(1000.0) / (t60 * juce::jmax(1.0, fs)));
            a1 = (float) (2.0 * r * std::cos(w0));
            a2 = (float) (-r * r);
            b0 = (float) (1.0 - r);
        }

        double fs { 48000.0 };
        float a1 { 0.0f }, a2 { 0.0f }, b0 { 0.0f };
        float z1L { 0.0f }, z2L { 0.0f }, z1R { 0.0f }, z2R { 0.0f };
    } woodRes;

    //=====================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoPulseAudioProcessor)
};
